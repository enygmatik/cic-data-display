/* Navigation, limit and alert rules from docs/ui/ui-demo.html. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ui.h"
#include "values.h"

static struct Ui ui;
static struct DashboardFrame frame;
static uint32_t clock_ms = 1000;

static void feed(int sensor, int value, int valid) {
    frame.sensors[sensor].value = value;
    frame.sensors[sensor].valid = valid;
    ++clock_ms;
    for (int i = 0; i < SENSOR_COUNT; ++i) frame.sensors[i].stamp = clock_ms;
    ui_sample(&ui, &frame);
}
static void key(enum UiKey k) { ui_key(&ui, k, 0, clock_ms); }
static void turn(int n) { ui_key(&ui, UI_TURN, n, clock_ms); }
static void fresh(void) {
    memset(&ui, 0, sizeof ui);
    memset(&frame, 0, sizeof frame);
    test_frame(&frame);
    ui.recorded = 1;
    ui_select(&ui, 0);
    feed(COOLANT_C, 92, 1);
}
#define at(s, f) assert(ui.screen == (int)(s) && ui.focus == (int)(f) && !ui.popup)
static void limit(int sensor, int min, int max, int alert) {
    ui.limits[sensor] = (struct Limit){min, max, min != -999, max != -999, (unsigned char)alert};
}
static int count;       /* rows of the last list, with as much room as CFW gives */
static const char *row(int n) {
    static char rows[32][CICFW_ROW_MAX];
    count = ui_rows(&ui, rows, 32);
    return n < count ? rows[n] : "";
}
static void leave_list(void) { assert(ui_list(&ui)); ui.screen = UI_MENU; }    /* Back: CFW shows the menu again */

static void navigation(void) {
    fresh();
    at(UI_DASH, 0);
    turn(-1); assert(ui.page == 2);
    turn(4); assert(ui.page == 0);
    turn(1); key(UI_PUSH); at(UI_MENU, 0); assert(!ui_fullscreen(&ui));
    assert(!strcmp(row(0), "Dashboards") && !strcmp(row(1), "Session peaks") && !strcmp(row(2), "Alerts") && !strcmp(row(3), "Settings") && !*row(4));
    ui_select(&ui, 9); at(UI_MENU, 0);
    ui_select(&ui, 0); at(UI_DASH, 0); assert(ui.page == 0 && ui_fullscreen(&ui));
    key(UI_BACK); at(UI_MENU, 0);
    ui_select(&ui, 1); at(UI_PEAKS, 0); key(UI_BACK); at(UI_MENU, 0);
    /* Alerts is a BMW list. The keys are not ours, and a list longer than CFW takes continues. */
    char expected[CICFW_ROW_MAX];
    ui_select(&ui, 2); at(UI_ALERTS, 0);
    assert(ui_list(&ui) && !ui_fullscreen(&ui) && !strcmp(ui_title(&ui), "Alerts"));
    turn(3); key(UI_PUSH); key(UI_BACK); at(UI_ALERTS, 0);
    snprintf(expected, sizeof expected, "%s: Off", signals[0].name);
    assert(SENSOR_COUNT == 38 && !strcmp(row(0), expected) && count == 32 && !strcmp(row(31), "More sensors"));
    ui_select(&ui, 31); at(UI_ALERTS, 31);
    snprintf(expected, sizeof expected, "%s: Off", signals[31].name);
    assert(!strcmp(row(0), expected) && count == 8 && !strcmp(row(7), "First sensors"));
    ui_select(&ui, 9); at(UI_ALERTS, 31);
    ui_select(&ui, 7); at(UI_ALERTS, 0);
    leave_list(); at(UI_MENU, 0);
    ui_select(&ui, 0); at(UI_DASH, 0);
}

static void peaks(void) {
    fresh();
    feed(ENGINE_RPM, 4120, 1); feed(ENGINE_RPM, 1800, 1); feed(ENGINE_RPM, 9000, 0);
    assert(ui.peaks.sensors[ENGINE_RPM].value == 4120 && !ui.now.sensors[ENGINE_RPM].valid);
    feed(CORR2, -50, 1); assert(ui.peaks.sensors[CORR2].value == -32);
    limit(COOLANT_C, 80, 100, 1);
    key(UI_PUSH); ui_select(&ui, 1); turn(1);
    key(UI_RIGHT); assert(ui.popup == UI_OPTIONS); key(UI_BACK); assert(!ui.popup && ui.page == 1);
    key(UI_PUSH); turn(1); assert(ui.popup == UI_OPTIONS && ui.peaks.sensors[ENGINE_RPM].valid);
    key(UI_PUSH);                                           /* Reset peaks, without a question */
    assert(!ui.popup && ui.page == 1 && !ui.peaks.sensors[ENGINE_RPM].valid && ui.limits[COOLANT_C].max == 100);
    /* The cached frame predates the reset and cannot seed it. */
    ui_sample(&ui, &frame); assert(!ui.peaks.sensors[COOLANT_C].valid && ui.now.sensors[COOLANT_C].valid);
    feed(COOLANT_C, 91, 1); assert(ui.peaks.sensors[COOLANT_C].value == 91);
    ui_suspend(&ui); assert(!ui.now.sensors[COOLANT_C].valid && ui.peaks.sensors[COOLANT_C].valid);
    ui_new_session(&ui); assert(!ui.peaks.sensors[COOLANT_C].valid && ui.limits[COOLANT_C].has_max);
}

static void open_editor(int sensor) {
    ui.screen = UI_MENU; ui.popup = 0;
    char rows[SENSOR_COUNT][CICFW_ROW_MAX];
    ui_select(&ui, 2); assert(ui_rows(&ui, rows, SENSOR_COUNT) == SENSOR_COUNT);
    ui_select(&ui, sensor); assert(ui.screen == UI_EDITOR && ui.sensor == sensor && ui_fullscreen(&ui));
}

static void editor(void) {
    fresh();
    open_editor(COOLANT_C); at(UI_EDITOR, UI_MAX_ON);
    turn(-1); at(UI_EDITOR, UI_MAX_ON);                    /* disabled value is skipped */
    turn(1); at(UI_EDITOR, UI_MIN_ON); turn(1); at(UI_EDITOR, UI_SAVE); turn(-2);
    key(UI_PUSH); assert(ui.draft.has_max && ui.draft.max == 92);
    turn(-1); key(UI_PUSH); assert(ui.editing); turn(8); assert(ui.draft.max == 100);
    key(UI_BACK); assert(ui.draft.max == 92 && ui.screen == UI_EDITOR && !ui.editing);
    key(UI_PUSH); turn(8); key(UI_PUSH); assert(ui.draft.max == 100);
    turn(2); at(UI_EDITOR, UI_MIN_ON); key(UI_PUSH); turn(1); at(UI_EDITOR, UI_NOTIFY); key(UI_PUSH);
    key(UI_BACK); at(UI_MENU, 0); assert(!ui.limits[COOLANT_C].has_max);   /* Back drops the draft */
    open_editor(COOLANT_C); key(UI_PUSH); turn(1); at(UI_EDITOR, UI_MIN_ON); key(UI_PUSH);
    assert(ui.draft.max == ui.draft.min);
    turn(2); at(UI_EDITOR, UI_SAVE); key(UI_PUSH); assert(ui.popup == UI_INVALID);
    key(UI_PUSH); at(UI_EDITOR, UI_SAVE); assert(!ui.limits[COOLANT_C].has_max);
    turn(-3); at(UI_EDITOR, UI_MIN_AT); key(UI_PUSH); turn(-12); key(UI_PUSH); turn(3); key(UI_PUSH);
    at(UI_MENU, 0); assert(ui.limits[COOLANT_C].min == 80 && ui.limits[COOLANT_C].max == 92);
    ui_select(&ui, 2); assert(!strcmp(row(COOLANT_C), "Coolant: 80 °C to 92 °C"));
    open_editor(COOLANT_C); turn(6); at(UI_EDITOR, UI_CANCEL); key(UI_PUSH); at(UI_MENU, 0);
    for (int i = 0; i < SENSOR_COUNT; ++i) {
        int k = signals[i].decimals == 2 ? 100 : signals[i].decimals ? 10 : 1, s = ui_step(i);
        assert(s > 0 && (signals[i].max - signals[i].min) * k <= s * 250);
        open_editor(i);
        if (!ui.draft.has_max) key(UI_PUSH);
        ui.focus = UI_MAX_AT; key(UI_PUSH);
        for (int n = 0; n < 9; ++n) turn(32);
        assert(ui.draft.max == signals[i].max * k);
        for (int n = 0; n < 9; ++n) turn(-32);
        assert(ui.draft.max == signals[i].min * k);
    }
    assert(ui_step(COOLANT_C) == 1 && ui_step(EXHAUST_C) == 5 && ui_step(ENGINE_RPM) == 50 && ui_step(BOOST_CENTIBAR) == 2);
}

static void alerts(void) {
    int screens[] = {UI_DASH, UI_PEAKS, UI_EDITOR};
    for (int s = 0; s < 3; ++s) {
        fresh(); limit(COOLANT_C, 80, 100, 1);
        if (s) { key(UI_PUSH); if (s < 2) ui_select(&ui, s); else { open_editor(COOLANT_C); key(UI_PUSH); turn(7); } }
        int focus = ui.focus, editing = ui.editing, draft = ui.draft.max;
        feed(COOLANT_C, 72, 1); assert(!ui.popup && ui_level(&ui, COOLANT_C) == -1);   /* color only */
        feed(COOLANT_C, 80, 1); assert(!ui_level(&ui, COOLANT_C));
        feed(COOLANT_C, 100, 1); assert(!ui.popup && !ui_level(&ui, COOLANT_C));
        feed(COOLANT_C, 101, 1); assert(ui.popup == UI_ALERT && ui.alert_sensor == COOLANT_C);
        turn(3); key(UI_PUSH);
        at(screens[s], focus); assert(ui.editing == editing && ui.draft.max == draft && ui_level(&ui, COOLANT_C) == 1);
        feed(COOLANT_C, 105, 1); assert(!ui.popup);
        feed(COOLANT_C, 0, 0); assert(!ui_level(&ui, COOLANT_C));
        feed(COOLANT_C, 105, 1); assert(!ui.popup);                    /* stale data does not rearm */
        feed(COOLANT_C, 100, 1); feed(COOLANT_C, 101, 1); assert(ui.popup == UI_ALERT);
        feed(COOLANT_C, 0, 0); assert(!ui.popup);                      /* not shown while stale */
        feed(COOLANT_C, 101, 1); assert(ui.popup == UI_ALERT);         /* unacknowledged returns */
        feed(COOLANT_C, 90, 1); assert(!ui.popup);
    }
    fresh(); limit(COOLANT_C, 80, 100, 0); feed(COOLANT_C, 120, 1);
    assert(!ui.popup && ui_level(&ui, COOLANT_C) == 1);
    /* Two sensors: one dialog after the other. */
    fresh(); limit(COOLANT_C, -999, 100, 1); limit(OIL_C, -999, 90, 1);
    feed(COOLANT_C, 101, 1); assert(ui.alert_sensor == OIL_C || ui.alert_sensor == COOLANT_C);
    int first = ui.alert_sensor; key(UI_BACK); assert(ui.popup == UI_ALERT && ui.alert_sensor != first);
    key(UI_PUSH); assert(!ui.popup && ui.screen == UI_DASH);
    /* A menu on screen is answered before the alert replaces it. */
    fresh(); limit(COOLANT_C, -999, 100, 1); key(UI_PUSH); ui_select(&ui, 1); key(UI_PUSH);
    feed(COOLANT_C, 101, 1); assert(ui.popup == UI_OPTIONS); key(UI_BACK); assert(ui.popup == UI_ALERT);
    /* The BMW menu shows a row, and its dialog returns to the menu. */
    fresh(); limit(COOLANT_C, -999, 100, 1); key(UI_PUSH); feed(COOLANT_C, 101, 1);
    assert(!ui_fullscreen(&ui) && !strcmp(row(0), "! Coolant 101 °C, limit 100 °C") && !strcmp(row(1), "Dashboards"));
    ui_select(&ui, 0); assert(ui.popup == UI_ALERT && ui_fullscreen(&ui)); key(UI_PUSH);
    at(UI_MENU, 0); assert(!ui_fullscreen(&ui) && !strcmp(row(0), "Dashboards"));
    feed(COOLANT_C, 90, 1); feed(COOLANT_C, 101, 1); row(0); feed(COOLANT_C, 90, 1);
    ui_select(&ui, 0); at(UI_MENU, 0);                                 /* stale row does nothing */
    row(0); feed(COOLANT_C, 101, 1); ui_select(&ui, 1); assert(ui.screen == UI_PEAKS && ui.popup == UI_ALERT);
    /* The other BMW lists show the same row, and the warning returns to the menu. */
    for (int list = 2; list < 4; ++list) {
        fresh(); limit(COOLANT_C, -999, 100, 1); key(UI_PUSH); ui_select(&ui, list); feed(COOLANT_C, 101, 1);
        assert(!ui.popup && ui_list(&ui) && !strcmp(row(0), "! Coolant 101 °C, limit 100 °C"));
        assert(!strcmp(row(1), list == 3 ? "Service mode: Off" : "Exhaust: Off") && count == (list == 3 ? 2 : 32));
        if (list == 3) { ui_select(&ui, 1); assert(ui.service); }
        ui_select(&ui, 0); assert(ui.popup == UI_ALERT && ui.screen == UI_MENU && ui_fullscreen(&ui) && !ui_list(&ui));
        key(UI_PUSH); at(UI_MENU, 0);
    }
    fresh(); limit(COOLANT_C, -999, 100, 1); key(UI_PUSH); ui_select(&ui, 2); feed(COOLANT_C, 101, 1);
    assert(!strcmp(row(1 + COOLANT_C), "Coolant: max 100 °C, alert"));
    ui_select(&ui, 1 + COOLANT_C); assert(ui.screen == UI_EDITOR && ui.sensor == COOLANT_C && ui.popup == UI_ALERT);
}

static void service(void) {
    static const int screens[] = {UI_DASH, UI_PEAKS, UI_ALERTS};
    fresh(); limit(COOLANT_C, 80, 100, 1); key(UI_BACK);
    ui_select(&ui, 3); at(UI_SETTINGS, 0);
    assert(ui_list(&ui) && !ui_fullscreen(&ui) && !strcmp(ui_title(&ui), "Settings"));
    assert(!strcmp(row(0), "Service mode: Off") && count == 1);
    turn(3); key(UI_PUSH); ui_select(&ui, 4); assert(!ui.service);          /* the keys are BMW's */
    ui_select(&ui, 0); at(UI_SETTINGS, 0); assert(ui.service && !strcmp(row(0), "Service mode: On. Engine reading is stopped"));
    ui.reading = 1; assert(!strcmp(row(0), "Service mode: On. Stopping engine reading...")); ui.reading = 0;
    ui_select(&ui, 0); assert(!ui.service);
    ui_select(&ui, 0); leave_list(); assert(ui.service);
    for (int i = 0; i < 3; ++i) {
        /* A BMW popup asks. Until it is turned off, no screen opens. */
        ui_select(&ui, i); assert(ui.popup == UI_SERVICE && ui.screen == UI_MENU && !ui_fullscreen(&ui) && !ui_list(&ui));
        ui_answer(&ui, 0); at(UI_MENU, 0); assert(ui.service);
        ui_select(&ui, i); ui_select(&ui, i); assert(ui.popup == UI_SERVICE);       /* left without an answer */
        ui_answer(&ui, 1); at(UI_MENU, 0); assert(!ui.service);
        ui_answer(&ui, 1); at(UI_MENU, 0);
        ui_select(&ui, i); at(screens[i], 0);
        assert(ui.peaks.sensors[COOLANT_C].valid && ui.limits[COOLANT_C].max == 100);
        ui.screen = UI_MENU; ui_service(&ui, 1);
    }
    ui_select(&ui, 3); at(UI_SETTINGS, 0);
    /* The saved choice arrives after a drawn screen opened: back to the menu. A BMW list stays. */
    ui_service(&ui, 0); ui_service(&ui, 1); at(UI_SETTINGS, 0);
    ui_service(&ui, 0); leave_list(); ui_select(&ui, 1); at(UI_PEAKS, 0);
    ui_service(&ui, 1); at(UI_MENU, 0); assert(ui.service && !ui_fullscreen(&ui));
}

static void polling(void) {
    fresh(); ui.recorded = 0; ui.capabilities = 0xffffffffu;
    assert(ui_requested(&ui) == 0x121fu);
    turn(2); assert(ui_requested(&ui) == 0xfff7e000u);
    limit(BOOST_CENTIBAR, 0, -999, 0); assert(ui_requested(&ui) == (0xfff7e000u | 0x18u));
    ui.capabilities = 0x18u; assert(ui_requested(&ui) == 0x18u);
    assert(ui_supported(&ui, BOOST_CENTIBAR) && !ui_supported(&ui, COOLANT_C) && !ui_supported(&ui, GEARBOX_C));
    int list[SENSOR_COUNT]; assert(ui_visible(&ui, -1, list) == 3 && ui_visible(&ui, 0, list) == 8 && !ui_visible(&ui, 2, list));
    ui.capabilities = 0; key(UI_BACK); ui_select(&ui, 2);
    assert(!strcmp(row(0), "No supported sensors") && count == 1); ui_select(&ui, 0); at(UI_ALERTS, 0);
}

int main(void) {
    navigation(); peaks(); editor(); alerts(); service(); polling();
    puts("UI navigation, peaks, limits and alerts passed");
    return 0;
}
