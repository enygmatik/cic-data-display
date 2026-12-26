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
        if (page->engine != group(ui) || l->count == PAGES_SHOWN) continue;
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
    return ui->limits[i].alert && !ui->acknowledged[i] && ui_level(ui, i) > 0;
}

static int next_alert(const struct Ui *ui) {
    for (int i = 0; i < SENSOR_COUNT; ++i) if (pending(ui, i)) return i;
    return -1;
}

static int drawn(const struct Ui *ui) {
    return ui->screen == UI_PEAKS || ui->screen == UI_EDITOR;
}

int ui_fullscreen(const struct Ui *ui) { return drawn(ui) || (ui->popup && ui->popup != UI_SERVICE); }
int ui_list(const struct Ui *ui) {
    return !ui->popup && (ui->screen == UI_DASH || ui->screen == UI_ALERTS || ui->screen == UI_SETTINGS);
}
const char *ui_title(const struct Ui *ui) {
    if (ui->screen == UI_DASH) return ui_page_title(ui, ui->page);
    return ui->screen == UI_ALERTS ? "Alerts" : "Settings";
}

const char *ui_link_text(const struct Ui *ui) {
    static const char *const texts[] = {
        [LINK_OK] = "", [LINK_SEARCHING] = "Finding the engine...", [LINK_NO_SERVICE] = "Diagnosis not available",
        [LINK_NO_ANSWER] = "No answer. Ignition on?", [LINK_LOST] = "Lost. Reconnecting...",
        [LINK_UNSUPPORTED] = "Engine not supported", [LINK_STOPPED] = "Stopped. Reopen app"};
    return texts[ui->link];
}

/* A BMW list cannot show a dialog by itself. It gets a row instead. */
static void announce(struct Ui *ui) {
    if (ui->popup == UI_ALERT && !pending(ui, ui->alert_sensor)) ui->popup = UI_NONE;
    int i = next_alert(ui);
    if (ui->popup || !drawn(ui) || i < 0) return;
    ui->popup = UI_ALERT;
    ui->alert_sensor = i;
}

static const struct { const char *name; int screen, reads_engine; } menu[MENU_ROWS] = {
    {"Dashboards", UI_DASH, 1}, {"Session peaks", UI_PEAKS, 1}, {"Alerts", UI_ALERTS, 1}, {"Settings", UI_SETTINGS, 0}};

void ui_home(struct Ui *ui) {
    ui->screen = UI_MENU;
    ui->popup = UI_NONE;
}

static void show(struct Ui *ui, int screen, int focus) {
    ui->screen = screen;
    ui->focus = focus;
    ui->editing = 0;
}

int ui_identify(struct Ui *ui, const char *identity, unsigned capabilities) {
    int before = ui->engine, group_before = group(ui), list[SENSOR_COUNT], changed = ui->capabilities != capabilities;
    unsigned char kept[SENSOR_COUNT] = {0};
    ui->capabilities = capabilities;
    ui->engine = engine_of(identity, capabilities);
    if (group(ui) != group_before || ui->page >= ui_pages(ui)) ui->page = 0;
    if (ui->engine == before) return changed;
    for (int n = ui_visible(ui, list); n--;) kept[list[n]] = 1;
    for (int i = 0; i < SENSOR_COUNT; ++i) if (!kept[i]) ui->limits[i] = (struct Limit){0};
    if (ui->screen == UI_EDITOR && !kept[ui->sensor]) {
        show(ui, UI_MENU, 0);
        if (ui->popup == UI_INVALID) ui->popup = UI_NONE;
    }
    announce(ui);
    return 1;
}

static void clear(struct DashboardFrame *f) {
    for (int i = 0; i < SENSOR_COUNT; ++i) f->sensors[i].valid = 0;
}

void ui_new_session(struct Ui *ui) {
    clear(&ui->peaks);
    clear(&ui->now);
    ui->has_reset = 0;
    announce(ui);
}

void ui_suspend(struct Ui *ui) {
    clear(&ui->now);
    announce(ui);
}

int ui_sample(struct Ui *ui, const struct DashboardFrame *f) {
    int changed = ui->now.unit != f->unit, popup = ui->popup;
    ui->now.unit = ui->peaks.unit = f->unit;
    for (int i = 0; i < SENSOR_COUNT; ++i) {
        struct Reading r = f->sensors[i], *old = &ui->now.sensors[i], *peak = &ui->peaks.sensors[i];
        if (old->valid != r.valid || (r.valid && old->value != r.value)) changed = 1;
        *old = r;
        if (!r.valid) continue;
        if ((!ui->has_reset || (int32_t)(r.stamp - ui->reset_at) > 0) &&
            (!peak->valid || r.value > peak->value)) {
            *peak = r;
            changed = 1;
        }
        if (!ui->limits[i].has_max || r.value <= ui->limits[i].max) ui->acknowledged[i] = 0;
    }
    announce(ui);
    return popup != ui->popup || changed;
}

int ui_step(int i) {
    return round_step((signals[i].max - signals[i].min) * sensor_scale(i), 250);
}

static int turned(int i, int value, int steps) {
    int step = ui_step(i), low = signals[i].min * sensor_scale(i), high = signals[i].max * sensor_scale(i);
    value = ((value + (value < 0 ? -step : step) / 2) / step + steps) * step;
    return value < low ? low : value > high ? high : value;
}

static int starting(const struct Ui *ui) {
    int i = ui->sensor;
    const struct Reading *r = &ui->now.sensors[i];
    return turned(i, r->valid ? r->value : (signals[i].min + signals[i].max) * sensor_scale(i) / 2, 0);
}

int ui_enabled(const struct Ui *ui, int field) {
    if (field == UI_MIN_AT) return ui->draft.has_min;
    return (field != UI_MAX_AT && field != UI_NOTIFY) || ui->draft.has_max;
}

static void push_editor(struct Ui *ui) {
    struct Limit *d = &ui->draft;
    if (!ui_enabled(ui, ui->focus)) return;
    switch (ui->focus) {
    case UI_MAX_AT: ui->before = d->max; ui->editing = 1; break;
    case UI_MIN_AT: ui->before = d->min; ui->editing = 1; break;
    case UI_MAX_ON: if ((d->has_max = !d->has_max)) d->max = starting(ui); break;
    case UI_MIN_ON: if ((d->has_min = !d->has_min)) d->min = starting(ui); break;
    case UI_NOTIFY: d->alert = !d->alert; break;
    case UI_SAVE:
        if (d->has_min && d->has_max && d->min >= d->max) {
            ui->popup = UI_INVALID;
            return;
        }
        d->alert = d->alert && d->has_max;
        ui->limits[ui->sensor] = *d;
        ui->acknowledged[ui->sensor] = 0;
        /* fall through */
    default: show(ui, UI_MENU, 0);      /* CFW cannot open its list again from a drawn screen */
    }
}

/* A limit read back from storage, under the rules of the editor. The reader's number names the
 * sensor, so that a limit stays with its sensor when the table of sensors changes. */
int ui_restore(struct Ui *ui, int id, struct Limit l) {
    for (int i = 0; i < SENSOR_COUNT; ++i) {
        if (signals[i].id != id) continue;
        int low = signals[i].min * sensor_scale(i), high = signals[i].max * sensor_scale(i);
        if (!l.has_min && !l.has_max) return 0;
        if (l.has_min && (l.min < low || l.min > high)) return 0;
        if (l.has_max && (l.max < low || l.max > high)) return 0;
        if (l.has_min && l.has_max && l.min >= l.max) return 0;
        ui->limits[i] = (struct Limit){l.has_min ? l.min : 0, l.has_max ? l.max : 0, !!l.has_min, !!l.has_max,
                                       l.alert && l.has_max};
        return 1;
    }
    return 0;
}

void ui_service(struct Ui *ui, int on) {
    ui->service = on;
    if (!on || !ui_fullscreen(ui)) return;
    show(ui, UI_MENU, 0);
    ui->popup = UI_NONE;
}

void ui_answer(struct Ui *ui, int off) {
    if (ui->popup != UI_SERVICE) return;
    ui->popup = UI_NONE;
    if (off) ui->service = 0;
}

static void answer(struct Ui *ui, int push, uint32_t now) {
    int popup = ui->popup;
    ui->popup = UI_NONE;
    if (popup == UI_ALERT) ui->acknowledged[ui->alert_sensor] = 1;
    if (push && popup == UI_OPTIONS) {
        clear(&ui->peaks);
        ui->reset_at = now;
        ui->has_reset = 1;
    }
}

void ui_key(struct Ui *ui, enum UiKey key, int steps, uint32_t now) {
    int push = key == UI_PUSH, back = key == UI_BACK;
    if (!ui_fullscreen(ui)) return;
    if (key != UI_TURN) steps = 0;
    if (steps > 32) steps = 32;
    if (steps < -32) steps = -32;
    if (ui->popup) {
        if (push || back) answer(ui, push, now);
    } else if (ui->screen == UI_PEAKS) {
        int n = ui_pages(ui), tilt = (key == UI_RIGHT) - (key == UI_LEFT);
        if (tilt) ui->page = (ui->page + tilt + n) % n;
        else if (back) show(ui, UI_MENU, 0);
        else if (push) ui->popup = UI_OPTIONS;
    } else if (ui->screen == UI_EDITOR && ui->editing) {
        int *value = ui->focus == UI_MAX_AT ? &ui->draft.max : &ui->draft.min;
        if (steps) *value = turned(ui->sensor, *value, steps);
        if (back) *value = ui->before;
        if (push || back) ui->editing = 0;
    } else if (ui->screen == UI_EDITOR) {
        for (int way = steps > 0 ? 1 : -1; steps; steps -= way) {
            int next = ui->focus + way;
            while (next >= 0 && next < UI_FIELDS && !ui_enabled(ui, next)) next += way;
            if (next >= 0 && next < UI_FIELDS) ui->focus = next;
        }
        if (push) push_editor(ui);
        if (back) show(ui, UI_MENU, 0);
    }
    announce(ui);
}

static int limits(char *out, int pos, const struct Ui *ui, int i) {
    const struct Limit *l = &ui->limits[i];
    if (!l->has_min && !l->has_max) return append_text(out, pos, "Off");
    if (!l->has_max) pos = append_text(out, pos, "min ");
    if (!l->has_min) pos = append_text(out, pos, "max ");
    if (l->has_min) pos = append_reading(out, pos, i, (struct Reading){l->min, 1, 0}, ui->now.unit);
    if (l->has_min && l->has_max) pos = append_text(out, pos, " to ");
    if (l->has_max) pos = append_reading(out, pos, i, (struct Reading){l->max, 1, 0}, ui->now.unit);
    return l->alert ? append_text(out, pos, ", alert") : pos;
}

static int next_page(const struct Ui *ui) { return (ui->page + 1) % ui_pages(ui); }

/* The first row is always there, so that a warning does not move the readings. */
static int dashboard(const struct Ui *ui, char rows[][ROW_MAX], int n, int max) {
    int list[MAX_PLACES], places = ui_places(ui, ui->page, list);
    if (!ui->menu_alert) append_text(rows[n++], 0, *ui_link_text(ui) ? ui_link_text(ui) : "Engine data OK");
    for (int k = 0; k < places && n < max; ++k, ++n) {
        int i = list[k], level = ui_level(ui, i);
        int pos = append_text(rows[n], append_text(rows[n], 0, signals[i].name), ": ");
        pos = append_reading(rows[n], pos, i, ui->now.sensors[i], ui->now.unit);
        if (level) append_text(rows[n], pos, level > 0 ? " HIGH" : " LOW");
    }
    if (ui_pages(ui) > 1 && n < max) {
        append_text(rows[n], append_text(rows[n], 0, "Next page: "), ui_page_title(ui, next_page(ui)));
        ++n;
    }
    return n;
}

/* CFW takes a limited number of rows. A longer Alerts list continues behind its last row. */
int ui_rows(struct Ui *ui, char rows[][ROW_MAX], int max) {
    int list[SENSOR_COUNT], n = 0, i = next_alert(ui);
    if (!rows || max <= 0) return 0;
    ui->menu_alert = i >= 0 && max > (ui->screen == UI_MENU ? MENU_ROWS : 1) ? i + 1 : 0;
    if (ui->menu_alert) {
        int pos = append_text(rows[n], 0, "! ");
        pos = append_text(rows[n], pos, signals[i].name);
        pos = append_text(rows[n], pos, " ");
        pos = append_reading(rows[n], pos, i, ui->now.sensors[i], ui->now.unit);
        pos = append_text(rows[n], pos, ", limit ");
        append_reading(rows[n++], pos, i, (struct Reading){ui->limits[i].max, 1, 0}, ui->now.unit);
    }
    if (ui->screen == UI_DASH) {
        n = dashboard(ui, rows, n, max);
    } else if (ui->screen == UI_SETTINGS) {
        append_text(rows[n++], 0, !ui->service ? "Service mode: Off" :
                    ui->reading ? "Service mode: On. Stopping engine reading..." : "Service mode: On. Engine reading is stopped");
    } else if (ui->screen == UI_ALERTS) {
        int total = ui_visible(ui, list), room = max - n;
        if (ui->focus >= total || ui->focus < 0) ui->focus = 0;
        ui->listed = total - ui->focus;
        if (total > room && ui->listed > room - 1) ui->listed = room - 1;
        for (int k = 0; k < ui->listed; ++k) {
            int sensor = list[ui->focus + k];
            limits(rows[n], append_text(rows[n], append_text(rows[n], 0, signals[sensor].name), ": "), ui, sensor);
            ++n;
        }
        if (!total) append_text(rows[n++], 0, "No supported sensors");
        else if (total > room) append_text(rows[n++], 0, ui->focus + ui->listed < total ? "More sensors" : "First sensors");
    } else {
        for (int k = 0; k < MENU_ROWS && n < max; ++k) append_text(rows[n++], 0, menu[k].name);
    }
    return n;
}

void ui_select(struct Ui *ui, int row) {
    int list[SENSOR_COUNT];
    if (ui_fullscreen(ui)) return;
    ui->popup = UI_NONE;
    if (ui->screen == UI_DASH) {
        if (!row && ui->menu_alert && pending(ui, ui->menu_alert - 1)) ui->acknowledged[ui->menu_alert - 1] = 1;
        if (ui_pages(ui) > 1 && row == 1 + ui_places(ui, ui->page, list)) ui->page = next_page(ui);
        return;
    }
    if (ui->menu_alert && row-- == 0) {
        if (!pending(ui, ui->menu_alert - 1)) return;
        show(ui, UI_MENU, 0);
        ui->alert_sensor = ui->menu_alert - 1;
        ui->popup = UI_ALERT;
        return;
    }
    if (ui->screen == UI_SETTINGS) {
        if (!row) ui->service = !ui->service;
    } else if (ui->screen == UI_ALERTS) {
        int total = ui_visible(ui, list);
        if (row < 0 || row > ui->listed || ui->focus + ui->listed > total) return;
        if (row == ui->listed) {
            if (total) ui->focus = ui->focus + ui->listed < total ? ui->focus + ui->listed : 0;
            return;
        }
        ui->sensor = list[ui->focus + row];
        ui->draft = ui->limits[ui->sensor];
        show(ui, UI_EDITOR, ui->draft.has_max ? UI_MAX_AT : UI_MAX_ON);
    } else if (row >= 0 && row < MENU_ROWS) {
        ui->page = 0;
        if (ui->service && menu[row].reads_engine) ui->popup = UI_SERVICE;
        else show(ui, menu[row].screen, 0);
    }
    announce(ui);
}

unsigned ui_requested(const struct Ui *ui) {
    unsigned mask = 0;
    int shows[MAX_PLACES];
    for (int n = ui_places(ui, ui->page, shows); n--;) mask |= sensor_inputs(shows[n]);
    for (int i = 0; i < SENSOR_COUNT; ++i)
        if (ui->limits[i].has_min || ui->limits[i].has_max || (ui->screen == UI_EDITOR && i == ui->sensor))
            mask |= sensor_inputs(i);
    return mask & ui->capabilities;
}
