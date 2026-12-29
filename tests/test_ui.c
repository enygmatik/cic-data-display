#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "core/ui.h"
#include "values.h"

/* This file is also built with every page switched on, as test_ui_pages. */
enum { ALL_PAGES = PAGES_SHOWN > 1 };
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
static void push(int row) { ui_select(&ui, row, clock_ms); }
static void fresh(void) {
    memset(&ui, 0, sizeof ui);
    memset(&frame, 0, sizeof frame);
    test_frame(&frame);
    ui_identify(&ui, "DDE / D73N57B0 N57", 0x03ffffffu);
    push(0);
    feed(COOLANT_C, 92, 1);
}
#define at(s) assert(ui.screen == (int)(s) && !ui.asking && ui_list(&ui) == ((s) != UI_MENU))
static int titled(const char *text) {
    char title[ROW_MAX];
    ui_title(&ui, title);
    return !strcmp(title, text);
}
static void limit(int sensor, int min, int max) {
    ui.limits[sensor] = (struct Limit){min, max, min != -999, max != -999};
}
static int count, room = 31;
static const char *row(int n) {
    static char rows[32][ROW_MAX];
    count = ui_rows(&ui, rows, room);
    return n < count ? rows[n] : "";
}
static void menu(void) { ui_home(&ui); row(0); }
static void next_page(void) { row(0); push(count - 1); }
/* The row with this text, or the last row. */
static int find(const char *text) {
    int n = 0;
    while (strcmp(row(n), text) && n < count) ++n;
    return n;
}
static int has(const char *text) { return find(text) < count; }
static void choose(const char *text) { int n = find(text); if (n == count) { fprintf(stderr, "no row \"%s\"\n", text); assert(0); } push(n); }
static int places[MAX_PLACES], placed;
static int place(int page, int n) {
    placed = ui_places(&ui, page, places);
    return n < placed ? places[n] : -99;
}
static int offered(int sensor) {
    int list[SENSOR_COUNT], n = ui_visible(&ui, list);
    for (int i = 0; i < n; ++i) if (list[i] == sensor) return i;
    return -1;
}
#define N57 "DDE / D73N57B0 N57", 0x03ffffffu
#define N55 "DME / MEVD172 N55", BITS(0, 1, 2, 3, 4, 5, 9, 10, 19, 26, 27, 29)
#define N52 "DME / MSV70 N52", BITS(0, 1, 2, 3, 5, 9, 19, 26, 27, 28, 29)
#define N62 "DME / ME9N62 N62", BITS(0, 1, 9, 10)
#define N63 "DME / MSD85 N63", BITS(0, 1, 2, 4, 5, 9, 10, 26, 27)
static void car(void) { fresh(); ui.engine = ENGINE_UNKNOWN; ui.capabilities = 0; }
static void named(const char *identity, unsigned capabilities) { ui_identify(&ui, identity, capabilities); }
static void shows(int page, const int *list) {
    int n = 0;
    while (list[n] >= 0) { assert(place(page, n) == list[n]); ++n; }
    assert(placed == n);
}
#define SHOWS(page, ...) shows(page, (const int[]){__VA_ARGS__, -1})

#define BITS(...) bits((const int[]){__VA_ARGS__, -1})
static unsigned bits(const int *list) {
    unsigned mask = 0;
    while (*list >= 0) mask |= 1u << *list++;
    return mask;
}

static void navigation(void) {
    fresh();
    at(UI_DASH); assert(titled("Engine"));
    menu(); at(UI_MENU);
    assert(!strcmp(row(0), "Monitoring") && !strcmp(row(1), "Session peaks") && !strcmp(row(2), "Alerts") && !strcmp(row(3), "Settings") && !*row(4));
    push(9); push(-1); at(UI_MENU);
    push(1); at(UI_PEAKS); assert(titled("Session peaks")); menu();
    push(2); at(UI_ALERTS); assert(titled("Alerts"));
    char rows[LEAST_ROWS][ROW_MAX];
    assert(!ui_rows(&ui, rows, LEAST_ROWS - 1) && !ui_rows(&ui, NULL, 31) && ui_rows(&ui, rows, LEAST_ROWS) >= 6);
    if (!ALL_PAGES) {
        assert(!strcmp(row(0), "Coolant: Off") && count == 6 && !strcmp(row(5), "Rail: Off"));
        push(6); push(-1); at(UI_ALERTS);
        return;
    }
    assert(!strcmp(row(0), "Coolant: Off") && count == 17 && !strcmp(row(16), "Since regen: Off"));
    room = 10;
    assert(!strcmp(row(0), "Coolant: Off") && count == 10 && !strcmp(row(9), "More sensors"));
    push(9); at(UI_ALERTS); assert(!strcmp(row(0), "Airflow: Off") && count == 9 && !strcmp(row(8), "First sensors"));
    push(10); assert(!strcmp(row(0), "Airflow: Off"));
    push(8); at(UI_ALERTS); assert(!strcmp(row(0), "Coolant: Off"));
    push(9); row(0); push(0); at(UI_SENSOR); assert(titled("Airflow")); choose("Back to Alerts"); assert(!strcmp(row(0), "Coolant: Off"));
    room = 31;
}

#define ROWS(...) lists((const char *const[]){__VA_ARGS__, NULL}, ALL_PAGES)
#define ROWS_ONLY(...) lists((const char *const[]){__VA_ARGS__, NULL}, 0)
static void lists(const char *const *rows, int more) {
    int n = 0;
    for (; rows[n]; ++n) if (strcmp(row(n), rows[n])) { fprintf(stderr, "row %d: \"%s\", not \"%s\"\n", n, row(n), rows[n]); assert(0); }
    assert(count == n + more);
}
static void dashboard(void) {
    static const char *const reasons[] = {"Engine data OK", "Finding the engine...", "Diagnosis not available",
        "No answer. Ignition on?", "Lost. Reconnecting...", "Engine not supported", "Stopped. Reopen app"};
    fresh(); feed(LAMBDA1, 0, 0);
    ROWS("Engine data OK", "Coolant: 92 °C", "Oil: 99 °C", "Intake: 42 °C", "Exhaust: 328 °C", "Boost: 0.84 bar", "Lambda 1: --", "Rail: 1210 bar");
    for (int i = 0; i < 8; ++i) { push(i); at(UI_DASH); assert(ui.page == 0); }
    push(40); push(-1); at(UI_DASH); assert(ui.page == 0);
    for (int link = LINK_OK; link <= LINK_STOPPED; ++link) { ui.link = (enum Link)link; assert(!strcmp(row(0), reasons[link])); }
    ui.link = LINK_OK;
    ui_suspend(&ui); assert(!strcmp(row(1), "Coolant: --"));
    ui_sample(&ui, &frame);
    /* A warning takes the place of the status. Confirming it leaves the reading marked. */
    limit(COOLANT_C, 80, 110);
    feed(COOLANT_C, 110, 1); assert(!strcmp(row(0), "Engine data OK") && !strcmp(row(1), "Coolant: 110 °C"));
    feed(COOLANT_C, 118, 1);
    assert(!strcmp(row(0), "! Coolant 118 °C, limit 110 °C") && !strcmp(row(1), "Coolant: 118 °C HIGH") && count == 8 + ALL_PAGES);
    ui.link = LINK_LOST; assert(!strncmp(row(0), "! Coolant", 9)); ui.link = LINK_OK; row(0);
    push(3); assert(!strncmp(row(0), "! Coolant", 9));
    push(0); at(UI_DASH);
    assert(!strcmp(row(0), "Engine data OK") && !strcmp(row(1), "Coolant: 118 °C HIGH"));
    feed(COOLANT_C, 119, 1); assert(!strcmp(row(0), "Engine data OK"));
    feed(COOLANT_C, 110, 1); feed(COOLANT_C, 111, 1); assert(!strncmp(row(0), "! Coolant 111", 13));
    /* The row on the screen can be older than the readings: a push counts for what it showed. */
    feed(COOLANT_C, 100, 1); push(0); feed(COOLANT_C, 111, 1); assert(!strncmp(row(0), "! Coolant 111", 13));
    feed(COOLANT_C, 100, 1); row(0); feed(COOLANT_C, 111, 1); push(0); assert(!strncmp(row(0), "! Coolant 111", 13));
    limit(OIL_C, -999, 90); feed(OIL_C, 99, 1);
    int first = !strncmp(row(0), "! Coolant", 9); push(0);
    assert(!strncmp(row(0), first ? "! Oil" : "! Coolant", 5)); push(0); assert(!strcmp(row(0), "Engine data OK"));
    feed(COOLANT_C, 79, 1); assert(!strcmp(row(1), "Coolant: 79 °C LOW") && !strcmp(row(0), "Engine data OK"));
    feed(COOLANT_C, 0, 0); assert(!strcmp(row(1), "Coolant: --"));
    fresh(); ui_identify(&ui, "DME / MSD80 N54", ~0u);
    ROWS("Engine data OK", "Coolant: 92 °C", "Oil: 99 °C", "Intake: 42 °C", "Exhaust: 328 °C", "Boost: 0.84 bar", "Lambda 1: 1.01", "Ignition: 14.5 °");
    ui_identify(&ui, "DME / MSV70 N52", ~0u);
    ROWS("Engine data OK", "Coolant: 92 °C", "Oil: 99 °C", "Ignition: 14.5 °", "Airflow: 76.8 g/s", "Manifold: 1840 hPa", "Lambda 1: 1.01", "Fuel supply: 5.24 bar");
    if (!ALL_PAGES) return;
    fresh();
    assert(!strcmp(row(8), "Next page: Air and fuel"));
    push(8); at(UI_DASH); assert(ui.page == 1 && titled("Air and fuel"));
    assert(!strcmp(row(1), "Manifold: 1840 hPa") && count == 7 && !strcmp(row(6), "Next page: Filter"));
    next_page(); assert(ui.page == 2 && !strcmp(row(7), "Next page: Engine") && count == 8);
    next_page(); assert(ui.page == 0);
    ui_identify(&ui, "DME / ME9N62 N62", BITS(0, 1, 9, 10)); assert(!*row(8) && count == 8);
}

static void peaks(void) {
    fresh();
    feed(MANIFOLD, 2400, 1); feed(MANIFOLD, 1800, 1); feed(MANIFOLD, 4000, 0);
    assert(ui.peaks.sensors[MANIFOLD].value == 2400 && !ui.now.sensors[MANIFOLD].valid);
    feed(BOOST_CENTIBAR, -50, 1); assert(ui.peaks.sensors[BOOST_CENTIBAR].value == 84);
    fresh(); limit(COOLANT_C, 80, 85); feed(COOLANT_C, 84, 1); feed(COOLANT_C, 90, 1); feed(COOLANT_C, 84, 1); feed(LAMBDA1, 0, 0);
    menu(); push(1); at(UI_PEAKS);
    /* The highest values, without a mark for a limit. */
    ui.peaks.sensors[LAMBDA1].valid = 0; ui.peaks.sensors[COOLANT_C].value = 90;
    if (!ALL_PAGES) ROWS("Coolant: 90 °C", "Oil: 99 °C", "Intake: 42 °C", "Exhaust: 328 °C", "Boost: 0.84 bar", "Lambda 1: --", "Rail: 1210 bar", "Reset peaks");
    for (int i = -1; i < 7; ++i) push(i);
    at(UI_PEAKS); assert(!strcmp(row(0), "Coolant: 90 °C")); push(count); assert(!strcmp(row(0), "Coolant: 90 °C"));
    if (ALL_PAGES) {
        assert(!strcmp(row(7), "Next page: Air and fuel") && !strcmp(row(8), "Reset peaks") && count == 9);
        push(7); at(UI_PEAKS); assert(ui.page == 1 && titled("Session peaks") && !strcmp(row(0), "Manifold: 1840 hPa"));
        choose("Next page: Filter"); choose("Next page: Engine"); assert(ui.page == 0);
    }
    choose("Reset peaks"); at(UI_PEAKS);
    for (int i = 0; i < 7; ++i) assert(strstr(row(i), ": --"));
    assert(ui.limits[COOLANT_C].max == 85);
    ui_sample(&ui, &frame); assert(!strcmp(row(0), "Coolant: --") && ui.now.sensors[COOLANT_C].valid);
    feed(COOLANT_C, 81, 1); assert(!strcmp(row(0), "Coolant: 81 °C"));
    ui_suspend(&ui); assert(!ui.now.sensors[COOLANT_C].valid && !strcmp(row(0), "Coolant: 81 °C"));
    ui_new_session(&ui); assert(!ui.peaks.sensors[COOLANT_C].valid && ui.limits[COOLANT_C].has_max);
}

static void open_sensor(int sensor) {
    int list[SENSOR_COUNT];
    menu(); push(!!ui.menu_alert + 2); row(0); assert(count == ui_visible(&ui, list) + !!ui.menu_alert);
    push(!!ui.menu_alert + offered(sensor)); at(UI_SENSOR); assert(ui.sensor == sensor && titled(signals[sensor].name)); row(0);
}
static void open_limit(int sensor, int minimum) {
    open_sensor(sensor); push(!!ui.menu_alert + minimum); at(UI_VALUES); row(0);
}
static int value_of(int sensor, const char *text) {
    char expected[ROW_MAX];
    for (int v = signals[sensor].min * sensor_scale(sensor); v <= signals[sensor].max * sensor_scale(sensor); ++v) {
        append_reading(expected, 0, sensor, (struct Reading){v, 1, 0}, CELSIUS);
        if (!strcmp(expected, text)) return v;
    }
    fprintf(stderr, "not a value: \"%s\"\n", text);
    assert(0); return 0;
}
/* The values on the screen, between the rows around them. */
static int values_shown(int sensor, int *values, int *less, int *more) {
    char rows[31][ROW_MAX];
    int n = ui_rows(&ui, rows, 31), at = !!ui.menu_alert, found = 0;
    assert(n <= 31 && !strcmp(rows[at], "Off") && !strcmp(rows[n - 1], "Back to Alerts"));
    *less = !strcmp(rows[++at], "Lower values");
    *more = !strcmp(rows[n - 2], "Higher values");
    for (at += *less; at < n - 1 - *more; ++at) values[found++] = value_of(sensor, rows[at]);
    return found;
}
/* Goes down to the lowest value and up to the highest. No list repeats a value or leaves one out. */
static void whole_range(int sensor, int low, int high, int extra) {
    int v[31], less, more, n = values_shown(sensor, v, &less, &more), step = ui_step(sensor), last;
    for (int tries = 0; less; ++tries) {
        int before = v[0];
        assert(tries < 300); choose("Lower values"); n = values_shown(sensor, v, &less, &more);
        assert(n && v[0] < before && v[n - 1] >= before - step);
    }
    assert(v[0] == low);
    for (last = v[0]; ; ) {
        for (int i = 1; i < n; last = v[i++]) {
            assert(v[i] > last && v[i] - last <= step && (v[i] % step == 0 || v[i] == high || v[i] == extra));
        }
        if (!more) break;
        choose("Higher values"); n = values_shown(sensor, v, &less, &more);
        assert(less && n && v[0] > last && v[0] - last <= step); last = v[0];
    }
    assert(last == high);
}

static void setup(void) {
    fresh();
    open_sensor(COOLANT_C);
    ROWS_ONLY("Maximum: Off", "Minimum: Off", "Back to Alerts");
    push(3); push(-1); at(UI_SENSOR);
    push(0); at(UI_VALUES); assert(titled("Coolant maximum") && has("92 °C") && has("Lower values") && has("Higher values") && count == 30);
    push(count); push(-1); at(UI_VALUES);
    choose("100 °C"); at(UI_SENSOR); assert(ui.limits[COOLANT_C].has_max && ui.limits[COOLANT_C].max == 100);
    ROWS_ONLY("Maximum: 100 °C", "Minimum: Off", "Back to Alerts");
    push(1); at(UI_VALUES); assert(titled("Coolant minimum")); choose("80 °C"); at(UI_SENSOR);
    assert(!strcmp(row(1), "Minimum: 80 °C") && ui.limits[COOLANT_C].min == 80);
    push(2); at(UI_ALERTS); assert(has("Coolant: 80 °C to 100 °C"));
    /* Leaving a list of values changes nothing. */
    open_limit(COOLANT_C, 0); assert(has("100 °C")); choose("Back to Alerts"); at(UI_ALERTS);
    open_limit(COOLANT_C, 1); menu(); assert(ui.limits[COOLANT_C].min == 80 && ui.limits[COOLANT_C].max == 100);
    /* A maximum stays above the minimum, and the other way round. */
    open_limit(COOLANT_C, 0); whole_range(COOLANT_C, 81, 150, 100);
    open_limit(COOLANT_C, 1); whole_range(COOLANT_C, -50, 99, 80);
    open_limit(COOLANT_C, 0); choose("Off"); at(UI_SENSOR);
    assert(!ui.limits[COOLANT_C].has_max && !strcmp(row(0), "Maximum: Off"));
    push(0); choose("100 °C");
    push(1); choose("Off"); assert(!ui.limits[COOLANT_C].has_min && ui.limits[COOLANT_C].has_max);
    /* The list starts around the limit, then the reading, then the middle of the range. */
    limit(COOLANT_C, -999, 130); open_limit(COOLANT_C, 0); assert(has("130 °C"));
    limit(COOLANT_C, -999, -999); open_limit(COOLANT_C, 0); assert(has("92 °C") && !has("130 °C"));
    feed(COOLANT_C, 0, 0); open_limit(COOLANT_C, 0); assert(has("50 °C") && !has("92 °C")); feed(COOLANT_C, 92, 1);
    limit(COOLANT_C, 120, -999); open_limit(COOLANT_C, 0); assert(!strcmp(row(1), "121 °C"));
    limit(COOLANT_C, -999, 60); open_limit(COOLANT_C, 1); assert(has("59 °C") && !has("60 °C") && !has("Higher values"));
    /* A stored limit between two steps is offered as it is. */
    fresh(); limit(EXHAUST_C, -999, 703); open_limit(EXHAUST_C, 0);
    assert(find("703 °C") == find("700 °C") + 1 && find("705 °C") == find("703 °C") + 1);
    whole_range(EXHAUST_C, -50, 1100, 703);
    /* There is no value below the lowest one. */
    feed(EXHAUST_C, 0, 0); limit(EXHAUST_C, -999, -50); open_limit(EXHAUST_C, 1); ROWS_ONLY("Off", "Back to Alerts"); push(1); at(UI_ALERTS);
    open_limit(EXHAUST_C, 1); push(0); at(UI_SENSOR);
    static const char *const engines[] = {"DDE", "DME / MSD80 N54", "DME / MSV70 N52"};
    int seen = 0;
    for (int e = 0; e < 3; ++e) for (int i = 0; i < SENSOR_COUNT; ++i) {
        int k = sensor_scale(i), low = signals[i].min * k, high = signals[i].max * k;
        assert(ui_step(i) > 0 && high - low <= ui_step(i) * 250);
        fresh(); named(engines[e], ~0u);
        if (offered(i) < 0 || i == REGEN) continue;
        ++seen;
        for (int minimum = 0; minimum < 2; ++minimum) {
            /* With a warning in the first row, too. */
            for (int warn = 0; warn < 2; ++warn) {
                int other = i == COOLANT_C ? OIL_C : COOLANT_C;
                limit(other, -999, warn ? 0 : -999);
                open_limit(i, minimum); assert(!!ui.menu_alert == warn);
                whole_range(i, low, high, low);
            }
            limit(i == COOLANT_C ? OIL_C : COOLANT_C, -999, -999);
        }
    }
    assert(seen >= 18);
    assert(ui_step(COOLANT_C) == 1 && ui_step(EXHAUST_C) == 5 && ui_step(SINCE_REGEN) == 200 && ui_step(BOOST_CENTIBAR) == 2);
}

static void alerts(void) {
    fresh(); limit(COOLANT_C, 80, 100); menu(); push(1);
    int before = (row(0), count);
    feed(COOLANT_C, 72, 1); row(0); assert(count == before && ui_level(&ui, COOLANT_C) == -1);
    feed(COOLANT_C, 80, 1); assert(!ui_level(&ui, COOLANT_C));
    feed(COOLANT_C, 100, 1); row(0); assert(count == before && !ui_level(&ui, COOLANT_C));
    feed(COOLANT_C, 101, 1); assert(!strcmp(row(0), "! Coolant 101 °C, limit 100 °C") && count == before + 1);
    push(0); at(UI_PEAKS); row(0); assert(count == before && ui_level(&ui, COOLANT_C) == 1);
    feed(COOLANT_C, 105, 1); row(0); assert(count == before);
    feed(COOLANT_C, 0, 0); assert(!ui_level(&ui, COOLANT_C)); feed(COOLANT_C, 105, 1); row(0); assert(count == before);
    feed(COOLANT_C, 100, 1); feed(COOLANT_C, 101, 1); row(0); assert(count == before + 1);
    feed(COOLANT_C, 0, 0); row(0); assert(count == before);
    feed(COOLANT_C, 101, 1); row(0); assert(count == before + 1);
    choose("Reset peaks"); assert(!ui.peaks.sensors[OIL_C].valid && !strncmp(row(0), "! Coolant", 9));     /* the rows below it still work */
    fresh(); limit(COOLANT_C, 80, -999); feed(COOLANT_C, 120, 1); assert(!strcmp(row(0), "Engine data OK"));      /* a minimum never warns */
    feed(COOLANT_C, 72, 1); assert(!strcmp(row(0), "Engine data OK") && ui_level(&ui, COOLANT_C) == -1);
    /* On every list a push on the warning confirms it, and the list stays. */
    for (int screen = UI_MENU; screen <= UI_SETTINGS; ++screen) {
        fresh(); limit(COOLANT_C, -999, 100); limit(OIL_C, -999, 100);
        ui.peaks.sensors[COOLANT_C].value = 101;     /* so that its row in Session peaks stays the same */
        if (screen == UI_SENSOR) open_sensor(INTAKE_C); else if (screen == UI_VALUES) open_limit(INTAKE_C, 0);
        else { menu(); if (screen) push(screen == UI_SETTINGS ? 3 : screen - 1); }
        assert(ui.screen == screen);
        char first[ROW_MAX]; strcpy(first, row(0)); before = count;
        feed(COOLANT_C, 101, 1); feed(OIL_C, 101, 1);
        char warning[ROW_MAX]; strcpy(warning, row(0)); assert(warning[0] == '!');
        push(0); assert(ui.screen == screen && row(0)[0] == '!' && strcmp(row(0), warning));
        push(0); assert(ui.screen == screen && !strcmp(row(0), first) && count == before && !ui.limits[INTAKE_C].has_max);
        /* A warning that is over by the time of the push does nothing. */
        feed(COOLANT_C, 90, 1); feed(COOLANT_C, 101, 1); row(0); feed(COOLANT_C, 90, 1);
        push(0); assert(ui.screen == screen && !ui.service && !ui.limits[INTAKE_C].has_max && !strcmp(row(0), first));
    }
    fresh(); limit(COOLANT_C, -999, 100); menu(); push(3); feed(COOLANT_C, 101, 1);
    assert(!strcmp(row(1), "Service mode: Off") && count == 2); push(1); assert(ui.service);
    fresh(); limit(COOLANT_C, -999, 100); menu(); push(2); feed(COOLANT_C, 101, 1);
    assert(!strcmp(row(1 + offered(COOLANT_C)), "Coolant: max 100 °C")); choose("Coolant: max 100 °C"); at(UI_SENSOR);
    /* A new maximum warns again. Without one the warning is gone. */
    row(0); push(0); assert(!strcmp(row(0), "Maximum: 100 °C")); push(0); choose("95 °C"); assert(!strcmp(row(0), "! Coolant 101 °C, limit 95 °C"));
    push(1); choose("Off"); assert(!strcmp(row(0), "Maximum: Off") && count == 3);
}

static void service(void) {
    static const int screens[] = {UI_DASH, UI_PEAKS, UI_ALERTS};
    fresh(); limit(COOLANT_C, 80, 100); menu();
    push(3); at(UI_SETTINGS); assert(titled("Settings"));
    assert(!strcmp(row(0), "Service mode: Off") && count == 1);
    push(4); assert(!ui.service);
    push(0); at(UI_SETTINGS); assert(ui.service && !strcmp(row(0), "Service mode: On. Engine reading is stopped"));
    ui.reading = 1; assert(!strcmp(row(0), "Service mode: On. Stopping engine reading...")); ui.reading = 0;
    push(0); assert(!ui.service);
    push(0); menu(); assert(ui.service);
    for (int i = 0; i < 3; ++i) {
        push(i); assert(ui.asking && ui.screen == UI_MENU && !ui_list(&ui));
        ui_answer(&ui, 0); at(UI_MENU); assert(ui.service);
        push(i); push(i); assert(ui.asking && ui.screen == UI_MENU);
        ui_answer(&ui, 1); at(UI_MENU); assert(!ui.service);
        ui.service = 1; ui_answer(&ui, 1); at(UI_MENU); assert(ui.service); ui.service = 0;     /* nobody asked */
        push(i); at(screens[i]);
        assert(ui.peaks.sensors[COOLANT_C].valid && ui.limits[COOLANT_C].max == 100);
        menu(); ui.service = 1;
    }
    push(3); at(UI_SETTINGS);
}

static void polling(void) {
    car(); named(N57);
    assert(ui_requested(&ui) == 0x129eu);
    limit(OIL_C, 0, -999); assert(ui_requested(&ui) == 0x129eu); limit(OIL_C, -999, -999);
    if (ALL_PAGES) {
        next_page(); assert(ui_requested(&ui) == 0xd48u);
        next_page(); assert(ui_requested(&ui) == 0x7e000u);
        limit(BOOST_CENTIBAR, 0, -999); assert(ui_requested(&ui) == (0x7e000u | 0x18u));
        open_sensor(DPF_C); assert(ui_requested(&ui) == (0x129eu | 0x18u | 0x2000u)); push(0); at(UI_VALUES);
        assert(ui_requested(&ui) == (0x129eu | 0x18u | 0x2000u));
    }
    car(); assert(!ui_requested(&ui));
}

static void all_pages(void) {
    car();
    SHOWS(0, COOLANT_C, OIL_C, INTAKE_C, EXHAUST_C, BOOST_CENTIBAR, LAMBDA1, RAIL_BAR);
    assert(ui_pages(&ui) == 3);
    menu(); push(2);
    assert(!strcmp(row(0), "No supported sensors") && count == 1); push(0); at(UI_ALERTS);
    car(); named(N57);
    assert(ui.engine == ENGINE_DIESEL && ui_pages(&ui) == 3);
    assert(!strcmp(ui_page_title(&ui, 0), "Engine") && !strcmp(ui_page_title(&ui, 2), "Filter") && !*ui_page_title(&ui, 3));
    SHOWS(0, COOLANT_C, OIL_C, INTAKE_C, EXHAUST_C, BOOST_CENTIBAR, LAMBDA1, RAIL_BAR);
    SHOWS(1, MANIFOLD, TARGET_MAP, TARGET_RAIL, AIRFLOW, INJECTION);
    SHOWS(2, DPF_C, DPF_DROP, SOOT, ASH, REGEN, SINCE_REGEN);
    menu(); push(2);
    static const char *const rows[] = {"Coolant", "Oil", "Intake", "Exhaust", "Boost", "Rail", "Manifold", "Target MAP", "Target rail",
                                       "Airflow", "Injection", "DPF inlet", "DPF delta", "Soot", "Ash", "Regeneration", "Since regen"};
    for (int i = 0; i < 17; ++i) assert(!strncmp(row(i), rows[i], strlen(rows[i])) && row(i)[strlen(rows[i])] == ':');
    assert(count == 17 && offered(ATMOSPHERE) < 0 && offered(LAMBDA1) < 0);
    car(); named("DDE / D73N57B0 N57", 0x03ffffffu | 1u << 27);
    assert(offered(LAMBDA1) == 5);
    car(); named(N55);
    assert(ui.engine == ENGINE_TURBO && ui_pages(&ui) == 2);
    SHOWS(0, COOLANT_C, OIL_C, INTAKE_C, EXHAUST_C, BOOST_CENTIBAR, LAMBDA1, ADVANCE);
    SHOWS(1, MANIFOLD, AIRFLOW);
    assert(offered(EXHAUST_C) < 0 && offered(COOLANT_C) == 0);
    next_page(); assert(ui.page == 1); next_page(); assert(ui.page == 0);
    car(); named(N52);
    assert(ui.engine == ENGINE_ASPIRATED && ui_pages(&ui) == 2);
    SHOWS(0, COOLANT_C, OIL_C, ADVANCE, AIRFLOW, MANIFOLD, LAMBDA1, LOW_FUEL);
    SHOWS(1, LAMBDA2);
    assert(offered(AIRFLOW) < 0);
    car(); named(N62);
    assert(ui.engine == ENGINE_ASPIRATED && ui_pages(&ui) == 1);
    SHOWS(0, COOLANT_C, OIL_C, ADVANCE, AIRFLOW, MANIFOLD, LAMBDA1, LOW_FUEL);
    assert(offered(AIRFLOW) == 1 && offered(COOLANT_C) == 0 && offered(INTAKE_C) < 0 && offered(ADVANCE) < 0);
    car(); named(N63);
    assert(ui.engine == ENGINE_TURBO && offered(BOOST_CENTIBAR) < 0);
    SHOWS(0, COOLANT_C, OIL_C, INTAKE_C, EXHAUST_C, BOOST_CENTIBAR, LAMBDA1, ADVANCE);
    car(); named("DME / MSV70 N52", 1u);
    assert(ui_pages(&ui) == 1 && offered(COOLANT_C) < 0);
    SHOWS(0, COOLANT_C, OIL_C, ADVANCE, AIRFLOW, MANIFOLD, LAMBDA1, LOW_FUEL);
    car(); ui.page = 2;
    named("DDE / D60M57A0 M57", 0x03ffffffu & ~0x7e000u); assert(ui.page == 0 && ui_pages(&ui) == 2);
    car(); ui.page = 1; named(N57); assert(ui.page == 1);
    named(N55); assert(ui.page == 0);
}

static void one_page(void) {
    static const int diesel[] = {COOLANT_C, OIL_C, INTAKE_C, EXHAUST_C, BOOST_CENTIBAR, RAIL_BAR};
    car(); assert(ui_pages(&ui) == 1);
    named(N57); assert(ui_pages(&ui) == 1);
    SHOWS(0, COOLANT_C, OIL_C, INTAKE_C, EXHAUST_C, BOOST_CENTIBAR, LAMBDA1, RAIL_BAR);
    for (int i = 0; i < 6; ++i) assert(offered(diesel[i]) == i);
    assert(offered(SOOT) < 0 && offered(MANIFOLD) < 0 && offered(LAMBDA1) < 0);
    car(); named(N55); assert(ui_pages(&ui) == 1 && offered(COOLANT_C) == 0 && offered(MANIFOLD) < 0);
    car(); named(N52); assert(ui_pages(&ui) == 1 && offered(MANIFOLD) == 3 && offered(LAMBDA2) < 0);
    /* A limit on a sensor that is no longer shown goes when the engine is recognized. */
    car(); assert(ui_restore(&ui, 1, (struct Limit){0, 100, 0, 1}) && ui_restore(&ui, 15, (struct Limit){0, 300, 0, 1}));
    named(N57); assert(ui.limits[COOLANT_C].max == 100 && !ui.limits[SOOT].has_max);
    assert(ui_requested(&ui) == 0x129eu);
}

static void engines(void) {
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
    car(); named(N57); limit(EXHAUST_C, -999, 700); limit(COOLANT_C, -999, 100);
    named(N57); assert(ui.limits[EXHAUST_C].has_max);
    named(N55); assert(!ui.limits[EXHAUST_C].has_max && ui.limits[COOLANT_C].max == 100 && offered(EXHAUST_C) < 0);
    feed(EXHAUST_C, 900, 1); row(0); assert(!ui.menu_alert);
    /* The list of a sensor that the engine turns out not to have becomes Alerts. Others stay. */
    for (int values = 0; values < 2; ++values) {
        car(); named(N57); if (values) open_limit(EXHAUST_C, 0); else open_sensor(EXHAUST_C);
        named(N55); at(UI_ALERTS); assert(!strcmp(row(0), "Coolant: Off"));
        car(); named(N57); if (values) open_limit(COOLANT_C, 0); else open_sensor(COOLANT_C);
        named(N55); assert(ui.screen == (values ? UI_VALUES : UI_SENSOR) && ui.sensor == COOLANT_C);
    }
}

/* Limits read back from storage name their sensor by the reader's number. */
static void stored(void) {
    car();
    assert(ui_restore(&ui, 1, (struct Limit){0, 100, 0, 1}));
    assert(ui.limits[COOLANT_C].max == 100 && ui.limits[COOLANT_C].has_max && !ui.limits[COOLANT_C].has_min);
    named(N57); feed(COOLANT_C, 101, 1); assert(ui_level(&ui, COOLANT_C) == 1 && !strncmp(row(0), "! Coolant", 9));
    car();
    assert(ui_restore(&ui, 12, (struct Limit){100, 650, 1, 1}));
    assert(ui.limits[EXHAUST_C].min == 100 && ui.limits[EXHAUST_C].max == 650 && ui.limits[EXHAUST_C].has_min);
    named(N55); assert(!ui.limits[EXHAUST_C].has_max && !ui.limits[EXHAUST_C].has_min);
    car();
    struct Limit none[SENSOR_COUNT];
    memcpy(none, ui.limits, sizeof none);
    assert(!ui_restore(&ui, 99, (struct Limit){0, 100, 0, 1}));       /* no such sensor */
    assert(!ui_restore(&ui, 1, (struct Limit){0, 151, 0, 1}));        /* above the range of coolant */
    assert(!ui_restore(&ui, 1, (struct Limit){-51, 0, 1, 0}));
    assert(!ui_restore(&ui, 1, (struct Limit){90, 90, 1, 1}));
    assert(!ui_restore(&ui, 1, (struct Limit){80, 90, 0, 0}));
    assert(!memcmp(none, ui.limits, sizeof none));
    assert(ui_restore(&ui, 1, (struct Limit){80, 0, 1, 0}) && ui.limits[COOLANT_C].min == 80);
    assert(ui_restore(&ui, 32, (struct Limit){0, 250, 0, 1}) && ui.limits[BOOST_CENTIBAR].max == 250);
}

int main(void) {
    navigation(); dashboard(); peaks(); setup(); alerts(); service(); polling(); engines(); stored();
    if (ALL_PAGES) all_pages(); else one_page();
    puts("UI navigation, sensor groups, peaks, limits and alerts passed");
    return 0;
}
