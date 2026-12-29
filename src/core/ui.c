#include "core/ui.h"

/* Before the reader names the controller, the pages are those of a diesel: every signal that
 * some diesel controller provides. */
#define DIESEL_SIGNALS 0x03ffffffu

static int provided(const struct Ui *ui, int i) {
    unsigned raw = sensor_inputs(i), mask = ui->engine ? ui->capabilities : DIESEL_SIGNALS;
    return raw && (raw & mask) == raw;
}

struct Page {
    const char *title;
    unsigned char engine, limit, count;
    signed char sensors[8];
};
static const struct Page pages[] = {
#define G(engine, title, limit, ...) {title, ENGINE_##engine, limit, sizeof((signed char[]){__VA_ARGS__}), {__VA_ARGS__}},
#include "core/groups.def"
#undef G
};

static int group(const struct Ui *ui) { return ui->engine ? ui->engine : ENGINE_DIESEL; }

_Static_assert(PAGES_SHOWN >= 1 && PAGES_SHOWN <= MAX_DASHBOARDS, "PAGES_SHOWN is out of range");
static int shown(const struct Ui *ui) {
    return ui->categories ? MAX_DASHBOARDS : PAGES_SHOWN;
}

struct Layout {
    int count, n[MAX_DASHBOARDS], shows[MAX_DASHBOARDS][MAX_PLACES];
    const char *title[MAX_DASHBOARDS];
};

static void lay_out(const struct Ui *ui, struct Layout *l) {
    unsigned char placed[SENSOR_COUNT] = {0};
    l->count = 0;
    for (unsigned p = 0; p < sizeof pages / sizeof *pages; ++p) {
        const struct Page *page = &pages[p];
        int first = !l->count, *shows = l->shows[l->count], n = 0;
        if (page->engine != group(ui) || l->count == shown(ui)) continue;
        for (int k = 0; k < page->count && n < page->limit; ++k) {
            int sensor = page->sensors[k];
            if (!placed[sensor] && (first || provided(ui, sensor))) placed[shows[n++] = sensor] = 1;
        }
        if (!n) continue;
        l->title[l->count] = page->title;
        l->n[l->count++] = n;
    }
}

int ui_pages(const struct Ui *ui) {
    struct Layout l;
    lay_out(ui, &l);
    return l.count;
}

int ui_places(const struct Ui *ui, int page, int shows[MAX_PLACES]) {
    struct Layout l;
    lay_out(ui, &l);
    if (page < 0 || page >= l.count) return 0;
    for (int i = 0; i < l.n[page]; ++i) shows[i] = l.shows[page][i];
    return l.n[page];
}

const char *ui_page_title(const struct Ui *ui, int page) {
    struct Layout l;
    lay_out(ui, &l);
    return page >= 0 && page < l.count ? l.title[page] : "";
}

int ui_visible(const struct Ui *ui, int out[SENSOR_COUNT]) {
    struct Layout l;
    int n = 0;
    if (!ui->engine) return 0;
    lay_out(ui, &l);
    for (int page = 0; page < l.count; ++page)
        for (int i = 0; i < l.n[page]; ++i)
            if (provided(ui, l.shows[page][i])) out[n++] = l.shows[page][i];
    return n;
}

static int starts(const char *text, const char *start) {
    while (*start && *text == *start) { ++text; ++start; }
    return !*start;
}
static int word(const char *text, const char *word) {
    while (*word && *text == *word) { ++text; ++word; }
    return !*word && (!*text || *text == ' ');
}

/* The reader writes "DDE / D73N57B0 N57" or "DME / MSD80 N53/N54" for an engine it knows, and
 * "ECU / name" otherwise. Petrol controllers of turbocharged engines are listed here by name. */
static int engine_of(const char *identity, unsigned capabilities) {
    static const char *const whole[] = {"MSD80", "DME_BX8", "S55", "N55_ALP"};
    static const char *const start[] = {"MEVD17", "MSD85", "MSD87", "N63TU", "S63TU"};
    if (word(identity, "DDE")) return ENGINE_DIESEL;
    if (!starts(identity, "DME / "))
        return capabilities & (sensor_inputs(TARGET_RAIL) | sensor_inputs(INJECTION)) ? ENGINE_DIESEL : ENGINE_ASPIRATED;
    identity += 6;
    for (unsigned i = 0; i < sizeof start / sizeof *start; ++i) if (starts(identity, start[i])) return ENGINE_TURBO;
    for (unsigned i = 0; i < sizeof whole / sizeof *whole; ++i) if (word(identity, whole[i])) return ENGINE_TURBO;
    return ENGINE_ASPIRATED;
}

int ui_level(const struct Ui *ui, int i) {
    const struct Reading *r = &ui->now.sensors[i];
    const struct Limit *l = &ui->limits[i];
    if (!r->valid) return 0;
    if (l->has_max && r->value > l->max) return 1;
    return l->has_min && r->value < l->min ? -1 : 0;
}

static int pending(const struct Ui *ui, int i) {
    return !ui->acknowledged[i] && ui_level(ui, i) > 0;
}

static int next_alert(const struct Ui *ui) {
    for (int i = 0; i < SENSOR_COUNT; ++i) if (pending(ui, i)) return i;
    return -1;
}

int ui_list(const struct Ui *ui) { return !ui->asking && ui->screen != UI_MENU; }

void ui_title(const struct Ui *ui, char title[ROW_MAX]) {
    const char *name = signals[ui->sensor].name;
    switch (ui->screen) {
    case UI_DASH: append_text(title, 0, ui_page_title(ui, ui->page)); break;
    case UI_PEAKS: append_text(title, 0, "Session peaks"); break;
    case UI_ALERTS: append_text(title, 0, "Alerts"); break;
    case UI_SENSOR: append_text(title, 0, name); break;
    case UI_VALUES: append_text(title, append_text(title, 0, name), ui->minimum ? " minimum" : " maximum"); break;
    default: append_text(title, 0, "Settings");
    }
}

static const char *link_text(const struct Ui *ui) {
    static const char *const texts[] = {
        [LINK_OK] = "Engine data OK", [LINK_SEARCHING] = "Finding the engine...", [LINK_NO_SERVICE] = "Diagnosis not available",
        [LINK_NO_ANSWER] = "No answer. Ignition on?", [LINK_LOST] = "Lost. Reconnecting...",
        [LINK_UNSUPPORTED] = "Engine not supported", [LINK_STOPPED] = "Stopped. Reopen app"};
    return texts[ui->link];
}

static const struct { const char *name; int screen, reads_engine; } menu[MENU_ROWS] = {
    {"Monitoring", UI_DASH, 1}, {"Session peaks", UI_PEAKS, 1}, {"Alerts", UI_ALERTS, 1}, {"Settings", UI_SETTINGS, 0}};

static void show(struct Ui *ui, int screen) {
    ui->screen = screen;
    ui->first = 0;
}

void ui_home(struct Ui *ui) {
    show(ui, UI_MENU);
    ui->asking = ui->table = 0;
}

/* The limits of sensors that Monitoring does not show go. */
static void drop_limits(struct Ui *ui) {
    int list[SENSOR_COUNT];
    unsigned char kept[SENSOR_COUNT] = {0};
    for (int n = ui_visible(ui, list); n--;) kept[list[n]] = 1;
    for (int i = 0; i < SENSOR_COUNT; ++i) if (!kept[i]) ui->limits[i] = (struct Limit){0};
    if ((ui->screen == UI_SENSOR || ui->screen == UI_VALUES) && !kept[ui->sensor]) show(ui, UI_ALERTS);
}

void ui_identify(struct Ui *ui, const char *identity, unsigned capabilities) {
    int before = ui->engine, group_before = group(ui);
    ui->capabilities = capabilities;
    ui->engine = engine_of(identity, capabilities);
    if (group(ui) != group_before || ui->page >= ui_pages(ui)) ui->page = 0;
    if (ui->engine != before) drop_limits(ui);
}

static void clear(struct DashboardFrame *f) {
    for (int i = 0; i < SENSOR_COUNT; ++i) f->sensors[i].valid = 0;
}

void ui_new_session(struct Ui *ui) {
    clear(&ui->peaks);
    clear(&ui->now);
    ui->has_reset = 0;
}

void ui_suspend(struct Ui *ui) { clear(&ui->now); }

void ui_sample(struct Ui *ui, const struct DashboardFrame *f) {
    ui->now.unit = ui->peaks.unit = f->unit;
    for (int i = 0; i < SENSOR_COUNT; ++i) {
        struct Reading r = f->sensors[i], *peak = &ui->peaks.sensors[i];
        ui->now.sensors[i] = r;
        if (!r.valid) continue;
        if ((!ui->has_reset || (int32_t)(r.stamp - ui->reset_at) > 0) && (!peak->valid || r.value > peak->value))
            *peak = r;
        if (!ui->limits[i].has_max || r.value <= ui->limits[i].max) ui->acknowledged[i] = 0;
    }
}

/* A limit read back from storage. The reader's number names the sensor, so that a limit stays with
 * its sensor when the table of sensors changes. */
int ui_restore(struct Ui *ui, int id, struct Limit l) {
    for (int i = 0; i < SENSOR_COUNT; ++i) {
        if (signals[i].id != id) continue;
        int low = signals[i].min * sensor_scale(i), high = signals[i].max * sensor_scale(i);
        if (!l.has_min && !l.has_max) return 0;
        if (l.has_min && (l.min < low || l.min > high)) return 0;
        if (l.has_max && (l.max < low || l.max > high)) return 0;
        if (l.has_min && l.has_max && l.min >= l.max) return 0;
        ui->limits[i] = (struct Limit){l.has_min ? l.min : 0, l.has_max ? l.max : 0, !!l.has_min, !!l.has_max};
        return 1;
    }
    return 0;
}

void ui_answer(struct Ui *ui, int off) {
    if (ui->asking && off) ui->service = 0;
    ui->asking = 0;
}

/* The values offered for a limit: the round steps of the sensor's range, both of its ends and the
 * limit as it is set now. A minimum stays below the maximum and a maximum above the minimum. */
int ui_step(int i) {
    return round_step((signals[i].max - signals[i].min) * sensor_scale(i), 250);
}

static int allowed(const struct Ui *ui, int value) {
    const struct Limit *l = &ui->limits[ui->sensor];
    int scale = sensor_scale(ui->sensor);
    if (value < signals[ui->sensor].min * scale || value > signals[ui->sensor].max * scale) return 0;
    return ui->minimum ? !l->has_max || value < l->max : !l->has_min || value > l->min;
}

/* The next value offered above (way 1) or below (way -1) this one. 0 if there is none. */
static int neighbor(const struct Ui *ui, int way, int *value) {
    const struct Limit *l = &ui->limits[ui->sensor];
    int step = ui_step(ui->sensor), rest = *value % step, scale = sensor_scale(ui->sensor);
    int end = (way > 0 ? signals[ui->sensor].max : signals[ui->sensor].min) * scale;
    if (rest < 0) rest += step;
    int next = way > 0 ? *value - rest + step : *value - (rest ? rest : step);
    if (way * next > way * end) next = end;
    if (ui->minimum ? l->has_min : l->has_max) {
        int set = ui->minimum ? l->min : l->max;
        if (way * set > way * *value && way * set < way * next) next = set;
    }
    if (way * next <= way * *value || !allowed(ui, next)) return 0;
    *value = next;
    return 1;
}

/* Off, lower values, higher values, back and a warning need a row each. */
static int value_rows(const struct Ui *ui) { return ui->room - 5; }

static void lower(struct Ui *ui, int count) {
    while (count-- > 0 && neighbor(ui, -1, &ui->first)) {}
}

/* The list starts around the limit, the reading or the middle of the range, whichever is there first. */
static void open_values(struct Ui *ui, int minimum) {
    int i = ui->sensor, scale = sensor_scale(i), low = signals[i].min * scale, high = signals[i].max * scale;
    const struct Limit *l = &ui->limits[i];
    const struct Reading *r = &ui->now.sensors[i];
    show(ui, UI_VALUES);
    ui->minimum = minimum;
    if (minimum ? l->has_min : l->has_max) {
        ui->first = minimum ? l->min : l->max;
    } else {
        int around = r->valid ? r->value : (low + high) / 2, step = ui_step(i);
        if (minimum && l->has_max && around > l->max) around = l->max;
        if (!minimum && l->has_min && around < l->min) around = l->min;
        around -= (around % step + step) % step;
        ui->first = around < low ? low : around > high ? high : around;
        if (!allowed(ui, ui->first)) neighbor(ui, minimum ? -1 : 1, &ui->first);
    }
    lower(ui, value_rows(ui) / 2);
}

/* The last row opens the next page, unless the pages have icons. Session peaks then keeps to the first page. */
static int page_row(const struct Ui *ui) {
    if (ui->table || (ui->categories && ui->screen == UI_PEAKS)) return 0;
    return ui_pages(ui) > 1;
}

static int next_page(const struct Ui *ui) { return (ui->page + 1) % ui_pages(ui); }

static int limits(char *out, int pos, const struct Ui *ui, int i) {
    const struct Limit *l = &ui->limits[i];
    if (!l->has_min && !l->has_max) return append_text(out, pos, "Off");
    if (!l->has_max) pos = append_text(out, pos, "min ");
    if (!l->has_min) pos = append_text(out, pos, "max ");
    if (l->has_min) pos = append_reading(out, pos, i, (struct Reading){l->min, 1, 0}, ui->now.unit);
    if (l->has_min && l->has_max) pos = append_text(out, pos, " to ");
    if (l->has_max) pos = append_reading(out, pos, i, (struct Reading){l->max, 1, 0}, ui->now.unit);
    return pos;
}

/* The first row of Monitoring is always there, so that a warning does not move the readings. */
static int readings(const struct Ui *ui, char rows[][ROW_MAX], int n, int max) {
    const struct DashboardFrame *f = ui->screen == UI_PEAKS ? &ui->peaks : &ui->now;
    int list[MAX_PLACES], places = ui_places(ui, ui->page, list);
    if (ui->screen == UI_DASH && !ui->menu_alert) append_text(rows[n++], 0, link_text(ui));
    for (int k = 0; k < places && n < max; ++k, ++n) {
        int i = list[k], level = ui->screen == UI_DASH ? ui_level(ui, i) : 0;
        int pos = append_text(rows[n], append_text(rows[n], 0, signals[i].name), ": ");
        pos = append_reading(rows[n], pos, i, f->sensors[i], f->unit);
        if (level) append_text(rows[n], pos, level > 0 ? " HIGH" : " LOW");
    }
    if (page_row(ui) && n < max) {
        append_text(rows[n], append_text(rows[n], 0, "Next page: "), ui_page_title(ui, next_page(ui)));
        ++n;
    }
    if (ui->screen == UI_PEAKS && n < max) append_text(rows[n++], 0, "Reset peaks");
    return n;
}

/* Monitoring and Session peaks in two columns, with a tab between them. The mark is beside the name, so that
 * the values line up. The rows are those of readings(), so a push means the same. */
static int table(const struct Ui *ui, char rows[][ROW_MAX]) {
    static const char *const links[] = {
        [LINK_OK] = "Engine data\tOK", [LINK_SEARCHING] = "Engine\tSearching...",
        [LINK_NO_SERVICE] = "Diagnosis\tNot available", [LINK_NO_ANSWER] = "Ignition on?\tNo answer",
        [LINK_LOST] = "Lost\tReconnecting", [LINK_UNSUPPORTED] = "Engine\tNot supported",
        [LINK_STOPPED] = "Reopen app\tStopped"};
    int list[MAX_PLACES], places = ui_places(ui, ui->page, list), peaks = ui->screen == UI_PEAKS, n = 0;
    if (!ui->menu_alert && !peaks) append_text(rows[n++], 0, links[ui->link]);
    for (int k = ui->menu_alert ? -1 : 0; k < places; ++k, ++n) {
        int warning = k < 0, i = warning ? ui->menu_alert - 1 : list[k], level = warning || !peaks ? ui_level(ui, i) : 0;
        const struct DashboardFrame *f = peaks && !warning ? &ui->peaks : &ui->now;
        int pos = append_text(rows[n], warning ? append_text(rows[n], 0, "! ") : 0, signals[i].name);
        if (level) pos = append_text(rows[n], pos, level > 0 ? " HIGH" : " LOW");
        append_reading(rows[n], append_text(rows[n], pos, "\t"), i, f->sensors[i], f->unit);
    }
    if (peaks) append_text(rows[n++], 0, "Reset peaks");
    return n;
}

/* CFW takes a limited number of rows. A longer list continues behind its last row. */
static int sensors(struct Ui *ui, char rows[][ROW_MAX], int n, int max) {
    int list[SENSOR_COUNT], total = ui_visible(ui, list), room = max - n;
    if (ui->first >= total || ui->first < 0) ui->first = 0;
    ui->listed = total - ui->first;
    if (total > room && ui->listed > room - 1) ui->listed = room - 1;
    for (int k = 0; k < ui->listed; ++k, ++n) {
        int i = list[ui->first + k];
        limits(rows[n], append_text(rows[n], append_text(rows[n], 0, signals[i].name), ": "), ui, i);
    }
    if (!total) append_text(rows[n++], 0, "No supported sensors");
    else if (total > room) append_text(rows[n++], 0, ui->first + ui->listed < total ? "More sensors" : "First sensors");
    return n;
}

static void limit_row(const struct Ui *ui, char *row, const char *name, int set, int value) {
    int pos = append_text(row, 0, name);
    if (set) append_reading(row, pos, ui->sensor, (struct Reading){value, 1, 0}, ui->now.unit);
    else append_text(row, pos, "Off");
}

static int sensor(const struct Ui *ui, char rows[][ROW_MAX], int n) {
    const struct Limit *l = &ui->limits[ui->sensor];
    limit_row(ui, rows[n++], "Maximum: ", l->has_max, l->max);
    limit_row(ui, rows[n++], "Minimum: ", l->has_min, l->min);
    append_text(rows[n++], 0, "Back to Alerts");
    return n;
}

static int values(struct Ui *ui, char rows[][ROW_MAX], int n) {
    int value = ui->first, other = value;
    append_text(rows[n++], 0, "Off");
    ui->listed = 0;
    if (allowed(ui, value)) {
        if (neighbor(ui, -1, &other)) append_text(rows[n++], 0, "Lower values");
        do {
            append_reading(rows[n++], 0, ui->sensor, (struct Reading){value, 1, 0}, ui->now.unit);
        } while (++ui->listed < value_rows(ui) && neighbor(ui, 1, &value));
        if (neighbor(ui, 1, &value)) append_text(rows[n++], 0, "Higher values");
    }
    append_text(rows[n++], 0, "Back to Alerts");
    return n;
}

int ui_rows(struct Ui *ui, char rows[][ROW_MAX], int max) {
    int n = 0, i = next_alert(ui);
    if (!rows || max < LEAST_ROWS) return 0;
    ui->room = max;
    ui->menu_alert = i + 1;
    if (ui->table && (ui->screen == UI_DASH || ui->screen == UI_PEAKS)) return table(ui, rows);
    if (ui->menu_alert) {
        int pos = append_text(rows[n], 0, "! ");
        pos = append_text(rows[n], pos, signals[i].name);
        pos = append_text(rows[n], pos, " ");
        pos = append_reading(rows[n], pos, i, ui->now.sensors[i], ui->now.unit);
        pos = append_text(rows[n], pos, ", limit ");
        append_reading(rows[n++], pos, i, (struct Reading){ui->limits[i].max, 1, 0}, ui->now.unit);
    }
    switch (ui->screen) {
    case UI_DASH:
    case UI_PEAKS: return readings(ui, rows, n, max);
    case UI_ALERTS: return sensors(ui, rows, n, max);
    case UI_SENSOR: return sensor(ui, rows, n);
    case UI_VALUES: return values(ui, rows, n);
    case UI_SETTINGS:
        append_text(rows[n++], 0, !ui->service ? "Service mode: Off" :
                    ui->reading ? "Service mode: On. Stopping engine reading..." : "Service mode: On. Engine reading is stopped");
        return n;
    }
    for (int k = 0; k < MENU_ROWS && n < max; ++k) append_text(rows[n++], 0, menu[k].name);
    return n;
}

static void select_reading(struct Ui *ui, int row, uint32_t now) {
    int list[MAX_PLACES], more = page_row(ui);
    row -= ui_places(ui, ui->page, list);
    if (more && !row) ui->page = next_page(ui);
    if (ui->screen != UI_PEAKS || row != more) return;
    clear(&ui->peaks);
    ui->reset_at = now;
    ui->has_reset = 1;
}

static void select_sensor(struct Ui *ui, int row) {
    int list[SENSOR_COUNT], total = ui_visible(ui, list);
    if (row < 0 || row > ui->listed || ui->first + ui->listed > total) return;
    if (row == ui->listed) {
        if (total) ui->first = ui->first + ui->listed < total ? ui->first + ui->listed : 0;
        return;
    }
    ui->sensor = list[ui->first + row];
    show(ui, UI_SENSOR);
}

/* A choice counts at once. A new limit warns again, also when the old one was confirmed. */
static void set_limit(struct Ui *ui, int on, int value) {
    struct Limit *l = &ui->limits[ui->sensor];
    if (!on) value = 0;
    if (ui->minimum) { l->has_min = (unsigned char)on; l->min = value; }
    else { l->has_max = (unsigned char)on; l->max = value; }
    ui->acknowledged[ui->sensor] = 0;
    show(ui, UI_SENSOR);
}

static void select_value(struct Ui *ui, int row) {
    int value = ui->first, other = value, less = allowed(ui, value) && neighbor(ui, -1, &other);
    if (row < 0) return;
    if (!row) { set_limit(ui, 0, 0); return; }
    if (less && --row == 0) { lower(ui, value_rows(ui)); return; }
    if (row <= ui->listed) {
        while (--row) neighbor(ui, 1, &value);
        set_limit(ui, 1, value);
        return;
    }
    row -= ui->listed + 1;
    for (int k = 1; k < ui->listed; ++k) neighbor(ui, 1, &value);
    if (ui->listed && neighbor(ui, 1, &value) && row-- == 0) { ui->first = value; return; }
    if (!row) show(ui, UI_ALERTS);
}

void ui_select(struct Ui *ui, int row, uint32_t now) {
    if (ui->asking) return;
    if (ui->menu_alert || ui->screen == UI_DASH) {
        /* The warning, or the status of Monitoring. The row can be older than the reading. */
        int i = ui->menu_alert - 1;
        if (!row && i >= 0 && pending(ui, i)) ui->acknowledged[i] = 1;
        if (row-- <= 0) return;
    }
    switch (ui->screen) {
    case UI_DASH:
    case UI_PEAKS: select_reading(ui, row, now); return;
    case UI_ALERTS: select_sensor(ui, row); return;
    case UI_VALUES: select_value(ui, row); return;
    case UI_SENSOR:
        if (row == 0 || row == 1) open_values(ui, row);
        if (row == 2) show(ui, UI_ALERTS);
        return;
    case UI_SETTINGS:
        if (!row) ui->service = !ui->service;
        return;
    }
    if (row < 0 || row >= MENU_ROWS) return;
    ui->page = 0;
    if (ui->service && menu[row].reads_engine) ui->asking = 1;
    else show(ui, menu[row].screen);
}

void ui_category(struct Ui *ui, int page) {
    if (ui->screen == UI_DASH && page >= 0 && page < ui_pages(ui)) ui->page = page;
}

unsigned ui_requested(const struct Ui *ui) {
    unsigned mask = 0;
    int shows[MAX_PLACES], setting = ui->screen == UI_SENSOR || ui->screen == UI_VALUES;
    for (int n = ui_places(ui, ui->page, shows); n--;) mask |= sensor_inputs(shows[n]);
    for (int i = 0; i < SENSOR_COUNT; ++i)
        if (ui->limits[i].has_min || ui->limits[i].has_max || (setting && i == ui->sensor)) mask |= sensor_inputs(i);
    return mask & ui->capabilities;
}
