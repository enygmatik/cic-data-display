#include "widgets.h"
#include <math.h>
#include <string.h>

static struct Paint limit_color(int level) { return solid(level > 0 ? RED : BLUE, 1); }

int dial_step(int min, int max) {
    long long range = (long long)max - min, step = 1;
    if (range <= 0) return 0;
    for (int turn = 0; step * 4 < range; ++turn) step = turn % 3 == 1 ? step / 2 * 5 : step * 2;
    return (int)step;
}

/* The arc starts at the lower left, runs over the top and ends at the lower right. */
static float angle(float along) { return (150 + 240 * along) * PI / 180; }

static void sector(float from, float to) {
    float p[8][2];
    for (int i = 0; i < 4; ++i) {
        float a = angle(from + (to - from) * (float)i / 3);
        p[i][0] = 91 * cosf(a); p[i][1] = 91 * sinf(a);
        p[7 - i][0] = 79 * cosf(a); p[7 - i][1] = 79 * sinf(a);
    }
    polygon((const float (*)[2])p, 8, 0);
}

static void spoke(float along, float inner, float outer, float width, unsigned rgb) {
    float a = angle(along), c = cosf(a), s = sinf(a);
    segment(inner * c, inner * s, outer * c, outer * s, width);
    fill(solid(rgb, 1));
}

/* The smallest whole number not below a / b, for b above zero. */
static long long ceil_div(long long a, long long b) { return a / b + (a % b > 0); }

void dial(const struct Dial *d) {
    const float zoom = DIAL_ZOOM * d->size, rim = 91 * zoom;
    struct Paint off = {d->x, d->y, 0, 0, rim, 1, 3, {{.86f, 0x2a0d16}, {.95f, 0x5c1a22}, {1, 0x47141c}}, 0};
    struct Paint lit = {d->x, d->y, 0, 0, rim, 1, 3, {{.86f, 0xc92a1f}, {.93f, 0xf04a3a}, {1, 0xff7566}}, 0};
    long long step = dial_step(d->min, d->max), range = (long long)d->max - d->min;
    int shown = d->has_value && step;
    float along = shown ? (float)((long long)d->value - d->min) / (float)range : 0, line[41][2], size = 22;
    char row[CICFW_ROW_MAX];
    if (along < 0) along = 0;
    if (along > 1) along = 1;
    place(d->x, d->y, zoom);
    for (int i = 0; i <= 40; ++i) {
        line[i][0] = 77 * cosf(angle((float)i / 40));
        line[i][1] = 77 * sinf(angle((float)i / 40));
    }
    stroke((const float (*)[2])line, 41, 1, 0);
    fill(solid(0x8291b8, .55f));
    for (int i = 0; i < 48; ++i) sector(((float)i + .08f) / 48, ((float)i + .92f) / 48);
    fill(off);
    for (int i = 0; i < 48; ++i) {
        float from = ((float)i + .08f) / 48, to = ((float)i + .92f) / 48;
        if (along > from) sector(from, to < along ? to : along);
    }
    fill(lit);
    /* Tick k stands at k half steps. Every second one has its number, without trailing zeros. */
    for (long long k = step ? ceil_div(2 * (long long)d->min, step) : 1; step && k * step <= 2 * (long long)d->max; ++k) {
        float at = (float)(k * step - 2 * (long long)d->min) / (float)(2 * range), a = angle(at);
        int number = (int)(k * step / 2), decimals = d->format.decimals;
        spoke(at, 78, 93, 3.4f, 0xf4f7ff);
        if (k % 2) continue;
        while (decimals && number % 10 == 0) { number /= 10; --decimals; }
        append_number(row, 0, number, decimals);
        text(DASH_FONT, 60 * cosf(a), 60 * sinf(a) + 6.7f, row, 20, 1, TEXT);
    }
    if (shown) {
        spoke(along, 74, 97, 7, 0x7a130c);
        spoke(along, 74, 97, 4, 0xff6a55);
    }
    while (text_width(DASH_FONT, d->format.unit, size) > 72) --size;
    text(DASH_FONT, 0, -5, d->name, 17, 1, 0x9fb0d0);
    text(DASH_FONT, 0, 17, d->format.unit, size, 1, TEXT);
    /* The value stands under the arc, in a box that starts on a whole line of the design space. */
    float s = d->size, top = floorf(d->y + 51.64f * s + .5f);
    place(0, 0, 1);
    if (d->has_value) append_number(row, 0, d->value, d->format.decimals);
    else append_text(row, 0, "--");
    if (d->level) rect(d->x - 56 * s, top, 112 * s, 54 * s, limit_color(d->level));
    text(DASH_FONT, d->x, top + 42 * s, row, 44 * s, 1, d->level ? WHITE : TEXT);
}

int append_shown(char *row, int pos, int i, struct Reading r, enum TemperatureUnit unit) {
    if (i == REGEN && r.valid) return append_text(row, pos, r.value ? "ON" : "OFF");
    return append_reading(row, pos, i, r, unit);
}

void indicator(int sensor, struct Reading r, enum TemperatureUnit unit, int level, float left, float middle) {
    char row[CICFW_ROW_MAX], *space;
    const char *suffix = "";
    unsigned ink = level ? WHITE : TEXT;
    /* "101 °C" becomes the number and its unit. */
    append_shown(row, 0, sensor, r, unit);
    if ((space = strchr(row, ' '))) {
        *space = 0;
        suffix = space + 1;
    }
    if (level) rect(left, middle - INDICATOR_HALF, INDICATOR_WIDTH, 2 * INDICATOR_HALF, limit_color(level));
    icon(sensor, left + 14, middle - 30, 1.25f, level ? WHITE : 0xdfe9ff);
    text(DASH_FONT, left + 94, middle + 15, row, 42, 0, ink);
    text(DASH_FONT, left + 104 + text_width(DASH_FONT, row, 42), middle + 15, suffix, 24, 0, ink);
}

void knob(float x, float y, float rim, float face) {
    struct Paint metal = {0, y - rim, 0, 2 * rim, 0, 1, 3, {{0, 0xffffff}, {.45f, 0x7d8894}, {1, 0xd4dde6}}, 0};
    struct Paint dark = {x, y - face / 2, 0, 0, face, 1, 3, {{0, 0x5d6570}, {.5f, 0x1b1f26}, {1, 0x050608}}, 0};
    circle(x, y, rim, metal);
    circle(x, y, face, dark);
}

void boxed(float x, float y, float w, float h, unsigned rgb, float line, unsigned border) {
    rect(x, y, w, h, solid(rgb, 1));
    frame(x, y, w, h, line, border);
}

void arrows(float left, float right, float y, float depth, float half, unsigned rgb) {
    const float a[3][2] = {{left, y}, {left + depth, y - half}, {left + depth, y + half}};
    const float b[3][2] = {{right, y}, {right - depth, y + half}, {right - depth, y - half}};
    polygon(a, 3, 0);
    polygon(b, 3, 0);
    fill(solid(rgb, 1));
}

struct Paint sheen(float y, float height, float alpha) {
    struct Paint p = {0, y, 0, height, 0, alpha, 4, {{0, 0x4f7396}, {.45f, 0xeaf7ff}, {.62f, 0xb9dcf3}, {1, 0x4f7396}}, 0};
    return p;
}
