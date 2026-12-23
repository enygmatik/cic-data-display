#include "ui.h"

static int scale(int i) { return signals[i].decimals == 2 ? 100 : signals[i].decimals ? 10 : 1; }

int ui_supported(const struct Ui *ui, int i) {
    unsigned raw = sensor_inputs(i);
    return ui->recorded || (raw && (raw & ui->capabilities) == raw);
}

int ui_visible(const struct Ui *ui, int out[SENSOR_COUNT]) {
    int n = 0;
    for (int i = 0; i < SENSOR_COUNT; ++i) if (ui_supported(ui, i)) out[n++] = i;
    return n;
}

const struct Dial *ui_dial(int sensor) {
    static const struct Dial dials[] = {
        {BOOST_CENTIBAR, 200, {"0", "0.5", "1", "1.5", "2"}, "bar"},
        {ENGINE_RPM, 8000, {"0", "2", "4", "6", "8"}, "RPM x1000"},
        {TORQUE_NM, 800, {"0", "200", "400", "600", "800"}, "Nm"},
        {POWER_KW, 4000, {"0", "100", "200", "300", "400"}, "kW"},
        {PEDAL, 100, {"0", "25", "50", "75", "100"}, "%"},
        {RAIL_BAR, 2000, {"0", "500", "1000", "1500", "2000"}, "bar"},
    };
    for (unsigned i = 0; i < sizeof dials / sizeof *dials; ++i) if (dials[i].sensor == sensor) return &dials[i];
    return 0;
}

/* A place holds 0 for the page's own sensor, EMPTY, or a sensor plus one.
 * Zeroed memory is therefore the arrangement the app is delivered with. */
enum { EMPTY = 255 };

/* The page's own sensor for a place, or -1 past its last place. */
static int original(int page, int slot) {
    static const signed char engine[] = {EXHAUST_C, BOOST_CENTIBAR, COOLANT_C, INTAKE_C, BATTERY_DECIVOLT,
                                         GEARBOX_C, ENGINE_RPM, OIL_C};
    if (slot < 0 || slot >= MAX_PLACES) return -1;
    if (!page) return slot < (int)sizeof engine ? engine[slot] : -1;
    for (int i = 0; i < SENSOR_COUNT; ++i) if (signals[i].page == page && !slot--) return i;
    return -1;
}

/* What a place shows. Zero when the page has no such place. */
static int placed(const struct Ui *ui, int page, int slot, int *shows) {
    int own = original(page, slot);
    if (own < 0) return 0;
    int code = ui->places[page][slot];
    *shows = code == EMPTY ? UI_EMPTY : code ? code - 1 : own;
    return 1;
}

/* The dial takes only its own sensors and is never empty. */
static void put(struct Ui *ui, int page, int slot, int choice) {
    int own = original(page, slot);
    if (own < 0 || (!page && slot == DIAL_PLACE && (choice < 0 || !ui_dial(choice)))) return;
    ui->places[page][slot] = (unsigned char)(choice == UI_EMPTY ? EMPTY : choice == own ? 0 : choice + 1);
}

/* The first page always shows its places. The others hide a sensor the car lacks. */
static int visible(const struct Ui *ui, int page, int shows[MAX_PLACES], int slots[MAX_PLACES]) {
    int n = 0, sensor;
    for (int slot = 0; placed(ui, page, slot, &sensor); ++slot) {
        if (page && sensor != UI_EMPTY && !ui_supported(ui, sensor)) continue;
        slots[n] = slot;
        shows[n++] = sensor;
    }
    return n;
}

int ui_places(const struct Ui *ui, int page, int shows[MAX_PLACES]) {
    int slots[MAX_PLACES];
    return visible(ui, page, shows, slots);
}

/* Nothing is listed, and the picker stays shut, when the car has no sensor for the place. */
int ui_picker(const struct Ui *ui, int rows[UI_PICKER_ROWS], int *cursor, int *shows) {
    int n = 0, first = -1, dial = !ui->page && ui->slot == DIAL_PLACE;
    if (!placed(ui, ui->page, ui->slot, shows)) return 0;
    for (int page = 0; page < MAX_DASHBOARDS; ++page) {
        int headed = dial;
        for (int i = 0; i < SENSOR_COUNT; ++i) {
            if (signals[i].page != page || !ui_supported(ui, i) || (dial && !ui_dial(i))) continue;
            if (!headed) rows[n++] = UI_HEADING - page;
            headed = 1;
            if (first < 0) first = n;
            rows[n++] = i;
        }
    }
    if (first < 0) return 0;
    if (!dial) rows[n++] = UI_EMPTY;
    rows[n++] = UI_RESET;
    *cursor = first;
    for (int i = 0; i < n; ++i) if (rows[i] == ui->choice) *cursor = i;
    return n;
}

int ui_arrangement(const struct Ui *ui, char text[UI_ARRANGEMENT]) {
    int n = 0;
    for (int page = 0; page < MAX_DASHBOARDS; ++page) {
        int last = MAX_PLACES;
        while (last && !ui->places[page][last - 1]) --last;
        for (int slot = 0; slot < last; ++slot) {
            int code = ui->places[page][slot];
            const char *name = !code ? "" : code == EMPTY ? "-" : signals[code - 1].name;
            if (slot && n < UI_ARRANGEMENT - 1) text[n++] = ',';
            while (*name && n < UI_ARRANGEMENT - 1) text[n++] = *name++;
        }
        if (n < UI_ARRANGEMENT - 1) text[n++] = '\n';
    }
    text[n] = 0;
    return n;
}

static int named(const char *text, int length, const char *name) {
    while (length && *name == *text) { ++name; ++text; --length; }
    return !length && !*name;
}

static void as_delivered(struct Ui *ui, int page) {
    for (int slot = 0; slot < MAX_PLACES; ++slot) ui->places[page][slot] = 0;
}

/* An entry with a name that no sensor has leaves its place as delivered. */
void ui_arrange(struct Ui *ui, const char *text) {
    for (int page = 0; page < MAX_DASHBOARDS; ++page) as_delivered(ui, page);
    for (int page = 0, slot = 0; *text && page < MAX_DASHBOARDS; ++text) {
        int length = 0;
        while (text[length] && text[length] != ',' && text[length] != '\n') ++length;
        if (named(text, length, "-")) put(ui, page, slot, UI_EMPTY);
        else for (int i = 0; i < SENSOR_COUNT; ++i) if (named(text, length, signals[i].name)) put(ui, page, slot, i);
        text += length;
        if (!*text) break;
        if (*text == ',') ++slot;
        else { ++page; slot = 0; }
    }
}

int ui_level(const struct Ui *ui, int i) {
    const struct Reading *r = &ui->now.sensors[i];
    const struct Limit *l = &ui->limits[i];
    if (!r->valid) return 0;
    if (l->has_max && r->value > l->max) return 1;
    return l->has_min && r->value < l->min ? -1 : 0;
}

/* Only a current reading above its maximum ever notifies. */
static int pending(const struct Ui *ui, int i) {
    return ui->limits[i].alert && !ui->acknowledged[i] && ui_level(ui, i) > 0;
}

static int next_alert(const struct Ui *ui) {
    for (int i = 0; i < SENSOR_COUNT; ++i) if (pending(ui, i)) return i;
    return -1;
}

static int drawn(const struct Ui *ui) {
    return ui->screen == UI_DASH || ui->screen == UI_PEAKS || ui->screen == UI_EDITOR;
}

int ui_fullscreen(const struct Ui *ui) { return drawn(ui) || (ui->popup && ui->popup != UI_SERVICE); }
int ui_list(const struct Ui *ui) { return !ui->popup && (ui->screen == UI_ALERTS || ui->screen == UI_SETTINGS); }
const char *ui_title(const struct Ui *ui) { return ui->screen == UI_ALERTS ? "Alerts" : "Settings"; }

/* A BMW list cannot show a dialog by itself. It gets a row instead. */
static void announce(struct Ui *ui) {
    if (ui->popup == UI_ALERT && !pending(ui, ui->alert_sensor)) ui->popup = UI_NONE;
    int i = next_alert(ui);
    if (ui->popup || !drawn(ui) || i < 0) return;
    ui->popup = UI_ALERT;
    ui->alert_sensor = i;
}

static void show(struct Ui *ui, int screen, int focus) {
    ui->screen = screen;
    ui->focus = focus;
    ui->editing = 0;
}

/* Places can disappear with the sensors the car reports. The frame and the picker follow. */
static void settle(struct Ui *ui) {
    int rows[UI_PICKER_ROWS], shows[MAX_PLACES], n, cursor;
    if (ui->screen != UI_DASH) return;
    n = ui_places(ui, ui->page, shows);
    if (ui->focus >= n) ui->focus = n ? n - 1 : 0;
    if (ui->popup == UI_PICKER && !ui_picker(ui, rows, &cursor, shows)) ui->popup = UI_NONE;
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
        /* After a reset only newer acquisitions count, never a cached reading. */
        if ((!ui->has_reset || (int32_t)(r.stamp - ui->reset_at) > 0) &&
            (!peak->valid || r.value > peak->value)) {
            *peak = r;
            changed = 1;
        }
        if (!ui->limits[i].has_max || r.value <= ui->limits[i].max) ui->acknowledged[i] = 0;
    }
    settle(ui);
    announce(ui);
    /* Behind the picker the screen holds still, so that turning in it is never kept waiting. */
    return popup != ui->popup || (changed && popup != UI_PICKER);
}

/* A round step giving at most 250 detents across the range. */
int ui_step(int i) {
    int range = (signals[i].max - signals[i].min) * scale(i), step = 1;
    for (int turn = 0; step * 250 < range; ++turn) step = turn % 3 == 1 ? step / 2 * 5 : step * 2;
    return step;
}

static int turned(int i, int value, int steps) {
    int step = ui_step(i), low = signals[i].min * scale(i), high = signals[i].max * scale(i);
    value = ((value + (value < 0 ? -step : step) / 2) / step + steps) * step;
    return value < low ? low : value > high ? high : value;
}

static int starting(const struct Ui *ui) {
    int i = ui->sensor;
    const struct Reading *r = &ui->now.sensors[i];
    return turned(i, r->valid ? r->value : (signals[i].min + signals[i].max) * scale(i) / 2, 0);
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

/* The saved choice can arrive after a screen was opened. The menu's status label explains it. */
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

/* Push on a place opens the picker on what the place shows. */
static void open_picker(struct Ui *ui) {
    int rows[UI_PICKER_ROWS], shows[MAX_PLACES], slots[MAX_PLACES], cursor;
    if (ui->focus >= visible(ui, ui->page, shows, slots)) return;
    ui->slot = slots[ui->focus];
    ui->choice = shows[ui->focus];
    if (!ui_picker(ui, rows, &cursor, shows)) return;
    ui->held = ui->now;
    ui->popup = UI_PICKER;
}

static void pick(struct Ui *ui, int steps, int push, int back) {
    int rows[UI_PICKER_ROWS], cursor, shows, n = ui_picker(ui, rows, &cursor, &shows);
    for (int way = steps > 0 ? 1 : -1; steps; steps -= way)
        do cursor = (cursor + way + n) % n; while (rows[cursor] <= UI_HEADING);
    ui->choice = rows[cursor];
    if (push && ui->choice == UI_RESET) as_delivered(ui, ui->page);
    else if (push) put(ui, ui->page, ui->slot, ui->choice);
    if (push || back) ui->popup = UI_NONE;
}

static void answer(struct Ui *ui, int push, uint32_t now) {
    int popup = ui->popup;
    ui->popup = UI_NONE;
    if (popup == UI_ALERT) ui->acknowledged[ui->alert_sensor] = 1;
    if (push && popup == UI_OPTIONS) {      /* Reset peaks, its only entry */
        clear(&ui->peaks);
        ui->reset_at = now;
        ui->has_reset = 1;
    }
}

void ui_key(struct Ui *ui, enum UiKey key, int steps, uint32_t now) {
    int push = key == UI_PUSH, back = key == UI_BACK;
    if (!ui_fullscreen(ui)) return;         /* BMW moves through its own lists */
    if (key != UI_TURN) steps = 0;
    if (steps > 32) steps = 32;
    if (steps < -32) steps = -32;
    settle(ui);
    if (ui->popup == UI_PICKER) {
        pick(ui, steps, push, back);
    } else if (ui->popup) {
        if (push || back) answer(ui, push, now);
    } else if (ui->screen == UI_DASH || ui->screen == UI_PEAKS) {
        int shows[MAX_PLACES], n = ui_places(ui, ui->page, shows), tilt = (key == UI_RIGHT) - (key == UI_LEFT);
        if (tilt) {
            ui->page = (ui->page + tilt + MAX_DASHBOARDS) % MAX_DASHBOARDS;
            ui->focus = 0;
        } else if (back) show(ui, UI_MENU, 0);
        else if (ui->screen == UI_PEAKS) {
            if (push) ui->popup = UI_OPTIONS;
        }
        else if (n) {
            ui->focus = ((ui->focus + steps) % n + n) % n;
            if (push) open_picker(ui);
        }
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

/* CFW takes a limited number of rows. A longer Alerts list continues behind its last row. */
int ui_rows(struct Ui *ui, char rows[][CICFW_ROW_MAX], int max) {
    static const char *const names[] = {"Dashboards", "Session peaks", "Alerts", "Settings"};
    int list[SENSOR_COUNT], n = 0, i = next_alert(ui);
    if (!rows || max <= 0) return 0;
    ui->menu_alert = i >= 0 && max > (ui->screen == UI_MENU ? 4 : 1) ? i + 1 : 0;
    if (ui->menu_alert) {
        int pos = append_text(rows[n], 0, "! ");
        pos = append_text(rows[n], pos, signals[i].name);
        pos = append_text(rows[n], pos, " ");
        pos = append_reading(rows[n], pos, i, ui->now.sensors[i], ui->now.unit);
        pos = append_text(rows[n], pos, ", limit ");
        append_reading(rows[n++], pos, i, (struct Reading){ui->limits[i].max, 1, 0}, ui->now.unit);
    }
    if (ui->screen == UI_SETTINGS) {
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
        for (int k = 0; k < 4 && n < max; ++k) append_text(rows[n++], 0, names[k]);
    }
    return n;
}

void ui_select(struct Ui *ui, int row) {
    static const int screens[] = {UI_DASH, UI_PEAKS, UI_ALERTS, UI_SETTINGS};
    int list[SENSOR_COUNT];
    if (ui_fullscreen(ui)) return;
    ui->popup = UI_NONE;        /* a question that was left without an answer */
    if (ui->menu_alert && row-- == 0) {
        /* Ignore a row that went stale between drawing and selection. */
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
    } else if (row >= 0 && row <= 3) {
        ui->page = 0;
        if (ui->service && row < 3) ui->popup = UI_SERVICE;
        else show(ui, screens[row], 0);
    }
    announce(ui);
}

unsigned ui_requested(const struct Ui *ui) {
    unsigned mask = 0;
    int sensor;
    for (int slot = 0; placed(ui, ui->page, slot, &sensor); ++slot)
        if (sensor != UI_EMPTY) mask |= sensor_inputs(sensor);
    for (int i = 0; i < SENSOR_COUNT; ++i)
        if (ui->limits[i].has_min || ui->limits[i].has_max || (ui->screen == UI_EDITOR && i == ui->sensor))
            mask |= sensor_inputs(i);
    return mask & ui->capabilities;
}
