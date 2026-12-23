#include "ui.h"

static int scale(int i) { return signals[i].decimals == 2 ? 100 : signals[i].decimals ? 10 : 1; }

int ui_supported(const struct Ui *ui, int i) {
    unsigned raw = sensor_inputs(i);
    return ui->recorded || (raw && (raw & ui->capabilities) == raw);
}

/* The first page keeps its fixed arrangement. Others hide what the car lacks. */
int ui_visible(const struct Ui *ui, int page, int out[SENSOR_COUNT]) {
    int n = 0;
    for (int i = 0; i < SENSOR_COUNT; ++i)
        if (page < 0 ? ui_supported(ui, i) : signals[i].page == page && (!page || ui_supported(ui, i)))
            out[n++] = i;
    return n;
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
    announce(ui);
    return changed || popup != ui->popup;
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
    if (ui->popup) {
        if (push || back) answer(ui, push, now);
    } else if (ui->screen == UI_DASH || ui->screen == UI_PEAKS) {
        ui->page = (ui->page + steps % MAX_DASHBOARDS + MAX_DASHBOARDS) % MAX_DASHBOARDS;
        if (ui->screen == UI_PEAKS && (push || key == UI_RIGHT)) ui->popup = UI_OPTIONS;
        else if (push || back) show(ui, UI_MENU, 0);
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
        int total = ui_visible(ui, -1, list), room = max - n;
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
        int total = ui_visible(ui, -1, list);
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
    for (int i = 0; i < SENSOR_COUNT; ++i)
        if (signals[i].page == ui->page || ui->limits[i].has_min || ui->limits[i].has_max ||
            (ui->screen == UI_EDITOR && i == ui->sensor)) mask |= sensor_inputs(i);
    return mask & ui->capabilities;
}
