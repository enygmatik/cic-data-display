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

int ui_high(const struct Ui *ui, int i) {
    return ui->now.sensors[i].valid && ui->limits[i].has_max && ui->now.sensors[i].value > ui->limits[i].max;
}

int ui_alerts(const struct Ui *ui) {
    for (int i = 0; i < SENSOR_COUNT; ++i) if (ui->limits[i].has_max) return 1;
    return 0;
}

static int append_limit(char *row, int pos, const struct Ui *ui, int i, int value) {
    return append_reading(row, pos, i, (struct Reading){value, 1, 0}, ui->now.unit);
}

void ui_warning(struct Ui *ui, char text[ROW_MAX]) {
    int i = ui->warning - 1;
    if (i < 0 || !ui_high(ui, i)) for (i = 0; i < SENSOR_COUNT && !ui_high(ui, i);) ++i;
    ui->warning = i < SENSOR_COUNT ? i + 1 : 0;
    text[0] = 0;
    if (!ui->warning) return;
    int pos = append_text(text, append_text(text, 0, signals[i].name), " ");
    pos = append_reading(text, pos, i, ui->now.sensors[i], ui->now.unit);
    append_limit(text, append_text(text, pos, ", limit "), ui, i, ui->limits[i].max);
}

int ui_list(const struct Ui *ui) { return !ui->asking && ui->screen != UI_MENU; }

void ui_title(const struct Ui *ui, char title[ROW_MAX]) {
    switch (ui->screen) {
    case UI_DASH: append_text(title, 0, ui_page_title(ui, ui->page)); break;
    case UI_PEAKS: append_text(title, 0, "Session peaks"); break;
    case UI_ALERTS: append_text(title, 0, "Alerts"); break;
    case UI_VALUES: append_text(title, append_text(title, 0, signals[ui->sensor].name), " maximum"); break;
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
    {"Live Data", UI_DASH, 1}, {"Session peaks", UI_PEAKS, 1}, {"Alerts", UI_ALERTS, 1}, {"Settings", UI_SETTINGS, 0}};

static void show(struct Ui *ui, int screen) {
    ui->screen = screen;
    ui->first = 0;
}

void ui_home(struct Ui *ui) {
    show(ui, UI_MENU);
    ui->asking = ui->table = 0;
}

/* The limits of sensors that Live Data does not show go. */
static void drop_limits(struct Ui *ui) {
    int list[SENSOR_COUNT];
    unsigned char kept[SENSOR_COUNT] = {0};
    for (int n = ui_visible(ui, list); n--;) kept[list[n]] = 1;
    for (int i = 0; i < SENSOR_COUNT; ++i) if (!kept[i]) ui->limits[i] = (struct Limit){0};
    if (ui->screen == UI_VALUES && !kept[ui->sensor]) show(ui, UI_ALERTS);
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
    }
}

/* A limit read back from storage. The reader's number names the sensor, so that a limit stays with
 * its sensor when the table of sensors changes. */
int ui_restore(struct Ui *ui, int id, int max) {
    for (int i = 0; i < SENSOR_COUNT; ++i) {
        if (signals[i].id != id) continue;
        if (max < signals[i].min * sensor_scale(i) || max > signals[i].max * sensor_scale(i)) return 0;
        ui->limits[i] = (struct Limit){max, 1};
        return 1;
    }
    return 0;
}

void ui_answer(struct Ui *ui, int off) {
    if (ui->asking && off) ui->service = 0;
    ui->asking = 0;
}

int ui_step(int i) {
    return round_step((signals[i].max - signals[i].min) * sensor_scale(i), 250);
}

/* The next value offered above (way 1) or below (way -1) this one. 0 if there is none. */
static int neighbor(const struct Ui *ui, int way, int *value) {
    const struct Limit *l = &ui->limits[ui->sensor];
    int step = ui_step(ui->sensor), rest = *value % step, scale = sensor_scale(ui->sensor);
    int end = (way > 0 ? signals[ui->sensor].max : signals[ui->sensor].min) * scale;
    if (rest < 0) rest += step;
    int next = way > 0 ? *value - rest + step : *value - (rest ? rest : step);
    if (way * next > way * end) next = end;
    if (l->has_max && way * l->max > way * *value && way * l->max < way * next) next = l->max;
    if (way * next <= way * *value) return 0;
    *value = next;
    return 1;
}

/* Off, lower values, higher values and back need a row each. */
static int value_rows(const struct Ui *ui) { return ui->room - 4; }

static void lower(struct Ui *ui, int count) {
    while (count-- > 0 && neighbor(ui, -1, &ui->first)) {}
}

static void open_values(struct Ui *ui, int i) {
    int scale = sensor_scale(i), low = signals[i].min * scale, high = signals[i].max * scale, step = ui_step(i);
    const struct Reading *r = &ui->now.sensors[i];
    show(ui, UI_VALUES);
    ui->sensor = i;
    if (ui->limits[i].has_max) {
        ui->first = ui->limits[i].max;
    } else {
        int around = r->valid ? r->value : (low + high) / 2;
        around -= (around % step + step) % step;
        ui->first = around < low ? low : around > high ? high : around;
    }
    lower(ui, value_rows(ui) / 2);
}

/* The last row opens the next page, unless the pages have icons. Session peaks then keeps to the first page. */
static int page_row(const struct Ui *ui) {
    if (ui->table || (ui->categories && ui->screen == UI_PEAKS)) return 0;
    return ui_pages(ui) > 1;
}

static int next_page(const struct Ui *ui) { return (ui->page + 1) % ui_pages(ui); }

/* The name of a sensor on Live Data. One above its maximum stands out. */
static int name(char *row, int i, int high) {
    int pos = append_text(row, high ? append_text(row, 0, "!- ") : 0, signals[i].name);
    return high ? append_text(row, pos, " (HIGH)") : pos;
}

static int readings(const struct Ui *ui, char rows[][ROW_MAX], int max) {
    const struct DashboardFrame *f = ui->screen == UI_PEAKS ? &ui->peaks : &ui->now;
    int list[MAX_PLACES], places = ui_places(ui, ui->page, list), n = 0;
    if (ui->screen == UI_DASH) append_text(rows[n++], 0, link_text(ui));
    for (int k = 0; k < places && n < max; ++k, ++n) {
        int i = list[k], high = ui->screen == UI_DASH && ui_high(ui, i);
        append_reading(rows[n], append_text(rows[n], name(rows[n], i, high), ": "), i, f->sensors[i], f->unit);
    }
    if (page_row(ui) && n < max) {
        append_text(rows[n], append_text(rows[n], 0, "Next page: "), ui_page_title(ui, next_page(ui)));
        ++n;
    }
    if (ui->screen == UI_PEAKS && n < max) append_text(rows[n++], 0, "Reset peaks");
    return n;
}

/* Live Data and Session peaks in two columns, with a tab between them. The mark is beside the name, so that
 * the values line up. The rows are those of readings(), so a push means the same. */
static int table(const struct Ui *ui, char rows[][ROW_MAX]) {
    static const char *const links[] = {
        [LINK_OK] = "Engine data\tOK", [LINK_SEARCHING] = "Engine\tSearching...",
        [LINK_NO_SERVICE] = "Diagnosis\tNot available", [LINK_NO_ANSWER] = "Ignition on?\tNo answer",
        [LINK_LOST] = "Lost\tReconnecting", [LINK_UNSUPPORTED] = "Engine\tNot supported",
        [LINK_STOPPED] = "Reopen app\tStopped"};
    int list[MAX_PLACES], places = ui_places(ui, ui->page, list), peaks = ui->screen == UI_PEAKS, n = 0;
    const struct DashboardFrame *f = peaks ? &ui->peaks : &ui->now;
    if (!peaks) append_text(rows[n++], 0, links[ui->link]);
    for (int k = 0; k < places; ++k, ++n) {
        int i = list[k], pos = name(rows[n], i, !peaks && ui_high(ui, i));
        append_reading(rows[n], append_text(rows[n], pos, "\t"), i, f->sensors[i], f->unit);
    }
    if (peaks) append_text(rows[n++], 0, "Reset peaks");
    return n;
}

/* CFW takes a limited number of rows. A longer list continues behind its last row. */
static int sensors(struct Ui *ui, char rows[][ROW_MAX], int room) {
    int list[SENSOR_COUNT], total = ui_visible(ui, list), n = 0;
    if (ui->first >= total || ui->first < 0) ui->first = 0;
    ui->listed = total - ui->first;
    if (total > room && ui->listed > room - 1) ui->listed = room - 1;
    for (int k = 0; k < ui->listed; ++k, ++n) {
        int i = list[ui->first + k];
        int pos = append_text(rows[n], append_text(rows[n], 0, signals[i].name), ": ");
        if (!ui->limits[i].has_max) append_text(rows[n], pos, "Off");
        else append_limit(rows[n], append_text(rows[n], pos, "max "), ui, i, ui->limits[i].max);
    }
    if (!total) append_text(rows[n++], 0, "No supported sensors");
    else if (total > room) append_text(rows[n++], 0, ui->first + ui->listed < total ? "More sensors" : "First sensors");
    return n;
}

static int values(struct Ui *ui, char rows[][ROW_MAX]) {
    int value = ui->first, other = value, n = 0;
    append_text(rows[n++], 0, "Off");
    ui->listed = 0;
    if (neighbor(ui, -1, &other)) append_text(rows[n++], 0, "Lower values");
    do {
        append_limit(rows[n++], 0, ui, ui->sensor, value);
    } while (++ui->listed < value_rows(ui) && neighbor(ui, 1, &value));
    if (neighbor(ui, 1, &value)) append_text(rows[n++], 0, "Higher values");
    append_text(rows[n++], 0, "Back to Alerts");
    return n;
}

int ui_rows(struct Ui *ui, char rows[][ROW_MAX], int max) {
    int n = 0;
    if (!rows || max < LEAST_ROWS) return 0;
    ui->room = max;
    switch (ui->screen) {
    case UI_DASH:
    case UI_PEAKS: return ui->table ? table(ui, rows) : readings(ui, rows, max);
    case UI_ALERTS: return sensors(ui, rows, max);
    case UI_VALUES: return values(ui, rows);
    case UI_SETTINGS:
        append_text(rows[n++], 0, !ui->service ? "Service mode: Off" :
                    ui->reading ? "Service mode: On. Stopping engine reading..." : "Service mode: On. Engine reading is stopped");
        return n;
    }
    for (; n < MENU_ROWS; ++n) append_text(rows[n], 0, menu[n].name);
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
    open_values(ui, list[ui->first + row]);
}

static void set_limit(struct Ui *ui, struct Limit l) {
    ui->limits[ui->sensor] = l;
    show(ui, UI_ALERTS);
}

static void select_value(struct Ui *ui, int row) {
    int value = ui->first, other = value, less = neighbor(ui, -1, &other);
    if (row < 0) return;
    if (!row) { set_limit(ui, (struct Limit){0}); return; }
    if (less && --row == 0) { lower(ui, value_rows(ui)); return; }
    if (row <= ui->listed) {
        while (--row) neighbor(ui, 1, &value);
        set_limit(ui, (struct Limit){value, 1});
        return;
    }
    row -= ui->listed + 1;
    for (int k = 1; k < ui->listed; ++k) neighbor(ui, 1, &value);
    if (neighbor(ui, 1, &value) && row-- == 0) { ui->first = value; return; }
    if (!row) show(ui, UI_ALERTS);
}

void ui_select(struct Ui *ui, int row, uint32_t now) {
    if (ui->asking) return;
    if (ui->screen == UI_DASH && row-- <= 0) return;      /* the status */
    switch (ui->screen) {
    case UI_DASH:
    case UI_PEAKS: select_reading(ui, row, now); return;
    case UI_ALERTS: select_sensor(ui, row); return;
    case UI_VALUES: select_value(ui, row); return;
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
    int shows[MAX_PLACES], setting = ui->screen == UI_VALUES;
    for (int n = ui_places(ui, ui->page, shows); n--;) mask |= sensor_inputs(shows[n]);
    for (int i = 0; i < SENSOR_COUNT; ++i)
        if (ui->limits[i].has_max || (setting && i == ui->sensor)) mask |= sensor_inputs(i);
    return mask & ui->capabilities;
}
