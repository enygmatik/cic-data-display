#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "drawing/draw.h"
#include "values.h"

static struct Ui ui;
static unsigned char *pixels, *twin;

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
    /* What draw_inputs clears, no screen reads. */
    struct Ui shown;
    draw_inputs(&ui, &shown);
    draw_ui(&shown, "21:23", twin, 1280, 480);
    assert(!memcmp(twin, pixels, 1280 * 480 * 4));
}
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
/* A warning no longer opens over Dashboards, which is a BMW list now. */
static void warn(int v) {
    coolant(v);
    ui.popup = UI_ALERT;
    ui.alert_sensor = COOLANT_C;
}
static void start(int screen) {
    struct DashboardFrame f;
    memset(&ui, 0, sizeof ui);
    memset(&f, 0, sizeof f);
    test_frame(&f);
    ui_identify(&ui, "DDE / D73N57B0 N57", 0x03ffffffu);
    ui_select(&ui, 0);
    ui_sample(&ui, &f);
    ui.limits[COOLANT_C] = (struct Limit){80, 100, 1, 1, 1};
    ui.peaks.sensors[EXHAUST_C].value = 612;
    if (screen == UI_DASH) return;
    ui_home(&ui);
    if (screen == UI_MENU) return;
    ui_select(&ui, screen == UI_PEAKS ? 1 : 2);
    if (screen == UI_PEAKS) return;
    char rows[SENSOR_COUNT + 1][ROW_MAX];
    ui_rows(&ui, rows, SENSOR_COUNT + 1);
    ui_select(&ui, 2);      /* Boost, Exhaust, Coolant */
    assert(ui.sensor == COOLANT_C);
}

static int redraws(void) {
    static struct Ui before;
    struct Ui after;
    draw_inputs(&ui, &after);
    int changed = memcmp(&before, &after, sizeof after) != 0;
    before = after;
    return changed;
}
static void feed(int sensor, int value) {
    struct DashboardFrame f = ui.now;
    f.sensors[sensor] = (struct Reading){value, 1, f.sensors[sensor].stamp + 1};
    ui_sample(&ui, &f);
}
static void only_a_shown_reading_redraws(void) {
    start(UI_DASH); redraws(); feed(OIL_C, 91); assert(redraws());
    feed(OIL_C, 91); assert(!redraws());
    start(UI_PEAKS); redraws(); feed(OIL_C, ui.peaks.sensors[OIL_C].value - 5); assert(!redraws());
    feed(OIL_C, ui.peaks.sensors[OIL_C].value + 5); assert(redraws());
    start(UI_EDITOR); redraws(); feed(OIL_C, 60); feed(COOLANT_C, 85); assert(!redraws());
    ui_key(&ui, UI_TURN, 1, 0); assert(redraws());
    start(UI_DASH); warn(101); redraws();
    feed(OIL_C, 70); assert(!redraws()); coolant(103); assert(redraws());
}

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
static void warning_fits(void) {
    for (int unit = 0; unit < 2; ++unit) for (int i = 0; i < SENSOR_COUNT; ++i) {
        int most = signals[i].max * sensor_scale(i);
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

static int ink(int x, int y) { return colored(x + 4, y + 4, x + 312, y + 72, 0xdbe7ff); }
static void ends(int x, int y, int *first, int *last) {
    *first = *last = -1;
    for (int i = x; i < x + 316; ++i) {
        if (!colored(i, y + 4, i + 1, y + 72, 0xdbe7ff)) continue;
        if (*first < 0) *first = i;
        *last = i;
    }
}
/* The readings of a column start on one line, and the widest of them is centered. */
static int column_aligned(int x, const int *tops, int n) {
    int widest = 0, start = 0, first, last;
    for (int i = 0; i < n; ++i) {
        ends(x, tops[i], &first, &last);
        if (first <= x || abs(first - x - (start ? start : first - x)) > 12) return 0;
        if (!start) start = first - x;
        if (last - first > widest) widest = last - first;
    }
    return widest > 100 && abs(2 * start + widest - 315) <= 24;
}

static int line_right_at(int y) { return near(780, y, 0x6877a1); }
static void engine(const char *identity, unsigned capabilities) {
    start(UI_DASH);
    ui_identify(&ui, identity, capabilities);
    ui_sample(&ui, &ui.now);
}
static void advance(int tenths) { ui.now.sensors[ADVANCE].value = tenths; shot(); }
static void boost(int centibar) { ui.now.sensors[BOOST_CENTIBAR].value = centibar; shot(); }
#define LIT 0xf04a3a
#define UNLIT 0x5c1a22
/* The dial runs from 182,305 over the top to 458,305. 265,138 is just before its middle, 375,138 just after. */
static void dials(void) {
    engine("DME / MSV70 N52", ~0u);
    advance(-200); assert(near(182, 305, UNLIT) && near(458, 305, UNLIT));
    advance(200); assert(near(182, 305, LIT) && near(265, 138, LIT) && near(375, 138, UNLIT));
    advance(600); assert(near(375, 138, LIT) && near(458, 305, LIT));
    advance(-350); assert(near(182, 305, UNLIT) && near(196, 342, 0xff6a55));
    advance(690); assert(near(458, 305, LIT) && near(444, 342, 0xff6a55));
    ui.now.sensors[ADVANCE].valid = 0; shot(); assert(near(182, 305, UNLIT));
    /* Boost runs from 0 to 3.5 bar. 214,175 is three tenths along the arc. */
    engine("DDE", ~0u);
    boost(84); assert(near(182, 305, LIT) && near(214, 175, UNLIT) && near(458, 305, UNLIT));
    boost(175); assert(near(265, 138, LIT) && near(375, 138, UNLIT));
    boost(390); assert(near(375, 138, LIT) && near(458, 305, LIT) && near(444, 342, 0xff6a55));
    engine("DDE", ~0u); ui.limits[BOOST_CENTIBAR] = (struct Limit){0, 50, 0, 1, 0};
    ui_sample(&ui, &ui.now); shot(); assert(near(270, 330, 0xc4281a) && near(370, 370, 0xc4281a));
}

static void places(void) {
    static const int seven[][2] = {{162, 6}, {162, 398}, {802, 6}, {802, 137}, {802, 267}, {802, 398}};
    start(UI_DASH); shot();
    for (int i = 0; i < 6; ++i) assert(ink(seven[i][0], seven[i][1]) > 300);
    assert(column_aligned(162, (const int[]){6, 398}, 2) && column_aligned(802, (const int[]){6, 137, 267, 398}, 4));
    assert(line_right_at(109) && line_right_at(240) && line_right_at(371) && !line_right_at(142));
    assert(!colored(1120, 0, 1280, 480, 0xdbe7ff));
    no_frame_above_the_hint();
    keep(); turn(3); assert(!moved(0, 0, 0, 0)); key(UI_PUSH); assert(!moved(0, 0, 0, 0));
    static const char *const each[] = {"DME / MSD80 N54", "DME / MSV70 N52"};
    for (int e = 0; e < 4; ++e) {
        engine(each[e % 2], e < 2 ? ~0u : 1u); shot();
        for (int i = 0; i < 6; ++i) assert(ink(seven[i][0], seven[i][1]) > 300);
        assert(line_right_at(109) && line_right_at(240) && line_right_at(371) && (near(182, 305, UNLIT) || near(182, 305, LIT)));
        no_frame_above_the_hint();
    }
    start(UI_DASH); ui.page = 2; shot();
    assert(row_line_at(139) && row_line_at(277) && row_line_at(416) && !row_line_at(120) && !row_line_at(160));
    for (int i = 0; i < 6; ++i) {
        int x = i % 2 ? 802 : 162, y = 31 + i / 2 * 139;
        assert(ink(x, y) > 300);
    }
    assert(column_aligned(162, (const int[]){31, 170, 309}, 3) && column_aligned(802, (const int[]){31, 170, 309}, 3));
    assert(!colored(160, 420, 1280, 480, 0xdbe7ff));
    assert(!colored(480, 0, 800, 416, 0xdbe7ff));
    no_frame_above_the_hint();
    ui.page = 1; shot();
    assert(ink(162, 31) && ink(802, 31) && ink(162, 170) && ink(802, 170) && ink(482, 309) && !colored(166, 313, 470, 381, 0xdbe7ff));
    ui_home(&ui); ui_select(&ui, 1); shot();
    assert(row_line_at(120) && row_line_at(240) && row_line_at(360) && !row_line_at(160));
    for (int i = 0; i < 6; ++i) assert(ink(i % 2 ? 802 : 162, 22 + i / 2 * 120) > 300);
    assert(ink(482, 382) > 300);
    assert(!near(182, 305, LIT) && !near(182, 305, UNLIT));
    no_frame_above_the_hint();
    start(UI_DASH); keep();
    engine("DME / MEVD172 N55", 0x0c00063fu); shot();
    assert(near(74, 443, 0xff7a2f) && near(140, 443, 0xff7a2f) && rows_changed(110, 24, 425, 460) > 8);
    engine("DME / ME9N62 N62", 0x603u); shot();
    assert(!near(74, 443, 0xff7a2f) && !near(140, 443, 0xff7a2f));
    static const char *const engines[] = {"DDE", "DME / MSD80 N54", "DME / MSV70 N52"};
    for (int e = 0; e < 3; ++e) for (int link = LINK_OK; link <= LINK_STOPPED; ++link) {
        engine(engines[e], ~0u); ui.link = link;
        for (ui.page = 0; ui.page < ui_pages(&ui); ++ui.page) {
            shot();
            assert(near(640, 428, 0x07090d) == (link != LINK_OK));
            assert(!near(478, 440, 0x07090d) && !near(802, 440, 0x07090d));
        }
    }
}

int main(void) {
    assert((pixels = malloc(1280 * 480 * 4 + 64)));
    assert((kept = malloc(1280 * 480 * 4)));
    assert((twin = malloc(1280 * 480 * 4)));
    only_a_shown_reading_redraws();
    places(); dials();
    start(UI_DASH); shot();
    assert(near(182, 305, 0xf04a3a) && near(458, 305, 0x5c1a22));
    assert(near(300, 412, 0x262e4b));
    ui.now.sensors[BOOST_CENTIBAR].valid = 0; shot();
    assert(near(182, 305, 0x5c1a22));
    coolant(72); shot(); assert(near(250, 415, 0x2a74d8));
    warn(101); shot(); warning_shown();
    warning_stays_live();
    warning_fits();
    start(UI_DASH); warn(101);
    ui_key(&ui, UI_PUSH, 0, 0); shot(); assert(near(250, 415, 0xc4281a));
    assert(near(166, 402, 0xc4281a) && near(474, 470, 0xc4281a) && !near(156, 436, 0xc4281a) && !near(484, 436, 0xc4281a) && !near(320, 394, 0xc4281a));
    assert(colored(166, 402, 474, 470, 0xffffff) > 100 && !colored(166, 402, 474, 470, 0xdfe9ff));
    start(UI_DASH); ui.page = 1; shot(); ui.page = 2; shot();
    start(UI_PEAKS); coolant(101); ui.popup = 0; ui.acknowledged[COOLANT_C] = 1; shot();
    for (int x = 220; x < 480; ++x) assert(!near(x, 398, 0xc4281a));
    ui.page = 2; shot();
    start(UI_PEAKS); ui_key(&ui, UI_PUSH, 0, 0); shot(); ui_key(&ui, UI_PUSH, 0, 0); shot();
    start(UI_EDITOR); shot(); ui_key(&ui, UI_PUSH, 0, 0); shot();
    ui_key(&ui, UI_PUSH, 0, 0); ui.draft.has_max = 0; ui.focus = UI_MAX_ON; shot();
    ui.popup = UI_INVALID; shot();
    start(UI_MENU); coolant(101); { char r[5][ROW_MAX]; ui_rows(&ui, r, 5); } ui_select(&ui, 0); shot();
    for (int mode = 0; mode < 4; ++mode) {
        start(UI_DASH);
        ui.now.unit = ui.peaks.unit = mode & 1 ? FAHRENHEIT : CELSIUS;
        for (int i = 0; i < SENSOR_COUNT; ++i) {
            int k = sensor_scale(i);
            ui.now.sensors[i] = (struct Reading){(mode & 2 ? signals[i].max : signals[i].min) * k, mode != 1, 0};
            ui.peaks.sensors[i] = ui.now.sensors[i];
        }
        for (ui.page = 0; ui.page < 3; ++ui.page) shot();
    }
    static const char *const engines[] = {"DDE", "DME / MSD80 N54", "DME / MSV70 N52", "ECU / custom"};
    for (int e = 0; e < 4; ++e) for (int n = 0; n <= 33; ++n) {
        engine(engines[e], n == 33 ? ~0u : n == 32 ? 0xfffffffeu : (1u << n) - 1);
        for (int i = 0; i < SENSOR_COUNT; ++i) {
            int k = sensor_scale(i);
            ui.now.sensors[i].value = (n % 2 ? signals[i].max : signals[i].min) * k;
        }
        ui.now.unit = n % 3 ? CELSIUS : FAHRENHEIT;
        for (ui.page = 0; ui.page < ui_pages(&ui); ++ui.page) {
            shot();
            assert(!colored(1120, 0, 1280, 480, 0xdbe7ff));
            int list[MAX_PLACES];
            if (ui_places(&ui, ui.page, list) && ui.page)
                assert(!colored(480, 0, 482, 480, 0xdbe7ff) && !colored(798, 0, 802, 416, 0xdbe7ff));
        }
    }
    unsigned char *shown = calloc(1280 * 480, 4);
    assert(shown);
    start(UI_DASH);
    assert(update(shown) == 1280 * 480 && update(shown) == 0);
    for (ui.page = 0; ui.page < 3; ++ui.page) {
        update(shown);
        for (int i = 0; i < SENSOR_COUNT; ++i) ui.now.sensors[i].value += 3;
        assert(update(shown) < 1280 * 480 / 6);
    }
    start(UI_PEAKS); update(shown); start(UI_EDITOR); update(shown);
    free(shown);
    unsigned char *small = malloc(800 * 480 * 4);
    assert(small);
    draw_ui(&ui, NULL, small, 800, 480);
    draw_ui(&ui, NULL, small, 0, 480);
    free(small);
    free(kept);
    free(twin);
    free(pixels);
    puts("All screens rendered inside their buffers");
    return 0;
}
