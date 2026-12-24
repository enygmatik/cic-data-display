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
static int count, room = 32;    /* rows of the last list, and how many CFW takes */
static const char *row(int n) {
    static char rows[32][CICFW_ROW_MAX];
    count = ui_rows(&ui, rows, room);
    return n < count ? rows[n] : "";
}
static void leave_list(void) { assert(ui_list(&ui)); ui.screen = UI_MENU; }    /* Back: CFW shows the menu again */
static int places[MAX_PLACES], placed;
static int place(int page, int n) {
    placed = ui_places(&ui, page, places);
    return n < placed ? places[n] : -99;
}
/* The row of a sensor in Alerts, or -1. */
static int offered(int sensor) {
    int list[SENSOR_COUNT], n = ui_visible(&ui, list);
    for (int i = 0; i < n; ++i) if (list[i] == sensor) return i;
    return -1;
}
/* Controllers as the reader names them, with the signals they provide. */
#define BITS(...) bits((const int[]){__VA_ARGS__, -1})
static unsigned bits(const int *list) {
    unsigned mask = 0;
    while (*list >= 0) mask |= 1u << *list++;
    return mask;
}
#define N57 "DDE / D73N57B0 N57", 0x03ffffffu
#define N55 "DME / MEVD172 N55", BITS(0, 1, 2, 3, 4, 5, 9, 10, 19, 26, 27, 29)
#define N52 "DME / MSV70 N52", BITS(0, 1, 2, 3, 5, 9, 19, 26, 27, 28, 29)
#define N62 "DME / ME9N62 N62", BITS(0, 1, 9, 10)
#define N63 "DME / MSD85 N63", BITS(0, 1, 2, 4, 5, 9, 10, 26, 27)
/* A car in front of us: nothing is known until the reader names the controller. */
static void car(void) { fresh(); ui.recorded = 0; }
static void named(const char *identity, unsigned capabilities) { ui_identify(&ui, identity, capabilities); }
static void shows(int page, const int *list) {
    int n = 0;
    while (list[n] >= 0) { assert(place(page, n) == list[n]); ++n; }
    assert(placed == n);
}
#define SHOWS(page, ...) shows(page, (const int[]){__VA_ARGS__, -1})

static void navigation(void) {
    fresh();
    at(UI_DASH, 0);
    key(UI_LEFT); at(UI_DASH, 0); assert(ui.page == 2);
    key(UI_RIGHT); assert(ui.page == 0);
    /* Nothing on a dashboard can be chosen: turning and pushing do nothing. */
    turn(3); key(UI_PUSH); at(UI_DASH, 0); assert(ui.page == 0);
    key(UI_RIGHT); turn(-2); key(UI_PUSH); at(UI_DASH, 0); assert(ui.page == 1);
    key(UI_LEFT); key(UI_LEFT); at(UI_DASH, 0); assert(ui.page == 2);
    key(UI_BACK); at(UI_MENU, 0); assert(!ui_fullscreen(&ui));
    assert(!strcmp(row(0), "Dashboards") && !strcmp(row(1), "Session peaks") && !strcmp(row(2), "Alerts") && !strcmp(row(3), "Settings") && !*row(4));
    ui_select(&ui, 9); at(UI_MENU, 0);
    ui_select(&ui, 0); at(UI_DASH, 0); assert(ui.page == 0 && ui_fullscreen(&ui));
    key(UI_BACK); at(UI_MENU, 0);
    ui_select(&ui, 1); at(UI_PEAKS, 0); key(UI_BACK); at(UI_MENU, 0);
    /* Alerts is a BMW list. The keys are not ours, and a list longer than CFW takes continues. */
    ui_select(&ui, 2); at(UI_ALERTS, 0);
    assert(ui_list(&ui) && !ui_fullscreen(&ui) && !strcmp(ui_title(&ui), "Alerts"));
    turn(3); key(UI_PUSH); key(UI_BACK); at(UI_ALERTS, 0);
    assert(!strcmp(row(0), "Boost: Off") && count == 17 && !strcmp(row(16), "Since regen: Off"));
    room = 8;
    assert(!strcmp(row(0), "Boost: Off") && count == 8 && !strcmp(row(7), "More sensors"));
    ui_select(&ui, 7); at(UI_ALERTS, 7);
    assert(!strcmp(row(0), "Target MAP: Off") && count == 8 && !strcmp(row(7), "More sensors"));
    ui_select(&ui, 7); at(UI_ALERTS, 14);
    assert(!strcmp(row(0), "Ash: Off") && count == 4 && !strcmp(row(3), "First sensors"));
    ui_select(&ui, 9); at(UI_ALERTS, 14);
    ui_select(&ui, 3); at(UI_ALERTS, 0);
    room = 32;
    leave_list(); at(UI_MENU, 0);
    ui_select(&ui, 0); at(UI_DASH, 0);
}

static void peaks(void) {
    fresh();
    feed(ENGINE_RPM, 4120, 1); feed(ENGINE_RPM, 1800, 1); feed(ENGINE_RPM, 9000, 0);
    assert(ui.peaks.sensors[ENGINE_RPM].value == 4120 && !ui.now.sensors[ENGINE_RPM].valid);
    feed(CORR2, -50, 1); assert(ui.peaks.sensors[CORR2].value == -32);
    limit(COOLANT_C, 80, 100, 1);
    key(UI_BACK); ui_select(&ui, 1); turn(1); at(UI_PEAKS, 0); assert(ui.page == 0);
    /* The same pages as the dashboards, with the dial's sensor among the readings. */
    assert(place(0, 0) == BOOST_CENTIBAR && ui.peaks.sensors[OIL_C].value == 99);
    key(UI_RIGHT); at(UI_PEAKS, 0); assert(ui.page == 1);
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
    int list[SENSOR_COUNT];
    ui_select(&ui, 2); assert(ui_rows(&ui, rows, SENSOR_COUNT) == ui_visible(&ui, list));
    ui_select(&ui, offered(sensor)); assert(ui.screen == UI_EDITOR && ui.sensor == sensor && ui_fullscreen(&ui));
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
    ui_select(&ui, 2); assert(!strcmp(row(offered(COOLANT_C)), "Coolant: 80 °C to 92 °C"));
    open_editor(COOLANT_C); turn(6); at(UI_EDITOR, UI_CANCEL); key(UI_PUSH); at(UI_MENU, 0);
    /* Every sensor that some engine shows can be given any limit of its range. */
    static const char *const engines[] = {"DDE", "DME / MSD80 N54", "DME / MSV70 N52"};
    for (int n = 0; n < 3 * SENSOR_COUNT; ++n) {
        int i = n % SENSOR_COUNT, k = signals[i].decimals == 2 ? 100 : signals[i].decimals ? 10 : 1, s = ui_step(i);
        assert(s > 0 && (signals[i].max - signals[i].min) * k <= s * 250);
        if (!i) named(engines[n / SENSOR_COUNT], ~0u);
        if (offered(i) < 0) continue;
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
        assert(!strcmp(row(1), list == 3 ? "Service mode: Off" : "Boost: Off") && count == (list == 3 ? 2 : 18));
        if (list == 3) { ui_select(&ui, 1); assert(ui.service); }
        ui_select(&ui, 0); assert(ui.popup == UI_ALERT && ui.screen == UI_MENU && ui_fullscreen(&ui) && !ui_list(&ui));
        key(UI_PUSH); at(UI_MENU, 0);
    }
    fresh(); limit(COOLANT_C, -999, 100, 1); key(UI_BACK); ui_select(&ui, 2); feed(COOLANT_C, 101, 1);
    assert(!strcmp(row(1 + offered(COOLANT_C)), "Coolant: max 100 °C, alert"));
    ui_select(&ui, 1 + offered(COOLANT_C)); assert(ui.screen == UI_EDITOR && ui.sensor == COOLANT_C && ui.popup == UI_ALERT);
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
    car(); named(N57);
    assert(ui_requested(&ui) == 0x129eu);
    key(UI_RIGHT); assert(ui_requested(&ui) == 0xd48u);
    key(UI_RIGHT); assert(ui_requested(&ui) == 0x7e000u);
    /* A limit is watched from any page, and so is the sensor whose limit is being set. */
    limit(BOOST_CENTIBAR, 0, -999, 0); assert(ui_requested(&ui) == (0x7e000u | 0x18u));
    key(UI_BACK); open_editor(DPF_C); assert(ui_requested(&ui) == (0x129eu | 0x18u | 0x2000u));
    /* Nothing is asked of an engine that is not known yet. */
    car(); assert(!ui_requested(&ui));
}

static void groups(void) {
    /* Not identified yet: the pages of a diesel, and no limits to set. */
    car();
    SHOWS(0, BOOST_CENTIBAR, EXHAUST_C, COOLANT_C, INTAKE_C, LAMBDA1, RAIL_BAR, OIL_C);
    assert(ui_pages(&ui) == 3);
    key(UI_BACK); ui_select(&ui, 2);
    assert(!strcmp(row(0), "No supported sensors") && count == 1); ui_select(&ui, 0); at(UI_ALERTS, 0);
    /* A diesel. No diesel controller reports lambda: its place stays, and Alerts does not offer it. */
    car(); named(N57);
    assert(ui.engine == ENGINE_DIESEL && ui_pages(&ui) == 3);
    SHOWS(0, BOOST_CENTIBAR, EXHAUST_C, COOLANT_C, INTAKE_C, LAMBDA1, RAIL_BAR, OIL_C);
    SHOWS(1, MANIFOLD, TARGET_MAP, TARGET_RAIL, AIRFLOW, INJECTION);
    SHOWS(2, DPF_C, DPF_DROP, SOOT, ASH, REGEN, SINCE_REGEN);
    key(UI_BACK); ui_select(&ui, 2);
    static const char *const rows[] = {"Boost", "Exhaust", "Coolant", "Intake", "Rail", "Oil", "Manifold", "Target MAP", "Target rail",
                                       "Airflow", "Injection", "DPF inlet", "DPF delta", "Soot", "Ash", "Regeneration", "Since regen"};
    for (int i = 0; i < 17; ++i) assert(!strncmp(row(i), rows[i], strlen(rows[i])) && row(i)[strlen(rows[i])] == ':');
    assert(count == 17 && offered(ENGINE_RPM) < 0 && offered(LAMBDA1) < 0);
    car(); named("DDE / D73N57B0 N57", 0x03ffffffu | 1u << 27);
    assert(offered(LAMBDA1) == 4);
    /* A turbocharged petrol engine: two pages, and tilting goes round them. */
    car(); named(N55);
    assert(ui.engine == ENGINE_TURBO && ui_pages(&ui) == 2);
    SHOWS(0, BOOST_CENTIBAR, EXHAUST_C, COOLANT_C, INTAKE_C, LAMBDA1, ADVANCE, OIL_C);
    SHOWS(1, MANIFOLD, AIRFLOW);
    assert(offered(EXHAUST_C) < 0 && offered(COOLANT_C) == 1);
    key(UI_RIGHT); assert(ui.page == 1); key(UI_RIGHT); assert(ui.page == 0); key(UI_LEFT); assert(ui.page == 1);
    /* Without a turbocharger the dial shows ignition. The Engine page keeps a place for a sensor the engine lacks. */
    car(); named(N52);
    assert(ui.engine == ENGINE_ASPIRATED && ui_pages(&ui) == 2);
    SHOWS(0, ADVANCE, AIRFLOW, COOLANT_C, MANIFOLD, LAMBDA1, LOW_FUEL, OIL_C);
    SHOWS(1, LAMBDA2);
    assert(offered(AIRFLOW) < 0);
    car(); named(N62);
    assert(ui.engine == ENGINE_ASPIRATED && ui_pages(&ui) == 1);
    SHOWS(0, ADVANCE, AIRFLOW, COOLANT_C, MANIFOLD, LAMBDA1, LOW_FUEL, OIL_C);
    assert(offered(AIRFLOW) == 0 && offered(COOLANT_C) == 1 && offered(INTAKE_C) < 0 && offered(ADVANCE) < 0);
    key(UI_RIGHT); assert(ui.page == 0); key(UI_LEFT); assert(ui.page == 0);
    car(); named(N63);
    assert(ui.engine == ENGINE_TURBO && offered(BOOST_CENTIBAR) < 0);
    SHOWS(0, BOOST_CENTIBAR, EXHAUST_C, COOLANT_C, INTAKE_C, LAMBDA1, ADVANCE, OIL_C);
    /* An engine with none of them: the Engine page alone, and nothing in Alerts. */
    car(); named("DME / MSV70 N52", 1u);
    assert(ui_pages(&ui) == 1 && offered(COOLANT_C) < 0);
    SHOWS(0, ADVANCE, AIRFLOW, COOLANT_C, MANIFOLD, LAMBDA1, LOW_FUEL, OIL_C);
    /* The controller's name decides. */
    static const struct { const char *identity; unsigned capabilities; int engine; } known[] = {
        {"DME / MSD80 N53/N54", 0, ENGINE_TURBO}, {"DME / MSD80N43 N43", 0, ENGINE_ASPIRATED},
        {"DME / MSD87 N54T", 0, ENGINE_TURBO}, {"DME / N63TU2 N63", 0, ENGINE_TURBO}, {"DME / S55 S55", 0, ENGINE_TURBO},
        {"DME / DME_BX8 B58", 0, ENGINE_TURBO}, {"DME / N55_ALP N55", 0, ENGINE_TURBO}, {"DME / S63TU4 S63", 0, ENGINE_TURBO},
        {"DME / S54 S54", 0, ENGINE_ASPIRATED}, {"DME / MSS60 S65", 0, ENGINE_ASPIRATED},
        {"DDE fixture", 0, ENGINE_DIESEL}, {"DDE / D60M57A0 M57", 0, ENGINE_DIESEL},
        {"ECU / custom", 1u << 8, ENGINE_DIESEL}, {"ECU / custom", 1u << 11, ENGINE_DIESEL},
        {"ECU / custom", 0x0000f0ffu & ~(1u << 8), ENGINE_ASPIRATED}, {"ECU12", 1u << 12, ENGINE_ASPIRATED},
    };
    for (unsigned i = 0; i < sizeof known / sizeof *known; ++i) {
        car(); named(known[i].identity, known[i].capabilities); assert(ui.engine == known[i].engine);
    }
    /* A page that the engine does not have is left for the first one. */
    car(); key(UI_LEFT); assert(ui.page == 2);
    named("DDE / D60M57A0 M57", 0x03ffffffu & ~0x7e000u); assert(ui.page == 0 && ui_pages(&ui) == 2);
    car(); key(UI_RIGHT); named(N57); assert(ui.page == 1);
    named(N55); assert(ui.page == 0);
    /* Another engine: a limit on a sensor it does not show is gone, the others stay. */
    car(); named(N57); limit(EXHAUST_C, -999, 700, 1); limit(COOLANT_C, -999, 100, 1);
    named(N57); assert(ui.limits[EXHAUST_C].has_max);
    named(N55); assert(!ui.limits[EXHAUST_C].has_max && ui.limits[COOLANT_C].max == 100 && offered(EXHAUST_C) < 0);
    feed(EXHAUST_C, 900, 1); assert(!ui.popup);
    car(); named(N57); key(UI_BACK); open_editor(EXHAUST_C); ui.popup = UI_INVALID;
    named(N55); at(UI_MENU, 0); assert(!ui.popup);
}

int main(void) {
    navigation(); peaks(); editor(); alerts(); service(); polling(); groups();
    puts("UI navigation, sensor groups, peaks, limits and alerts passed");
    return 0;
}
