/* Renders every approved screen. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "draw.h"
#include "values.h"

static struct Ui ui;
static unsigned char *pixels;

static const unsigned char *at(int x, int y) { return pixels + (y * 1280 + x) * 4; }
static int near(int x, int y, unsigned rgb) {
    const unsigned char *p = at(x, y);
    return abs(p[2] - (int)(rgb >> 16)) + abs(p[1] - (int)(rgb >> 8 & 255)) + abs(p[0] - (int)(rgb & 255)) < 40;
}
static void shot(void) {
    memset(pixels, 0xa5, 1280 * 480 * 4 + 64);
    draw_ui(&ui, "21:23", pixels, 1280, 480);
    for (int i = 0; i < 64; ++i) assert(pixels[1280 * 480 * 4 + i] == 0xa5);
    for (int i = 0; i < 1280 * 480; ++i) assert(pixels[i * 4 + 3] == 255);
}
/* Sending only the changed areas must give the same screen as sending all of it. */
static long update(unsigned char *shown) {
    struct Area areas[MAX_AREAS];
    long sent = 0;
    shot();
    int n = changed_areas(shown, pixels, 1280, 480, areas);
    assert(n >= 0 && n <= MAX_AREAS);
    for (int i = 0; i < n; ++i) {
        const struct Area *a = &areas[i];
        assert(a->x >= 0 && a->y >= 0 && a->width > 0 && a->height > 0 && a->x + a->width <= 1280 && a->y + a->height <= 480);
        for (int y = a->y; y < a->y + a->height; ++y)
            memcpy(shown + (y * 1280 + a->x) * 4, at(a->x, y), (size_t)a->width * 4);
        sent += (long)a->width * a->height;
    }
    assert(!memcmp(shown, pixels, 1280 * 480 * 4));
    return sent;
}
static void coolant(int v) {
    struct DashboardFrame f = ui.now;
    f.sensors[COOLANT_C] = (struct Reading){v, 1, 1};
    ui_sample(&ui, &f);
}
static void start(int screen) {
    struct DashboardFrame f;
    memset(&ui, 0, sizeof ui);
    memset(&f, 0, sizeof f);
    test_frame(&f);
    ui.recorded = 1;
    ui_select(&ui, 0);
    ui_sample(&ui, &f);
    ui.limits[COOLANT_C] = (struct Limit){80, 100, 1, 1, 1};
    ui.peaks.sensors[EXHAUST_C].value = 612;
    ui.peaks.sensors[ENGINE_RPM].value = 4120;
    if (screen == UI_DASH) return;
    ui_key(&ui, UI_BACK, 0, 0);
    if (screen == UI_MENU) return;
    ui_select(&ui, screen == UI_PEAKS ? 1 : 2);
    if (screen == UI_PEAKS) return;
    char rows[SENSOR_COUNT + 1][CICFW_ROW_MAX];
    ui_rows(&ui, rows, SENSOR_COUNT + 1);
    ui_select(&ui, COOLANT_C);
}

/* The warning replaces the screen: no dial behind it, the controller with OK, a red icon. */
static void warning_shown(void) {
    int red = 0;
    assert(near(182, 305, 0x11131c) && near(900, 440, 0x11131c));
    assert(near(218, 240, 0x3d4753) && near(154, 118, 0xff7a2f));
    for (int y = 38; y < 110; ++y) for (int x = 244; x < 330; ++x) red += near(x, y, 0xff3b24);
    assert(red > 100);
}
static void warning_stays_live(void) {
    unsigned char *before = malloc(1280 * 480 * 4);
    int text = 0;
    assert(before);
    memcpy(before, pixels, 1280 * 480 * 4);
    coolant(103); assert(ui.popup == UI_ALERT); shot();
    for (int y = 0; y < 480; ++y) {
        assert(!memcmp(before + y * 1280 * 4, at(0, y), 240 * 4));        /* the controller does not move */
        if (memcmp(before + (y * 1280 + 240) * 4, at(240, y), 1040 * 4)) { assert(y > 150 && y < 210); ++text; }
    }
    assert(text > 10);
    free(before);
}
/* The longest texts stay on the screen, in both units. */
static void warning_fits(void) {
    for (int unit = 0; unit < 2; ++unit) for (int i = 0; i < SENSOR_COUNT; ++i) {
        int most = signals[i].max * (signals[i].decimals == 2 ? 100 : signals[i].decimals ? 10 : 1);
        start(UI_DASH);
        ui.now.unit = (enum TemperatureUnit)unit;
        ui.limits[i] = (struct Limit){0, most, 0, 1, 1};
        ui.now.sensors[i] = (struct Reading){most, 1, 1};
        ui.popup = UI_ALERT;
        ui.alert_sensor = i;
        shot();
        for (int y = 0; y < 480; ++y) for (int x = 1250; x < 1280; ++x) assert(near(x, y, 0x11131c));
    }
}

static void turn(int steps) { ui_key(&ui, UI_TURN, steps, 0); }
static void key(enum UiKey k) { ui_key(&ui, k, 0, 0); }
static int orange(int x, int y) { return near(x, y, 0xff7a2f); }
static int divided(int y) { return near(140, y, 0x6877a1); }        /* a line between two rows of a page */
/* Turns in the open picker to a row and takes it. */
static void pick(int choice) {
    int rows[UI_PICKER_ROWS], cursor, shows;
    for (int i = 0; i < UI_PICKER_ROWS && ui_picker(&ui, rows, &cursor, &shows) && rows[cursor] != choice; ++i) turn(1);
    assert(rows[cursor] == choice);
    key(UI_PUSH);
}
static unsigned char *kept;
static void keep(void) { shot(); memcpy(kept, pixels, 1280 * 480 * 4); }
/* Pixels that differ from the kept screen, all of which must be inside the box. */
static int moved(int left, int top, int right, int bottom) {
    int n = 0;
    shot();
    for (int y = 0; y < 480; ++y) for (int x = 0; x < 1280; ++x) {
        if (!memcmp(kept + (y * 1280 + x) * 4, at(x, y), 4)) continue;
        if (x < left || x >= right || y < top || y >= bottom) {
            fprintf(stderr, "pixel %d,%d changed outside %d,%d to %d,%d\n", x, y, left, top, right, bottom);
            abort();
        }
        ++n;
    }
    return n;
}

static void places(void) {
    /* The frame is on one place, and moving it redraws the two places only. */
    start(UI_DASH); turn(4); shot();
    assert(orange(960, 106) && orange(960, 178) && orange(806, 142) && orange(1114, 142) && !orange(960, 8) && !orange(960, 80));
    keep(); turn(1); assert(moved(800, 100, 1120, 282) > 500 && orange(960, 204) && !orange(960, 106));
    turn(-4); shot(); assert(orange(320, 98) && orange(148, 240) && orange(492, 240));     /* around the dial */
    /* The dial follows its sensor: half of 8000 RPM lights half of it. */
    key(UI_PUSH); pick(ENGINE_RPM); ui.now.sensors[ENGINE_RPM].value = 4000; shot();
    assert(near(265, 138, 0xf04a3a) && near(375, 138, 0x5c1a22));
    ui.now.sensors[ENGINE_RPM].value = 9000; shot(); assert(near(458, 305, 0xf04a3a));
    key(UI_PUSH); pick(BOOST_CENTIBAR); ui.now.sensors[BOOST_CENTIBAR].value = -50; shot(); assert(near(182, 305, 0x5c1a22));
    /* Boost and Rail are both in bar. The middle of the dial names the sensor. */
    ui.now.sensors[BOOST_CENTIBAR].valid = ui.now.sensors[RAIL_BAR].valid = 0; keep();
    key(UI_PUSH); pick(RAIL_BAR); shot();
    int named = 0;
    for (int y = 235; y < 300; ++y) named += memcmp(kept + (y * 1280 + 262) * 4, at(262, y), 116 * 4) != 0;
    assert(named > 8);
    /* An emptied place is a faint box with no reading. Session peaks leaves it out. */
    start(UI_DASH); key(UI_RIGHT); shot(); assert(divided(120) && !divided(160));
    keep(); key(UI_PUSH); pick(UI_EMPTY); assert(moved(50, 10, 380, 96) > 500);
    int bright = 0;
    for (int y = 30; y < 76; ++y) for (int x = 70; x < 360; ++x) bright += near(x, y, 0xdbe7ff);
    assert(!bright && orange(200, 29));
    key(UI_BACK); ui_select(&ui, 1); key(UI_RIGHT); shot();
    assert(divided(139) && !divided(120));              /* three rows, not four */
    for (int y = 0; y < 410; ++y) for (int x = 0; x < 1280; x += 3) assert(!orange(x, y));  /* and no frame */
    /* A page the driver emptied is not an engine without sensors: it stays blank. */
    for (int i = 0; i < MAX_PLACES; ++i) ui.places[1][i] = 255;
    shot();
    for (int y = 200; y < 300; ++y) for (int x = 300; x < 980; ++x) bright += near(x, y, 0xdbe7ff);
    assert(!bright);
    /* A status message gets the bottom strip to itself, so the last place and its frame stay whole. */
    start(UI_DASH); ui.recorded = 0; ui.capabilities = 0xffffffffu; ui.link = LINK_LOST; key(UI_RIGHT); turn(-1); shot();
    assert(ui.focus == 9 && near(640, 428, 0x07090d) && orange(640, 333) && orange(640, 395) && orange(482, 364) && orange(798, 364));
    /* No engine yet: the reason, and nothing to frame. */
    ui.capabilities = 0; ui.link = LINK_SEARCHING; coolant(92); shot();
    assert(near(640, 428, 0x07090d));
    for (int y = 0; y < 410; ++y) for (int x = 0; x < 1280; x += 3) assert(!orange(x, y));
}

static void picker(void) {
    /* The list covers the right of the screen and is titled with what the place shows. */
    start(UI_PEAKS); key(UI_PUSH); keep();
    start(UI_DASH); turn(3); key(UI_PUSH); assert(ui.popup == UI_PICKER); shot();
    assert(!memcmp(kept + (30 * 1280 + 1250) * 4, at(1250, 30), 4) && !memcmp(kept + (470 * 1280 + 700) * 4, at(700, 470), 4));
    assert(orange(700, 167) && orange(700, 216) && !orange(700, 115));       /* on Intake, the third row */
    keep(); key(UI_BACK); turn(4); key(UI_PUSH); shot();
    int title = 0;
    for (int y = 8; y < 50; ++y) title += memcmp(kept + (y * 1280 + 462) * 4, at(462, y), 280 * 4) != 0;
    assert(title > 8);
    /* A click redraws two rows and the line to the knob. A new reading behind the list redraws nothing. */
    keep(); coolant(97); assert(!moved(0, 0, 0, 0));
    turn(1); assert(moved(340, 56, 1210, 276) > 500);       /* from Oil, the first row of its eight, past a heading */
    /* The next eight rows replace the list. Nothing left of the curve moves. */
    keep(); turn(6); assert(moved(340, 56, 1280, 480) > 500);
    /* Closing it shows the readings of now. */
    key(UI_BACK); keep(); ui.now = ui.held; assert(moved(160, 400, 470, 470) > 50);
    /* The dial's short list, and every row of the long one. */
    start(UI_DASH); turn(1); key(UI_PUSH); shot(); assert(orange(700, 63));
    start(UI_DASH); key(UI_PUSH);
    for (int i = 0; i < UI_PICKER_ROWS; ++i) { turn(1); shot(); }
}

int main(void) {
    assert((pixels = malloc(1280 * 480 * 4 + 64)));
    assert((kept = malloc(1280 * 480 * 4)));
    places(); picker();
    start(UI_DASH); shot();
    assert(near(182, 305, 0xf04a3a) && near(458, 305, 0x5c1a22));     /* lit and unlit dial */
    assert(near(300, 412, 0x262e4b));
    ui.now.sensors[BOOST_CENTIBAR].valid = 0; shot();
    assert(near(182, 305, 0x5c1a22));                   /* no reading, no lit dial */
    coolant(72); shot(); assert(near(250, 415, 0x2a74d8));
    coolant(101); assert(ui.popup == UI_ALERT); shot(); warning_shown();
    warning_stays_live();
    warning_fits();
    start(UI_DASH); coolant(101);
    ui_key(&ui, UI_PUSH, 0, 0); shot(); assert(near(250, 415, 0xc4281a));
    start(UI_DASH); ui.page = 1; shot(); ui.page = 2; shot();
    start(UI_PEAKS); coolant(101); ui.popup = 0; ui.acknowledged[COOLANT_C] = 1; shot();
    for (int x = 220; x < 480; ++x) assert(!near(x, 398, 0xc4281a));         /* history is never colored */
    ui.page = 2; shot();
    start(UI_PEAKS); ui_key(&ui, UI_PUSH, 0, 0); shot(); ui_key(&ui, UI_PUSH, 0, 0); shot();
    start(UI_EDITOR); shot(); ui_key(&ui, UI_PUSH, 0, 0); shot();
    ui_key(&ui, UI_PUSH, 0, 0); ui.draft.has_max = 0; ui.focus = UI_MAX_ON; shot();
    ui.popup = UI_INVALID; shot();
    start(UI_MENU); coolant(101); { char r[5][CICFW_ROW_MAX]; ui_rows(&ui, r, 5); } ui_select(&ui, 0); shot();
    /* Every sensor missing, at its extremes, in both units and in every page layout. */
    for (int mode = 0; mode < 4; ++mode) {
        start(UI_DASH);
        ui.now.unit = ui.peaks.unit = mode & 1 ? FAHRENHEIT : CELSIUS;
        for (int i = 0; i < SENSOR_COUNT; ++i) {
            int k = signals[i].decimals == 2 ? 100 : signals[i].decimals ? 10 : 1;
            ui.now.sensors[i] = (struct Reading){(mode & 2 ? signals[i].max : signals[i].min) * k, mode != 1, 0};
            ui.peaks.sensors[i] = ui.now.sensors[i];
        }
        for (ui.page = 0; ui.page < 3; ++ui.page) shot();
    }
    start(UI_DASH); ui.recorded = 0; ui.page = 2;
    for (int n = 0; n <= 32; ++n) { ui.capabilities = n == 32 ? 0xffffffffu : (1u << n) - 1; shot(); }
    /* The box stays between its neighbours, whatever the reason. */
    for (int link = LINK_OK; link <= LINK_STOPPED; ++link) for (ui.page = 0; ui.page < 3; ++ui.page) {
        ui.link = link; shot();
        assert(near(640, 428, 0x07090d) == (link != LINK_OK));
        assert(!near(478, 440, 0x07090d) && !near(802, 440, 0x07090d));
    }
    unsigned char *shown = calloc(1280 * 480, 4);
    assert(shown);
    start(UI_DASH);
    assert(update(shown) == 1280 * 480 && update(shown) == 0);
    for (ui.page = 0; ui.page < 3; ++ui.page) {
        update(shown);
        for (int i = 0; i < SENSOR_COUNT; ++i) ui.now.sensors[i].value += 3;
        assert(update(shown) < 1280 * 480 / 6);     /* every reading moved */
    }
    start(UI_PEAKS); update(shown); start(UI_EDITOR); update(shown);
    free(shown);
    unsigned char *small = malloc(800 * 480 * 4);
    assert(small);
    draw_ui(&ui, NULL, small, 800, 480);
    draw_ui(&ui, NULL, small, 0, 480);
    free(small);
    free(kept);
    free(pixels);
    puts("All screens rendered inside their buffers");
    return 0;
}
