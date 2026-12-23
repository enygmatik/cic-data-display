/* Consumer of the documented N57/1 collector interface. See docs/engine-data.md. */
#include "telemetry.h"
#include <n57/core.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum { RPM = 0, MAP = 3, AMBIENT = 4, TORQUE = 5 };

static const struct Signal *definition(unsigned id) {
    for (int i = 0; i < SENSOR_COUNT; ++i)
        if (signals[i].id == (int)id) return &signals[i];
    return NULL;
}

static void reset(struct Telemetry *t) {
    unsigned epoch = t->epoch + 1;
    enum Link link = t->link;
    memset(t, 0, sizeof *t);
    t->epoch = epoch;
    t->link = link;
}

/* The collector's status texts, from its collector.c. Others, such as recording, do not matter here. */
static void link_state(struct Telemetry *t, const char *text) {
    static const struct { const char *start; enum Link link; } known[] = {
        {"ECU identificada", LINK_OK}, {"Identificando ECU", LINK_SEARCHING},
        {"Servicio de diagnosis no disponible", LINK_NO_SERVICE}, {"Sin respuesta de la ECU", LINK_NO_ANSWER},
        {"Conexion ECU perdida", LINK_LOST}, {"Trabajo ECU rechazado", LINK_LOST},
        {"ECU sin perfil", LINK_UNSUPPORTED}
    };
    for (unsigned i = 0; i < sizeof known / sizeof *known; ++i) {
        if (strncmp(text, known[i].start, strlen(known[i].start))) continue;
        /* It searches again after every failure. Keep showing the reason. */
        if (known[i].link != LINK_SEARCHING || t->link == LINK_OK) t->link = known[i].link;
        return;
    }
}

static int number(const char *s, double *value) {
    char *end;
    if (!s || !*s || strspn(s, "0123456789.eE+-") != strlen(s)) return 0;
    errno = 0;
    *value = strtod(s, &end);
    return !errno && !*end && *value >= -100000 && *value <= 100000;
}

static int integer(const char *s, uint32_t *value) {
    char *end;
    if (!s || !*s || strspn(s, "0123456789") != strlen(s)) return 0;
    errno = 0;
    unsigned long v = strtoul(s, &end, 10);
    if (errno || *end || v > 0xffffffffUL) return 0;
    *value = (uint32_t)v;
    return 1;
}

/* As upstream: a slow controller needs seconds for one round, and lost ones are reported with X. */
static uint32_t lifetime(unsigned id) { return 3 * definition(id)->lifetime; }

static int relevant(unsigned id) {
    return id < 32;
}

/* RPM and torque are usually read several requests apart. Take RPM on the line between the
 * readings before and after the torque reading, so that both belong to the same moment. */
static void derive_power(struct Telemetry *t) {
    const struct Measurement *a = &t->turning, *b = &t->data[RPM], *torque = &t->data[TORQUE];
    uint32_t span = b->stamp - a->stamp, at = torque->stamp - a->stamp;
    double rpm = b->value;
    if (!b->valid || !torque->valid) return;
    if (torque->stamp != b->stamp) {
        if (!a->valid || !span || span > 3000 || at > span) return;
        rpm = a->value + (b->value - a->value) * at / span;
    }
    double kw = rpm * torque->value * 0.00010471975511966;
    t->power = (struct Measurement){kw, torque->stamp, kw >= -200 && kw <= 600};
}

int telemetry_receive(struct Telemetry *t, const char *packet, size_t size, uint32_t now) {
    char buf[192], *cursor, *fields[6];
    if (!size || size >= sizeof buf || memchr(packet, 0, size)) return 0;
    memcpy(buf, packet, size);
    buf[size] = 0;
    if (strncmp(buf, "N57/1 ", 6)) return 0;
    if (!strncmp(buf+6, "T ", 2)) {
        link_state(t, buf+8);
        return 1;
    }
    if (!strncmp(buf+6, "I ", 2)) {
        reset(t);
        return 1;
    }
    if (!strncmp(buf+6, "CAP ", 4)) {
        char *end;
        size_t digits = strspn(buf+10, "0123456789abcdefABCDEF");
        if (!digits || digits > 16 || buf[10+digits] != ' ') return 0;
        unsigned mask = (unsigned)strtoull(buf+10, &end, 16);
        if (strncmp(end, " 0 1 ", 5) && strncmp(end, " 0 0 ", 5)) return 0;
        if (!t->identified || mask != t->capabilities || strcmp(t->identity, end + 5)) {
            reset(t);
            t->capabilities = mask;
            t->identified = 1;
            strcpy(t->identity, end + 5);
        }
        return 1;
    }
    int n = 0;
    char *token = strtok_r(buf+6, " ", &cursor);
    while (token && n < 6) {
        fields[n++] = token;
        token = strtok_r(NULL, " ", &cursor);
    }
    uint32_t id, stamp, source;
    if (n == 2 && !strcmp(fields[0], "X") && integer(fields[1], &id) && relevant(id)) {
        t->data[id].valid = 0;
        if (id == RPM || id == TORQUE) t->turning.valid = t->power.valid = 0;
        return 1;
    }
    if (n != 5 || !integer(fields[3], &stamp) || !integer(fields[4], &source) ||
        source != N57_DIAG) return 0;
    double value, torque = 0;
    int paired = !strcmp(fields[0], "P");
    if (paired) {
        if (!number(fields[1], &value) || !number(fields[2], &torque) ||
            torque < -300 || torque > 1000) return 0;
        id = RPM;
    } else if (strcmp(fields[0], "S") || !integer(fields[1], &id) ||
               !relevant(id) || !number(fields[2], &value)) return 0;
    const struct Signal *limit = definition(id);
    struct Measurement *m = &t->data[id];
    if (!(t->capabilities & (1u << id)) || now - stamp > lifetime(id) ||
        (m->valid && now - stamp > now - m->stamp)) return 0;
    if (id == RPM && m->valid && m->stamp != stamp) t->turning = *m;
    m->valid = value >= limit->min && value <= limit->max;
    m->value = value;
    m->stamp = stamp;
    struct Measurement *other = &t->data[TORQUE];
    if (paired && m->valid && (t->capabilities & (1u << TORQUE)) &&
        (!other->valid || now - stamp <= now - other->stamp))
        *other = (struct Measurement){torque, stamp, 1};
    if (id == RPM) derive_power(t);
    return m->valid;
}

static int nearest(double value) {
    return (int)(value < 0 ? value - 0.5 : value + 0.5);
}

static int fresh(const struct Telemetry *t, unsigned id, uint32_t now) {
    return t->data[id].valid && now - t->data[id].stamp <= lifetime(id);
}

static uint32_t older(const struct Telemetry *t, unsigned a, unsigned b, uint32_t now) {
    uint32_t x = t->data[a].stamp, y = t->data[b].stamp;
    return now - x > now - y ? x : y;
}

void telemetry_frame(const struct Telemetry *t, uint32_t now, enum TemperatureUnit unit,
                     struct DashboardFrame *frame) {
    memset(frame, 0, sizeof *frame);
    frame->unit = unit;
    for (int i = 0; i < SENSOR_COUNT; ++i) {
        unsigned id = signals[i].id;
        if (!relevant(id) || !fresh(t, id, now)) continue;
        int scale = signals[i].decimals == 2 ? 100 : signals[i].decimals ? 10 : 1;
        frame->sensors[i] = (struct Reading){nearest(t->data[id].value * scale), 1, t->data[id].stamp};
    }
    if (t->power.valid && now - t->power.stamp <= lifetime(TORQUE))
        frame->sensors[POWER_KW] = (struct Reading){nearest(t->power.value * 10), 1, t->power.stamp};
    if (fresh(t, MAP, now) && fresh(t, AMBIENT, now)) {
        double delta = t->data[MAP].value - t->data[AMBIENT].value;
        if (delta >= -1000 && delta <= 4000)
            frame->sensors[BOOST_CENTIBAR] = (struct Reading){nearest(delta / 10), 1, older(t, MAP, AMBIENT, now)};
    }
}
