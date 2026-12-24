/* Approved screens from docs/ui/ui-demo.html, in a 1280 x 480 space. */
#include "draw.h"
#include "canvas.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void divider(float x, float y) {
    struct Paint p = {x, 0, 624, 0, 0, 1, 3, {{0, 0x5d6c98}, {.5f, 0x93a4d0}, {1, 0x5d6c98}}, 1};
    rect(x, y, 624, 2, p);
}

/* A reading as the driver sees it: regeneration is on or off, not a number. */
static int shown(char *row, int pos, int i, struct Reading r, enum TemperatureUnit unit) {
    if (i == REGEN && r.valid) return append_text(row, pos, r.value ? "ON" : "OFF");
    return append_reading(row, pos, i, r, unit);
}

/* Splits "101 °C" into number and unit. */
static const char *reading(char *row, int i, struct Reading r, enum TemperatureUnit unit) {
    shown(row, 0, i, r, unit);
    char *space = strchr(row, ' ');
    if (!space) return "";
    *space = 0;
    return space + 1;
}

enum { GROUP = 316, GROUP_HALF = 38 };

/* An open panel is opaque from the end of the dimmed part to the right edge. */
static int under_panel(const struct Ui *ui, float left) { return ui->popup && left >= 450; }

static void cell(const struct Ui *ui, int i, float left, float middle, int peak) {
    char row[CICFW_ROW_MAX];
    const struct DashboardFrame *f = peak ? &ui->peaks : &ui->now;
    if (under_panel(ui, left)) return;
    int level = peak ? 0 : ui_level(ui, i);
    const char *unit = reading(row, i, f->sensors[i], f->unit);
    unsigned ink = level ? WHITE : TEXT;
    if (level) rect(left, middle - GROUP_HALF, GROUP, 2 * GROUP_HALF, solid(level > 0 ? RED : BLUE, 1));
    icon(i, left + 14, middle - 30, 1.25f, level ? WHITE : 0xdfe9ff);
    text(DASH_FONT, left + 94, middle + 15, row, 42, 0, ink);
    text(DASH_FONT, left + 104 + text_width(DASH_FONT, row, 42), middle + 15, unit, 24, 0, ink);
}

static void helper(const struct Ui *ui, int peak) {
    char page[4] = {(char)('1' + ui->page), '/', (char)('0' + ui_pages(ui)), 0};
    struct Paint rim = {0, 414, 0, 58, 0, 1, 3, {{0, 0xffffff}, {.45f, 0x7d8894}, {1, 0xd4dde6}}, 0};
    struct Paint knob = {38, 431, 0, 0, 24, 1, 3, {{0, 0x5d6570}, {.5f, 0x1b1f26}, {1, 0x050608}}, 0};
    rect(38, 418, 112, 50, solid(0x07090d, 1));
    frame(38, 418, 112, 50, 1.5f, 0x4a5563);
    circle(38, 443, 31, solid(0x07090d, 1));
    circle(38, 443, 29, rim);
    circle(38, 443, 24, knob);
    if (peak) {
        const float bar[2][2] = {{25, 429}, {51, 429}}, stem[2][2] = {{38, 460}, {38, 437}};
        const float head[3][2] = {{28, 446}, {38, 436}, {48, 446}};
        stroke(bar, 2, 3.5f, 0);
        stroke(stem, 2, 3.5f, 0);
        stroke(head, 3, 3.5f, 0);
        fill(solid(0xf3f7fb, 1));
    }
    if (ui_pages(ui) > 1) {
        const float left[3][2] = {{70, 443}, {80, 435}, {80, 451}}, right[3][2] = {{144, 443}, {134, 451}, {134, 435}};
        polygon(left, 3, 0);
        polygon(right, 3, 0);
        fill(solid(ORANGE, 1));
    }
    text(DASH_FONT, 107, 454, page, 31, 1, ORANGE);
}

/* Why the readings are empty. */
static const char *link_text(const struct Ui *ui) {
    static const char *const texts[] = {"", "Finding the engine...", "Diagnosis not available", "No answer. Ignition on?",
                                        "Lost. Reconnecting...", "Engine not supported", "Stopped. Reopen app"};
    return ui->recorded ? "" : texts[ui->link];
}

static void link_box(const struct Ui *ui) {
    const char *message = link_text(ui);
    if (!*message) return;
    float w = text_width(DASH_FONT, message, 25) + 36;
    if (under_panel(ui, 640 - w / 2)) return;
    rect(640 - w / 2, 424, w, 42, solid(0x07090d, 1));
    frame(640 - w / 2, 424, w, 42, 1.5f, 0x4a5563);
    text(DASH_FONT, 640, 454, message, 25, 1, ORANGE);
}

enum { LEFT_COLUMN = 162, RIGHT_COLUMN = 802, ABOVE_HINT = 416 };

static void grid(const struct Ui *ui, int peak) {
    int list[MAX_PLACES], n = ui_places(ui, ui->page, list);
    int rows = (n + 1) / 2;
    float h = (float)(peak ? HEIGHT : ABOVE_HINT) / (float)rows;
    for (int i = 1; i < rows + !peak; ++i) {
        divider(8, (float)(int)((float)i * h + .5f));
        divider(648, (float)(int)((float)i * h + .5f));
    }
    for (int i = 0; i < n; ++i) {
        float x = i == n - 1 && !(i % 2) ? (WIDTH - GROUP) / 2 : i % 2 ? RIGHT_COLUMN : LEFT_COLUMN;
        cell(ui, list[i], x, ((float)(i / 2) + .5f) * h, peak);
    }
}

static void sector(float from, float to) {
    float p[8][2];
    for (int i = 0; i < 4; ++i) {
        float a = (150 + 240 * (from + (to - from) * (float)i / 3)) * PI / 180;
        p[i][0] = 91 * cosf(a); p[i][1] = 91 * sinf(a);
        p[7 - i][0] = 79 * cosf(a); p[7 - i][1] = 79 * sinf(a);
    }
    polygon((const float (*)[2])p, 8, 0);
}

static void spoke(float at, float inner, float outer, float width, unsigned rgb) {
    float a = (150 + 240 * at) * PI / 180, c = cosf(a), s = sinf(a);
    segment(inner * c, inner * s, outer * c, outer * s, width);
    fill(solid(rgb, 1));
}

static void dial(const struct Ui *ui, int sensor) {
    const struct Dial *scale = ui_dial(sensor);
    struct Reading r = ui->now.sensors[sensor];
    char row[CICFW_ROW_MAX];
    int level = ui_level(ui, sensor);
    const float cx = 320, cy = 57 + 127 * 1.68f, zoom = 1.68f, rim = 91 * zoom;
    struct Paint off = {cx, cy, 0, 0, rim, 1, 3, {{.86f, 0x2a0d16}, {.95f, 0x5c1a22}, {1, 0x47141c}}, 0};
    struct Paint lit = {cx, cy, 0, 0, rim, 1, 3, {{.86f, 0xc92a1f}, {.93f, 0xf04a3a}, {1, 0xff7566}}, 0};
    float at = r.valid ? (float)(r.value - scale->from) / (float)(scale->full - scale->from) : 0, line[41][2], size = 22;
    if (at < 0) at = 0;
    if (at > 1) at = 1;
    place(cx, cy, zoom);
    for (int i = 0; i <= 40; ++i) {
        float a = (150 + 6 * (float)i) * PI / 180;
        line[i][0] = 77 * cosf(a);
        line[i][1] = 77 * sinf(a);
    }
    stroke((const float (*)[2])line, 41, 1, 0);
    fill(solid(0x8291b8, .55f));
    for (int i = 0; i < 48; ++i) sector(((float)i + .08f) / 48, ((float)i + .92f) / 48);
    fill(off);
    for (int i = 0; i < 48; ++i) {
        float from = ((float)i + .08f) / 48, to = ((float)i + .92f) / 48;
        if (at > from) sector(from, to < at ? to : at);
    }
    fill(lit);
    for (int i = 0; i < 9; ++i) {
        spoke((float)i / 8, 78, 93, 3.4f, 0xf4f7ff);
        if (i % 2) continue;
        float a = (150 + 30 * (float)i) * PI / 180;
        text(DASH_FONT, 60 * cosf(a), 60 * sinf(a) + 6.7f, scale->numbers[i / 2], 20, 1, TEXT);
    }
    if (r.valid) {
        spoke(at, 74, 97, 7, 0x7a130c);
        spoke(at, 74, 97, 4, 0xff6a55);
    }
    while (text_width(DASH_FONT, scale->unit, size) > 72) --size;
    text(DASH_FONT, 0, -5, signals[sensor].name, 17, 1, 0x9fb0d0);
    text(DASH_FONT, 0, 17, scale->unit, size, 1, TEXT);
    place(0, 0, 1);
    reading(row, sensor, r, ui->now.unit);
    if (level) rect(264, 322, 112, 54, solid(level > 0 ? RED : BLUE, 1));
    text(DASH_FONT, 320, 364, row, 44, 1, level ? WHITE : TEXT);
}

static void dashboard(const struct Ui *ui, int peak) {
    struct Paint navy = {0, 0, WIDTH, 144 * .375f, 0, 1, 3, {{0, 0x2b3454}, {.57f, 0x1e2540}, {1, 0x151a2f}}, 0};
    static unsigned char *cache;
    static int cached_width, cached_height;
    int width, height;
    unsigned char *bgra = canvas_pixels(&width, &height);
    size_t size = (size_t)width * (size_t)height * 4;
    if (cache && cached_width == width && cached_height == height) memcpy(bgra, cache, size);
    else {
        rect(0, 0, WIDTH, HEIGHT, navy);
        free(cache);
        if ((cache = malloc(size))) memcpy(cache, bgra, size);
        cached_width = width;
        cached_height = height;
    }
    if (ui->page || peak) grid(ui, peak);
    else {
        int shows[MAX_PLACES];
        const float step = 392.f / 3;
        ui_places(ui, 0, shows);
        divider(8, 86);
        divider(8, 392);
        dial(ui, shows[0]);
        cell(ui, shows[1], LEFT_COLUMN, 44, 0);
        cell(ui, shows[2], LEFT_COLUMN, 436, 0);
        for (int i = 0; i < 4; ++i) {
            if (i) divider(648, (float)(int)(44.5f + ((float)i - .5f) * step));
            cell(ui, shows[3 + i], RIGHT_COLUMN, (float)(int)(44.5f + (float)i * step), 0);
        }
    }
    helper(ui, peak);
    if (!peak) link_box(ui);
}

/* One panel row. Rows with info set cannot be selected. */
struct Row {
    const char *label;
    char value[CICFW_ROW_MAX];
    int boxed, check, off, info;    /* check: 0 none, 1 clear, 2 set */
};

static void arc_line(float from, float mid, float to, float width, struct Paint paint) {
    float p[25][2];
    for (int i = 0; i < 25; ++i) {
        float t = (float)i / 24, u = 1 - t;
        p[i][0] = u * u * from + 2 * u * t * mid + t * t * to;
        p[i][1] = 488 * t - 4;
    }
    stroke((const float (*)[2])p, 25, width, 0);
    fill(paint);
}

static void tick(float x, float y, unsigned rgb, float width) {
    const float p[3][2] = {{x, y}, {x + 8, y + 10}, {x + 24, y - 14}};
    stroke(p, 3, width, 0);
    fill(solid(rgb, 1));
}

static void connector(float y, float x) {
    float angle = atan2f(y - 268, x - 460), px = 400 + 56 * cosf(angle), py = 268 + 56 * sinf(angle);
    float p[11][2] = {{px, py}}, ax = x - 34, ay = y + (py - y) * .12f;
    for (int i = 0; i < 9; ++i) {
        float t = (float)i / 8, u = 1 - t;
        p[i + 1][0] = u * u * ax + 2 * u * t * (x - 26) + t * t * (x - 14);
        p[i + 1][1] = u * u * ay + 2 * u * t * y + t * t * y;
    }
    p[10][0] = x;
    p[10][1] = y;
    stroke((const float (*)[2])p, 11, 3, 0);
    fill(solid(ORANGE, 1));
    circle(px, py, 6, solid(ORANGE, 1));
}

enum { SHOWN = 8, ROW = 52, FIRST = 62, LEFT = 482, RIGHT = 1196 };

static void panel_row(const struct Row *r, int slot, int focused, int editing) {
    float y = (float)(FIRST + slot * ROW), x = LEFT + 22;
    unsigned ink = r->off ? 0x7d8896 : WHITE;
    if (focused) rect(425, y, RIGHT - 425, ROW - 2, fade(y, y + ROW - 2, 0x4b5768, 0x222935));
    if (r->check) {
        rect(x, y + 14, 26, 26, solid(0x10151c, 1));
        frame(x, y + 14, 26, 26, 3, ink);
        if (r->check == 2) tick(x + 5, y + 25, ink, 5);
        x += 44;
    }
    text(PANEL_FONT, x, y + 38, r->label, 35, 0, ink);
    if (r->boxed) {
        rect(800, y + 5, 380, ROW - 11, solid(0x0d1219, 1));
        frame(800, y + 5, 380, ROW - 11, focused && editing ? 4 : 2, focused && editing ? ORANGE : 0x5c6c7e);
        text(PANEL_FONT, 990, y + 38, r->value, 33, 1, ink);
        if (focused && editing) {
            const float a[3][2] = {{836, y + 25}, {848, y + 16}, {848, y + 34}};
            const float b[3][2] = {{1144, y + 25}, {1132, y + 34}, {1132, y + 16}};
            polygon(a, 3, 0);
            polygon(b, 3, 0);
            fill(solid(ORANGE, 1));
        }
    } else if (r->value[0])
        text(PANEL_FONT, RIGHT - 24, y + 38, r->value, 32, 2, strcmp(r->value, "Off") ? WHITE : 0x94a1b0);
    if (!focused) return;
    frame(LEFT, y + 1, editing ? 306 : RIGHT - LEFT, ROW - 3, editing ? 2 : 4, editing ? 0x9a5631 : ORANGE);
    connector(y + ROW / 2, LEFT);
}

static void knob(void) {
    struct Paint rim = {0, 208, 0, 120, 0, 1, 3, {{0, 0xffffff}, {.45f, 0x7d8894}, {1, 0xd4dde6}}, 0};
    struct Paint face = {400, 243, 0, 0, 50, 1, 3, {{0, 0x5d6570}, {.5f, 0x1b1f26}, {1, 0x050608}}, 0};
    struct Paint glow = {0, 202, 0, 132, 0, .7f, 4, {{0, 0x4f7396}, {.45f, 0xeaf7ff}, {.62f, 0xb9dcf3}, {1, 0x4f7396}}, 0};
    const float a[3][2] = {{359, 268}, {371, 262}, {371, 274}}, b[3][2] = {{441, 268}, {429, 274}, {429, 262}};
    circle(405, 268, 70, solid(0x10151c, 1));
    ring(405, 268, 66, 5, glow);
    circle(400, 268, 60, rim);
    circle(400, 268, 50, face);
    polygon(a, 3, 0);
    polygon(b, 3, 0);
    fill(solid(0xcdd6df, 1));
}

static void panel(const char *title, const char *clock, const struct Row *rows, int shown, int focus, int editing) {
    struct Paint arc = {0, -4, 0, 488, 0, 1, 4, {{0, 0x4f7396}, {.45f, 0xeaf7ff}, {.62f, 0xb9dcf3}, {1, 0x4f7396}}, 0};
    canvas_side(1);
    rect(340, 0, WIDTH - 340, HEIGHT, fade(0, HEIGHT, 0x191e27, 0x465162));
    rect(340, 0, WIDTH - 340, 56, fade(0, 56, 0x35465c, 0x151c27));
    rect(340, 56, WIDTH - 340, 2, solid(0x62748a, 1));
    canvas_side(0);
    text(PANEL_FONT, 462, 39, title, 33, 0, 0xe6f0fa);
    rect(753, 9, 450, 38, solid(0x0d1219, 1));
    frame(753, 9, 450, 38, 2, 0x5c6c7e);
    text(PANEL_FONT, 795, 39, clock ? clock : "--:--", 31, 0, 0xe6f0fa);
    arc_line(362, 440, 378, 9, arc);
    for (int i = 1; i < SHOWN; ++i)
        rect(425, (float)(FIRST + i * ROW - 1), RIGHT - 425, 2, solid(0x8b99aa, .3f));
    for (int i = 0; i < shown; ++i) panel_row(&rows[i], i, i == focus && !rows[i].info, editing);
    knob();
}

/* The list a panel was opened from, left of the curve. */
static void parent(const char *title, const char *const *names, int count, int current) {
    struct Paint arc = {0, -4, 0, 488, 0, 1, 3, {{0, 0x26313d}, {.5f, 0x64798c}, {1, 0x26313d}}, 0};
    int start = current - 3 > count - 7 ? count - 7 : current - 3;
    if (start < 0) start = 0;
    canvas_side(-1);
    rect(0, 0, 450, HEIGHT, solid(0x0d1016, 1));
    rect(60, 55, 330, 2, solid(0x38424e, 1));
    text(PANEL_FONT, 120, 39, title, 32, 0, 0x93a0ae);
    for (int i = 0; i < 7 && start + i < count; ++i) {
        text(PANEL_FONT, 196, (float)(107 + i * 58), names[start + i], 32, 0, 0x8995a3);
        if (start + i == current) tick(158, (float)(97 + i * 58), 0xb9c6d3, 4);
    }
    arc_line(30, 105, 50, 7, arc);
    circle(66, 268, 41, solid(0x5a6d80, 1));
    circle(66, 268, 35, solid(0x141a22, 1));
    float p[13][2];
    for (int i = 0; i < 13; ++i) {
        float a = PI + PI * (float)i / 12;
        p[i][0] = 67 + 17 * cosf(a);
        p[i][1] = 275 + 17 * sinf(a);
    }
    stroke((const float (*)[2])p, 13, 4, 0);
    segment(67, 275, 76, 262, 4);
    fill(solid(0xa9bccd, 1));
    canvas_side(0);
}

static void value(struct Row *r, int sensor, int number, int valid, enum TemperatureUnit unit) {
    append_reading(r->value, 0, sensor, (struct Reading){number, valid, 0}, unit);
}

static void editor(const struct Ui *ui, const char *clock) {
    static const char *const labels[UI_FIELDS] = {
        "Maximum at:", "Maximum", "Minimum at:", "Minimum", "Alert above maximum", "Save", "Cancel"};
    const char *names[SENSOR_COUNT];
    const struct Limit *d = &ui->draft;
    struct Row rows[UI_FIELDS];
    int list[SENSOR_COUNT], n = ui_visible(ui, list), current = 0;
    for (int i = 0; i < n; ++i) {
        names[i] = signals[list[i]].name;
        if (list[i] == ui->sensor) current = i;
    }
    memset(rows, 0, sizeof rows);
    for (int i = 0; i < UI_FIELDS; ++i) {
        rows[i].label = labels[i];
        rows[i].off = !ui_enabled(ui, i);
    }
    rows[UI_MAX_AT].boxed = rows[UI_MIN_AT].boxed = 1;
    value(&rows[UI_MAX_AT], ui->sensor, d->max, d->has_max, ui->now.unit);
    value(&rows[UI_MIN_AT], ui->sensor, d->min, d->has_min, ui->now.unit);
    rows[UI_MAX_ON].check = 1 + d->has_max;
    rows[UI_MIN_ON].check = 1 + d->has_min;
    rows[UI_NOTIFY].check = 1 + (d->alert && d->has_max);
    parent("Alerts", names, n, current);
    panel(signals[ui->sensor].name, clock, rows, UI_FIELDS, ui->focus, ui->editing);
}

static void dim(void) {
    canvas_side(-1);
    rect(0, 0, 450, HEIGHT, solid(0x05070b, .58f));
    canvas_side(0);
}

static void popup(const struct Ui *ui, const char *clock) {
    struct Row rows[2];
    const char *title;
    int n = 2, focus = 1;
    memset(rows, 0, sizeof rows);
    rows[0].info = 1;
    if (ui->popup == UI_OPTIONS) {
        title = "Options";
        rows[0].label = "Reset peaks";
        rows[0].info = focus = 0;
        n = 1;
    } else {
        title = signals[ui->sensor].name;
        rows[0].label = "Minimum must be below maximum";
        rows[1].label = "OK";
    }
    dim();
    panel(title, clock, rows, n, focus, 0);
}

/* A quadratic curve as a line, for small marks. */
static void bend(float x, float y, float way, const float c[3][2], float width) {
    float p[9][2];
    for (int i = 0; i < 9; ++i) {
        float t = (float)i / 8, u = 1 - t;
        p[i][0] = x + way * (u * u * c[0][0] + 2 * u * t * c[1][0] + t * t * c[2][0]);
        p[i][1] = y + u * u * c[0][1] + 2 * u * t * c[1][1] + t * t * c[2][1];
    }
    stroke((const float (*)[2])p, 9, width, 0);
}

/* The open book with an arrow at both ends of the BMW message strip. */
static void book(float x, float y, float way) {
    const float page[4][3][2] = {{{0, -10}, {-9, -16}, {-19, -12}}, {{-19, 10}, {-9, 6}, {0, 12}},
                                 {{0, 12}, {9, 6}, {19, 10}}, {{19, -12}, {9, -16}, {0, -10}}};
    const float arrow[3][2] = {{10, -5}, {14, -1}, {10, 3}};
    float tip[3][2];
    for (int i = 0; i < 4; ++i) bend(x, y, way, page[i], 2.5f);
    segment(x - way * 19, y - 12, x - way * 19, y + 10, 2.5f);
    segment(x + way * 19, y + 10, x + way * 19, y - 12, 2.5f);
    segment(x, y - 10, x, y + 12, 2.5f);
    segment(x + way * 5, y - 1, x + way * 13, y - 1, 2.5f);
    for (int i = 0; i < 3; ++i) { tip[i][0] = x + way * arrow[i][0]; tip[i][1] = y + arrow[i][1]; }
    stroke(tip, 3, 2.5f, 0);
    fill(solid(0x66717d, 1));
}

/* A warning fills the screen, laid out like a BMW Check Control message. The reading stays live. */
static void warning(const struct Ui *ui) {
    struct Paint arc = {0, -4, 0, 488, 0, 1, 4, {{0, 0x4f7396}, {.45f, 0xeaf7ff}, {.62f, 0xb9dcf3}, {1, 0x4f7396}}, 0};
    struct Paint rim = {0, 183, 0, 114, 0, 1, 3, {{0, 0xffffff}, {.45f, 0x7d8894}, {1, 0xd4dde6}}, 0};
    struct Paint face = {78, 217, 0, 0, 46, 1, 3, {{0, 0x5d6570}, {.5f, 0x1b1f26}, {1, 0x050608}}, 0};
    const float lead[3][2] = {{128, 132}, {134, 118}, {146, 118}};
    int i = ui->alert_sensor;
    char line[CICFW_ROW_MAX];
    float strip[27][2] = {{0, 0}}, curve[49][2];
    rect(0, 0, WIDTH, HEIGHT, solid(0x11131c, 1));
    for (int k = 0; k <= 24; ++k) {
        float t = (float)k / 24;
        strip[k + 1][0] = 42 + 144 * t * (1 - t);
        strip[k + 1][1] = HEIGHT * t;
    }
    strip[26][0] = 0;
    strip[26][1] = HEIGHT;
    polygon((const float (*)[2])strip, 27, 0);
    fill(solid(0x161b22, 1));
    /* Faint rings, only where they cross the strip. */
    for (int k = 0; k < 13; ++k) {
        int n = 0;
        for (int a = 0; a <= 48; ++a) {
            float angle = -PI / 2 * (float)a / 48, t;
            float x = -70 + (float)(40 + k * 13) * cosf(angle), y = 560 + (float)(130 + k * 30) * sinf(angle);
            t = y / HEIGHT;
            if (x < 0 || y < 0 || y > HEIGHT || x > 36 + 144 * t * (1 - t)) continue;
            curve[n][0] = x;
            curve[n++][1] = y;
        }
        if (n > 1) stroke((const float (*)[2])curve, n, 3, 0);
    }
    fill(solid(0x8fa3b5, .3f));
    arc_line(42, 114, 42, 9, arc);
    rect(217, 0, 2, HEIGHT, solid(0x3d4753, 1));
    book(184, 38, -1);
    book(184, 442, 1);
    segment(96, 194, 128, 132, 3);
    bend(0, 0, 1, lead, 3);
    segment(146, 118, 154, 118, 3);
    fill(solid(ORANGE, 1));
    circle(78, 240, 62, solid(0x0d1116, 1));
    circle(78, 240, 57, rim);
    circle(78, 240, 46, face);
    circle(96, 194, 5, solid(ORANGE, 1));
    rect(154, 95, 63, 46, solid(0x12161c, 1));
    frame(154, 95, 63, 46, 4, ORANGE);
    text(PANEL_FONT, 185.5f, 129, "OK", 30, 1, WHITE);
    icon(i, 244, 38, 1.5f, RED_ICON);
    text(PANEL_FONT, 350, 80, signals[i].name, 38, 0, 0xf1f5f9);
    int pos = shown(line, append_text(line, 0, "Now "), i, ui->now.sensors[i], ui->now.unit);
    pos = shown(line, append_text(line, pos, ". Your limit is "), i, (struct Reading){ui->limits[i].max, 1, 0}, ui->now.unit);
    append_text(line, pos, ".");
    text(PANEL_FONT, 244, 194, line, 38, 0, 0xf1f5f9);
    text(PANEL_FONT, 244, 242, "You set this limit in CIC Data Display.", 38, 0, 0xf1f5f9);
    text(PANEL_FONT, 244, 290, "It is not a BMW warning.", 38, 0, 0xf1f5f9);
}


void draw_ui(const struct Ui *ui, const char *clock, unsigned char *bgra, int width, int height) {
    if (!canvas_begin(bgra, width, height)) return;
    if (ui->popup == UI_ALERT) {
        warning(ui);
        return;
    }
    if (ui->screen == UI_DASH || ui->screen == UI_PEAKS) dashboard(ui, ui->screen == UI_PEAKS);
    else if (ui->screen == UI_EDITOR) editor(ui, clock);
    else rect(0, 0, WIDTH, HEIGHT, fade(0, HEIGHT, 0x3a4452, 0xa4b1c1));
    if (ui->popup) popup(ui, clock);
}

static struct Area join(struct Area a, struct Area b) {
    int right = a.x + a.width > b.x + b.width ? a.x + a.width : b.x + b.width;
    int bottom = a.y + a.height > b.y + b.height ? a.y + a.height : b.y + b.height;
    if (b.x < a.x) a.x = b.x;
    if (b.y < a.y) a.y = b.y;
    a.width = right - a.x;
    a.height = bottom - a.y;
    return a;
}

/* Compares 16-pixel tiles. Joins areas when the extra pixels cost less than another transfer. */
int changed_areas(const unsigned char *before, const unsigned char *after, int width, int height,
                  struct Area areas[MAX_AREAS]) {
    enum { TILE = 16, TRANSFER = 4096 };
    struct Area list[MAX_AREAS + 1];
    int n = 0;
    for (int y = 0; y < height; y += TILE) {
        int h = height - y < TILE ? height - y : TILE;
        for (int x = 0; x < width; x += TILE) {
            int w = width - x < TILE ? width - x : TILE, same = 1;
            for (int i = 0; same && i < h; ++i) {
                size_t at = ((size_t)(y + i) * (size_t)width + (size_t)x) * 4;
                same = !memcmp(before + at, after + at, (size_t)w * 4);
            }
            if (same) continue;
            struct Area tile = {x, y, w, h};
            if (n && list[n - 1].y == y && list[n - 1].x + list[n - 1].width == x) list[n - 1].width += w;
            else list[n++] = tile;
            while (n > 1) {
                int a = 0, b = 1, least = 0, found = 0;
                for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j) {
                    struct Area all = join(list[i], list[j]);
                    int extra = all.width * all.height - list[i].width * list[i].height - list[j].width * list[j].height;
                    if (found && extra >= least) continue;
                    found = 1; least = extra; a = i; b = j;
                }
                if (least > TRANSFER && n <= MAX_AREAS) break;
                list[a] = join(list[a], list[b]);
                list[b] = list[--n];
            }
        }
    }
    memcpy(areas, list, (size_t)n * sizeof *list);
    return n;
}
