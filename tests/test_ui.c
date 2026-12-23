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
static int places[MAX_PLACES], placed;     /* the visible places of a page */
static int place(int page, int n) {
    placed = ui_places(&ui, page, places);
    return n < placed ? places[n] : -99;
}
static int picker[UI_PICKER_ROWS], cursor, shows, listed;
static int chosen(void) {                   /* the row under the cursor */
    listed = ui_picker(&ui, picker, &cursor, &shows);
    return listed ? picker[cursor] : -99;
}
static void pick(int choice) {
    for (int i = 0; i < UI_PICKER_ROWS && chosen() != choice; ++i) turn(1);
    assert(chosen() == choice);
    key(UI_PUSH);
}

static void navigation(void) {
    fresh();
    at(UI_DASH, 0);
    /* Tilt changes the page and puts the frame on the first place. Turning moves the frame. */
    key(UI_LEFT); at(UI_DASH, 0); assert(ui.page == 2);
    key(UI_RIGHT); assert(ui.page == 0);
    turn(3); at(UI_DASH, 3); assert(ui.page == 0 && place(0, 3) == INTAKE_C && placed == 8);
    key(UI_RIGHT); at(UI_DASH, 0); assert(ui.page == 1);
    key(UI_LEFT); key(UI_LEFT); at(UI_DASH, 0); assert(ui.page == 2);
    key(UI_RIGHT); turn(1); at(UI_DASH, 1); turn(9); at(UI_DASH, 2); turn(-3); at(UI_DASH, 7);
    key(UI_RIGHT); assert(place(1, 0) == TORQUE_NM && placed == 10);
    turn(100); at(UI_DASH, 2);                              /* 32 steps at most */
    assert(place(0, 1) == BOOST_CENTIBAR && place(0, 2) == COOLANT_C && place(0, 7) == OIL_C && place(2, 19) == UNCORRECTED);
    key(UI_PUSH); assert(ui.screen == UI_DASH && ui.popup == UI_PICKER); key(UI_BACK); at(UI_DASH, 2);
    key(UI_BACK); at(UI_MENU, 0); assert(!ui_fullscreen(&ui));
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
    /* Oil moves to the second page, and Session peaks follows. */
    key(UI_RIGHT); key(UI_PUSH); pick(OIL_C); assert(place(1, 0) == OIL_C);
    key(UI_BACK); ui_select(&ui, 1); turn(1); at(UI_PEAKS, 0); assert(ui.page == 0);
    key(UI_RIGHT); at(UI_PEAKS, 0); assert(ui.page == 1 && place(1, 0) == OIL_C && ui.peaks.sensors[OIL_C].value == 99);
    key(UI_LEFT); key(UI_LEFT); assert(ui.page == 2); key(UI_LEFT);
    key(UI_PUSH); turn(1); assert(ui.popup == UI_OPTIONS && ui.page == 1 && ui.peaks.sensors[ENGINE_RPM].valid);
    key(UI_BACK); assert(!ui.popup && ui.page == 1); key(UI_PUSH);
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
        if (s) { key(UI_BACK); if (s < 2) ui_select(&ui, s); else { open_editor(COOLANT_C); key(UI_PUSH); turn(7); } }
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
    fresh(); limit(COOLANT_C, -999, 100, 1); key(UI_BACK); ui_select(&ui, 1); key(UI_PUSH);
    feed(COOLANT_C, 101, 1); assert(ui.popup == UI_OPTIONS); key(UI_BACK); assert(ui.popup == UI_ALERT);
    /* The BMW menu shows a row, and its dialog returns to the menu. */
    fresh(); limit(COOLANT_C, -999, 100, 1); key(UI_BACK); feed(COOLANT_C, 101, 1);
    assert(!ui_fullscreen(&ui) && !strcmp(row(0), "! Coolant 101 °C, limit 100 °C") && !strcmp(row(1), "Dashboards"));
    ui_select(&ui, 0); assert(ui.popup == UI_ALERT && ui_fullscreen(&ui)); key(UI_PUSH);
    at(UI_MENU, 0); assert(!ui_fullscreen(&ui) && !strcmp(row(0), "Dashboards"));
    feed(COOLANT_C, 90, 1); feed(COOLANT_C, 101, 1); row(0); feed(COOLANT_C, 90, 1);
    ui_select(&ui, 0); at(UI_MENU, 0);                                 /* stale row does nothing */
    row(0); feed(COOLANT_C, 101, 1); ui_select(&ui, 1); assert(ui.screen == UI_PEAKS && ui.popup == UI_ALERT);
    /* The other BMW lists show the same row, and the warning returns to the menu. */
    for (int list = 2; list < 4; ++list) {
        fresh(); limit(COOLANT_C, -999, 100, 1); key(UI_BACK); ui_select(&ui, list); feed(COOLANT_C, 101, 1);
        assert(!ui.popup && ui_list(&ui) && !strcmp(row(0), "! Coolant 101 °C, limit 100 °C"));
        assert(!strcmp(row(1), list == 3 ? "Service mode: Off" : "Exhaust: Off") && count == (list == 3 ? 2 : 32));
        if (list == 3) { ui_select(&ui, 1); assert(ui.service); }
        ui_select(&ui, 0); assert(ui.popup == UI_ALERT && ui.screen == UI_MENU && ui_fullscreen(&ui) && !ui_list(&ui));
        key(UI_PUSH); at(UI_MENU, 0);
    }
    fresh(); limit(COOLANT_C, -999, 100, 1); key(UI_BACK); ui_select(&ui, 2); feed(COOLANT_C, 101, 1);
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
    key(UI_LEFT); assert(ui_requested(&ui) == 0xfff7e000u);
    limit(BOOST_CENTIBAR, 0, -999, 0); assert(ui_requested(&ui) == (0xfff7e000u | 0x18u));
    ui.capabilities = 0x18u; assert(ui_requested(&ui) == 0x18u);
    assert(ui_supported(&ui, BOOST_CENTIBAR) && !ui_supported(&ui, COOLANT_C) && !ui_supported(&ui, GEARBOX_C));
    int list[SENSOR_COUNT]; assert(ui_visible(&ui, list) == 3 && place(0, 0) == EXHAUST_C && placed == 8 && place(2, 0) == -99 && !placed);
    /* A page without places: only tilt and Back do something. */
    turn(1); key(UI_PUSH); at(UI_DASH, 0); assert(ui.page == 2);
    key(UI_RIGHT); at(UI_DASH, 0); assert(ui.page == 0);
    ui.capabilities = 0; key(UI_BACK); ui_select(&ui, 2);
    assert(!strcmp(row(0), "No supported sensors") && count == 1); ui_select(&ui, 0); at(UI_ALERTS, 0);
    /* Reading follows the places of the page shown, and a limit is read on every page. */
    fresh(); ui.recorded = 0; ui.capabilities = 0xffffffffu;
    key(UI_RIGHT); key(UI_PUSH); pick(OIL_C);
    assert(place(1, 0) == OIL_C && ui_requested(&ui) == (0x80df9u | 4u));
    key(UI_LEFT); assert(ui_requested(&ui) == 0x121fu);
    turn(7); key(UI_PUSH); pick(UI_EMPTY); assert(place(0, 7) == UI_EMPTY && ui_requested(&ui) == 0x121bu);
    limit(OIL_C, -999, 120, 0); assert(ui_requested(&ui) == 0x121fu);
    key(UI_LEFT); assert(ui_requested(&ui) == (0xfff7e000u | 4u));
    /* A place holding a sensor the car lacks: shown without a reading on the first page, hidden on the others. */
    fresh(); ui.recorded = 0; ui.capabilities = 0xffffffffu;
    ui_arrange(&ui, "Gearbox\nBattery\n");
    assert(place(0, 0) == GEARBOX_C && placed == 8 && place(1, 0) == POWER_KW && placed == 9);
    /* The frame follows when places disappear. */
    key(UI_RIGHT); turn(-1); at(UI_DASH, 8);
    ui.capabilities = 0x18u | 1u << 5; feed(COOLANT_C, 92, 1); at(UI_DASH, 1); assert(place(1, 0) == MANIFOLD && place(1, 1) == ATMOSPHERE && placed == 2);
}

static void picking(void) {
    /* Push opens the list on what the place shows. Push again puts the chosen sensor there. */
    fresh(); turn(3); key(UI_PUSH);
    assert(ui.popup == UI_PICKER && chosen() == INTAKE_C && shows == INTAKE_C && listed == SENSOR_COUNT + 5);
    assert(picker[0] == UI_HEADING && picker[1] == EXHAUST_C && picker[9] == UI_HEADING - 1 && picker[10] == TORQUE_NM);
    assert(picker[listed - 2] == UI_EMPTY && picker[listed - 1] == UI_RESET);
    key(UI_RIGHT); key(UI_LEFT); assert(ui.popup == UI_PICKER && ui.page == 0);     /* tilt does nothing */
    turn(6); assert(chosen() == OIL_C); key(UI_PUSH); at(UI_DASH, 3); assert(place(0, 3) == OIL_C && place(0, 7) == OIL_C);
    key(UI_PUSH); assert(chosen() == OIL_C && shows == OIL_C); turn(-3); assert(chosen() == BATTERY_DECIVOLT);
    key(UI_BACK); at(UI_DASH, 3); assert(place(0, 3) == OIL_C);                     /* Back changes nothing */
    /* Turning skips the headings and goes round. */
    key(UI_PUSH); turn(-7); assert(chosen() == EXHAUST_C); turn(-1); assert(chosen() == UI_RESET);
    turn(1); assert(chosen() == EXHAUST_C); turn(8); assert(chosen() == TORQUE_NM);
    for (int i = 0; i < 2 * UI_PICKER_ROWS; ++i) { turn(i % 5 - 2 ? i % 5 - 2 : 7); assert(chosen() > UI_HEADING); }
    /* An emptied place stays a place. */
    pick(UI_EMPTY); at(UI_DASH, 3); assert(place(0, 3) == UI_EMPTY && placed == 8);
    key(UI_PUSH); assert(chosen() == UI_EMPTY && shows == UI_EMPTY); key(UI_BACK);
    /* Reset restores this page only. */
    key(UI_RIGHT); key(UI_PUSH); pick(COOLANT_C); turn(1); key(UI_PUSH); pick(COOLANT_C);
    assert(place(1, 0) == COOLANT_C && place(1, 1) == COOLANT_C);
    key(UI_LEFT); turn(4); key(UI_PUSH); pick(UI_RESET); at(UI_DASH, 4);
    assert(place(0, 3) == INTAKE_C && place(0, 7) == OIL_C && place(1, 0) == COOLANT_C);
    /* The dial takes the sensors that read well on it, and cannot be emptied. */
    turn(-3); key(UI_PUSH); assert(chosen() == BOOST_CENTIBAR && listed == 7 && picker[0] == BOOST_CENTIBAR);
    assert(picker[1] == ENGINE_RPM && picker[2] == TORQUE_NM && picker[3] == POWER_KW && picker[4] == PEDAL &&
           picker[5] == RAIL_BAR && picker[6] == UI_RESET);
    pick(ENGINE_RPM); at(UI_DASH, 1); assert(place(0, 1) == ENGINE_RPM);
    /* The screen behind the list holds still, and a warning waits for the list to close. */
    fresh(); limit(COOLANT_C, -999, 100, 1); turn(2); key(UI_PUSH);
    frame.sensors[COOLANT_C].value = 101; assert(!ui_sample(&ui, &frame));
    assert(ui.popup == UI_PICKER && ui.held.sensors[COOLANT_C].value == 92 && ui.now.sensors[COOLANT_C].value == 101);
    key(UI_BACK); assert(ui.popup == UI_ALERT); key(UI_PUSH);
    frame.sensors[COOLANT_C].value = 102; assert(ui_sample(&ui, &frame));
    /* Service mode arriving closes it. */
    fresh(); key(UI_PUSH); ui_service(&ui, 1); at(UI_MENU, 0);
    /* In the car the list holds what the engine provides. */
    fresh(); ui.recorded = 0; ui.capabilities = 0xffffffffu; turn(4); key(UI_PUSH);
    assert(chosen() == EXHAUST_C && shows == BATTERY_DECIVOLT && listed == SENSOR_COUNT - 4 + 5);
    for (int i = 0; i < listed; ++i) assert(picker[i] != BATTERY_DECIVOLT && picker[i] != GEARBOX_C && picker[i] != FILTERED);
    /* The chosen row can disappear: the next key starts from the first sensor. */
    turn(5); assert(chosen() == OIL_C); ui.capabilities &= ~4u; turn(1); assert(chosen() == INTAKE_C);
    /* A group the engine has nothing of gets no heading. */
    ui.capabilities = 0x18u | 1u << 5; assert(chosen() == BOOST_CENTIBAR && listed == 8 && picker[0] == UI_HEADING && picker[2] == UI_HEADING - 1 && picker[5] == ATMOSPHERE && picker[6] == UI_EMPTY);
    ui.capabilities = 0; feed(COOLANT_C, 92, 1); at(UI_DASH, 4); assert(place(0, 4) == BATTERY_DECIVOLT);
    key(UI_PUSH); at(UI_DASH, 4); turn(-3); key(UI_PUSH); at(UI_DASH, 1);          /* nothing to list */
    /* The file names sensors, so an update that reorders them keeps the arrangement. */
    char text[UI_ARRANGEMENT];
    fresh(); assert(ui_arrangement(&ui, text) == 3 && !strcmp(text, "\n\n\n"));
    turn(3); key(UI_PUSH); pick(OIL_C); key(UI_RIGHT); key(UI_PUSH); pick(UI_EMPTY); key(UI_LEFT); turn(6); key(UI_PUSH); pick(ENGINE_RPM);
    ui_arrangement(&ui, text); assert(!strcmp(text, ",,,Oil\n-\n\n"));
    fresh(); ui_arrange(&ui, text); assert(place(0, 3) == OIL_C && place(1, 0) == UI_EMPTY && place(0, 6) == ENGINE_RPM);
    ui_arrange(&ui, "Oil,Coolant,-,Oi,Oils\n\n,Target rail,,,,,,,,,,,,,,,,,,Soot,Ash\nAsh\n");
    assert(place(0, 0) == OIL_C && place(0, 1) == BOOST_CENTIBAR && place(0, 2) == UI_EMPTY && place(0, 3) == INTAKE_C && place(0, 4) == BATTERY_DECIVOLT);
    assert(place(1, 0) == TORQUE_NM && place(2, 0) == DPF_C && place(2, 1) == TARGET_RAIL && place(2, 19) == SOOT);
    ui_arrange(&ui, "-,-\n"); assert(place(0, 0) == UI_EMPTY && place(0, 1) == BOOST_CENTIBAR && place(2, 1) == DPF_DROP);
    ui_arrange(&ui, ",Rail"); assert(place(0, 0) == EXHAUST_C && place(0, 1) == RAIL_BAR);
    ui_arrangement(&ui, text); assert(!strcmp(text, ",Rail\n\n\n"));
}

int main(void) {
    navigation(); peaks(); editor(); alerts(); service(); polling(); picking();
    puts("UI navigation, places, peaks, limits and alerts passed");
    return 0;
}
