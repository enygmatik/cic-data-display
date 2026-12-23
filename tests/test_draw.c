/* Renders every approved screen. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "draw.h"
#include "pick.h"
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
static int row_line_at(int y) { return near(140, y, 0x6877a1); }
static void pick(int choice) { assert(test_pick(&ui, choice, 0)); }
static void no_frame_above_the_hint(void) {
    for (int y = 0; y < 410; ++y) for (int x = 0; x < 1280; x += 3) assert(!orange(x, y));
}
static int colored(int left, int top, int right, int bottom, unsigned rgb) {
    int n = 0;
    for (int y = top; y < bottom; ++y) for (int x = left; x < right; ++x) n += near(x, y, rgb);
    return n;
}
static unsigned char *kept;
static int rows_changed(int left, int width, int top, int bottom) {
    int n = 0;
    for (int y = top; y < bottom; ++y) n += memcmp(kept + (y * 1280 + left) * 4, at(left, y), (size_t)width * 4) != 0;
    return n;
}
static void keep(void) { shot(); memcpy(kept, pixels, 1280 * 480 * 4); }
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

/* A reading is a group 316 wide and 76 high. x and y are its top left corner. */
static int ring(int x, int y) {
    for (int dy = -3; dy <= 3; ++dy) for (int dx = -3; dx <= 3; ++dx) if (orange(x + dx, y + dy)) return 1;
    return 0;
}
static int framed(int x, int y) { return ring(x + 158, y) && ring(x + 158, y + 76) && ring(x, y + 38) && ring(x + 316, y + 38); }
static int ink(int x, int y) { return colored(x + 4, y + 4, x + 312, y + 72, 0xdbe7ff); }
/* The value starts right beside its icon, at the same distance in every place. */
static int value_beside_icon(int x, int y) {
    return colored(x + 14, y + 4, x + 82, y + 72, 0xdbe7ff) > 100 && colored(x + 100, y + 20, x + 130, y + 60, 0xdbe7ff) > 100;
}

static void places(void) {
    start(UI_DASH); turn(4); shot();
    assert(framed(802, 137) && !framed(802, 6) && !framed(802, 267));
    keep(); turn(1); assert(moved(794, 129, 1126, 351) > 500 && framed(802, 267) && !framed(802, 137));
    turn(-4); shot(); assert(orange(320, 98) && orange(148, 240) && orange(492, 240));
    key(UI_PUSH); pick(ENGINE_RPM); ui.now.sensors[ENGINE_RPM].value = 4000; shot();
    assert(near(265, 138, 0xf04a3a) && near(375, 138, 0x5c1a22));
    ui.now.sensors[ENGINE_RPM].value = 9000; shot(); assert(near(458, 305, 0xf04a3a));
    key(UI_PUSH); pick(BOOST_CENTIBAR); ui.now.sensors[BOOST_CENTIBAR].value = -50; shot(); assert(near(182, 305, 0x5c1a22));
    ui.now.sensors[BOOST_CENTIBAR].valid = ui.now.sensors[RAIL_BAR].valid = 0; keep();
    key(UI_PUSH); pick(RAIL_BAR); shot();
    assert(rows_changed(262, 116, 235, 300) > 8);
    /* Seven places on the first page, each with its value beside its icon. */
    static const int engine[][2] = {{162, 6}, {162, 398}, {802, 6}, {802, 137}, {802, 267}, {802, 398}};
    start(UI_DASH); shot();
    for (int i = 0; i < 6; ++i) {
        assert(ink(engine[i][0], engine[i][1]) > 300 && value_beside_icon(engine[i][0], engine[i][1]));
    }
    /* Six on the others, in two columns above the hint. */
    start(UI_DASH); key(UI_RIGHT); shot();
    assert(row_line_at(139) && row_line_at(277) && row_line_at(416) && !row_line_at(120) && !row_line_at(160));
    for (int i = 0; i < 6; ++i) {
        int x = i % 2 ? 802 : 162, y = 31 + i / 2 * 139;
        assert(ink(x, y) > 300 && value_beside_icon(x, y));
        assert(framed(x, y) == !i);
    }
    assert(!colored(160, 420, 1280, 480, 0xdbe7ff));     /* nothing beside the hint */
    keep(); key(UI_PUSH); pick(UI_EMPTY); assert(moved(154, 23, 486, 115) > 500);
    assert(!ink(162, 31) && framed(162, 31));
    /* Session peaks leaves the emptied place out: five readings, the last alone in its row. */
    key(UI_BACK); ui_select(&ui, 1); key(UI_RIGHT); shot();
    assert(row_line_at(160) && row_line_at(320) && !row_line_at(139));
    assert(ink(162, 42) && ink(802, 42) && ink(162, 202) && ink(802, 202) && ink(482, 362) && !colored(166, 366, 470, 434, 0xdbe7ff));
    no_frame_above_the_hint();
    key(UI_LEFT); shot();       /* seven on the first page, the dial's sensor among them */
    assert(ink(162, 22) && ink(802, 22) && ink(162, 262) && ink(802, 262) && ink(482, 382) && !near(182, 305, 0xf04a3a));
    key(UI_RIGHT);
    ui_arrange(&ui, "\n-,-,-,-,-,-\n");
    shot();
    assert(!colored(160, 0, 1120, 480, 0xdbe7ff));
    /* The status box and the hint stay clear of every place, and the last place keeps its whole frame. */
    start(UI_DASH); ui.recorded = 0; ui.capabilities = 0xffffffffu; ui.link = LINK_LOST; key(UI_RIGHT); turn(-1); shot();
    assert(ui.focus == 5 && near(640, 428, 0x07090d) && framed(802, 309));
    /* An engine that lacks a sensor leaves a faint box, without an icon. Before it is known, the icons stay. */
    ui.capabilities = ~(1u << 19); shot(); assert(!ink(162, 170) && ink(802, 170) && near(320, 170, 0x4a5563));
    ui.capabilities = 0; ui.link = LINK_SEARCHING; coolant(92); shot();
    assert(near(640, 428, 0x07090d) && framed(802, 309));
    for (int i = 0; i < 6; ++i) assert(ink(i % 2 ? 802 : 162, 31 + i / 2 * 139) > 300);
}

static void picker(void) {
    start(UI_PEAKS); key(UI_PUSH); keep();
    start(UI_DASH); turn(3); key(UI_PUSH); assert(ui.popup == UI_PICKER); shot();
    assert(!memcmp(kept + (30 * 1280 + 1250) * 4, at(1250, 30), 4) && !memcmp(kept + (470 * 1280 + 700) * 4, at(700, 470), 4));
    assert(orange(700, 167) && orange(700, 216) && !orange(700, 115));
    keep(); key(UI_BACK); turn(4); key(UI_PUSH); shot();
    assert(rows_changed(462, 280, 8, 50) > 8);
    keep(); coolant(97); assert(!moved(0, 0, 0, 0));
    turn(1); assert(moved(340, 56, 1210, 276) > 500);
    keep(); turn(6); assert(moved(340, 56, 1280, 480) > 500);
    key(UI_BACK); keep(); ui.now = ui.held; assert(moved(160, 396, 480, 476) > 50);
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
    /* The color fills the whole group, icon included, and nothing around it. */
    assert(near(166, 402, 0xc4281a) && near(474, 470, 0xc4281a) && !near(156, 436, 0xc4281a) && !near(484, 436, 0xc4281a) && !near(320, 394, 0xc4281a));
    assert(colored(176, 402, 244, 470, 0xffffff) > 100 && !colored(176, 402, 244, 470, 0xdfe9ff));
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
        /* The widest readings stay inside their group, in any place. */
        memset(ui.limits, 0, sizeof ui.limits);
        for (int i = 0; i < SENSOR_COUNT; ++i) {
            char text[64];
            snprintf(text, sizeof text, "\n%s\n", signals[i].name);
            ui_arrange(&ui, text);
            ui.page = 1; shot();
            assert(mode == 1 || ink(162, 31) > 300);
            assert(!colored(480, 31, 640, 107, 0xdbe7ff));
        }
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
