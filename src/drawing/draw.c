#include "drawing/draw.h"
#include "drawing/widgets.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void divider(float x, float y) {
    struct Paint p = {x, 0, 624, 0, 0, 1, 3, {{0, 0x5d6c98}, {.5f, 0x93a4d0}, {1, 0x5d6c98}}, 1};
    rect(x, y, 624, 2, p);
}

static int under_panel(const struct Ui *ui, float left) { return ui->popup && left >= 450; }

static void column(const struct Ui *ui, const int *sensors, const float *middles, int n, float left, int peak) {
    const struct DashboardFrame *f = peak ? &ui->peaks : &ui->now;
    float widest = 0;
    if (under_panel(ui, left)) return;
    for (int i = 0; i < n; ++i) {
        float w = indicator_width(sensors[i], f->sensors[sensors[i]], f->unit);
        if (w > widest) widest = w;
    }
    float inset = widest < INDICATOR_WIDTH ? floorf((INDICATOR_WIDTH - widest) / 2 + .5f) : 0;
    for (int i = 0; i < n; ++i)
        indicator(sensors[i], f->sensors[sensors[i]], f->unit, peak ? 0 : ui_level(ui, sensors[i]), left, middles[i], inset);
}

static void page_hint(const struct Ui *ui, int peak) {
    char page[4] = {(char)('1' + ui->page), '/', (char)('0' + ui_pages(ui)), 0};
    boxed(38, 418, 112, 50, 0x07090d, 1.5f, 0x4a5563);
    circle(38, 443, 31, solid(0x07090d, 1));
    knob(38, 443, 29, 24);
    if (peak) {
        const float bar[2][2] = {{25, 429}, {51, 429}}, stem[2][2] = {{38, 460}, {38, 437}};
        const float head[3][2] = {{28, 446}, {38, 436}, {48, 446}};
        stroke(bar, 2, 3.5f, 0);
        stroke(stem, 2, 3.5f, 0);
        stroke(head, 3, 3.5f, 0);
        fill(solid(0xf3f7fb, 1));
    }
    if (ui_pages(ui) > 1) arrows(70, 144, 443, 10, 8, ORANGE);
    text(DASH_FONT, 107, 454, page, 31, 1, ORANGE);
}

static const char *link_text(const struct Ui *ui) {
    static const char *const texts[] = {
        [LINK_OK] = "", [LINK_SEARCHING] = "Finding the engine...", [LINK_NO_SERVICE] = "Diagnosis not available",
        [LINK_NO_ANSWER] = "No answer. Ignition on?", [LINK_LOST] = "Lost. Reconnecting...",
        [LINK_UNSUPPORTED] = "Engine not supported", [LINK_STOPPED] = "Stopped. Reopen app"};
    return texts[ui->link];
}

static void link_box(const struct Ui *ui) {
    const char *message = link_text(ui);
    if (!*message) return;
    float w = text_width(DASH_FONT, message, 25) + 36;
    if (under_panel(ui, 640 - w / 2)) return;
    boxed(640 - w / 2, 424, w, 42, 0x07090d, 1.5f, 0x4a5563);
    text(DASH_FONT, 640, 454, message, 25, 1, ORANGE);
}

enum { LEFT_COLUMN = 162, RIGHT_COLUMN = 802, ABOVE_HINT = 416 };

/* The sensors that have a dial, and the ends of its scale in the fixed point of the reading. */
static const struct Scale { int sensor, min, max; } scales[] = {{BOOST_CENTIBAR, 0, 350}, {ADVANCE, -200, 600}};

static void sensor_dial(const struct Ui *ui, int sensor, float x, float y, float size) {
    const struct Signal *s = &signals[sensor];
    struct Reading r = ui->now.sensors[sensor];
    for (unsigned i = 0; i < sizeof scales / sizeof *scales; ++i) {
        if (scales[i].sensor != sensor) continue;
        struct Dial d = {s->name, r.value, r.valid, scales[i].min, scales[i].max, {s->decimals, s->unit}, ui_level(ui, sensor), x, y, size};
        dial(&d);
        return;
    }
}

static void grid(const struct Ui *ui, int peak) {
    int list[MAX_PLACES], n = ui_places(ui, ui->page, list);
    int rows = (n + 1) / 2;
    float h = (float)(peak ? HEIGHT : ABOVE_HINT) / (float)rows;
    for (int i = 1; i < rows + !peak; ++i) {
        divider(8, (float)(int)((float)i * h + .5f));
        divider(648, (float)(int)((float)i * h + .5f));
    }
    int sensors[2][MAX_PLACES], count[2] = {0, 0}, alone = n % 2;
    float middles[2][MAX_PLACES];
    for (int i = 0; i < n - alone; ++i) {
        sensors[i % 2][count[i % 2]] = list[i];
        middles[i % 2][count[i % 2]++] = ((float)(i / 2) + .5f) * h;
    }
    column(ui, sensors[0], middles[0], count[0], LEFT_COLUMN, peak);
    column(ui, sensors[1], middles[1], count[1], RIGHT_COLUMN, peak);
    if (alone) column(ui, &list[n - 1], &(float){((float)(n / 2) + .5f) * h}, 1, (WIDTH - INDICATOR_WIDTH) / 2, peak);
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
        canvas_clear();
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
        float right[4];
        sensor_dial(ui, shows[0], 320, 57 + 127 * DIAL_ZOOM, 1);
        column(ui, &shows[1], (const float[]){44, 436}, 2, LEFT_COLUMN, 0);
        for (int i = 0; i < 4; ++i) {
            if (i) divider(648, (float)(int)(44.5f + ((float)i - .5f) * step));
            right[i] = (float)(int)(44.5f + (float)i * step);
        }
        column(ui, &shows[3], right, 4, RIGHT_COLUMN, 0);
    }
    page_hint(ui, peak);
    if (!peak) link_box(ui);
}

enum Check { NO_CHECK, UNCHECKED, CHECKED };

struct Row {
    const char *label;
    char value[ROW_MAX];
    int boxed, check, off, info;
};

static void arc_line(float from, float mid, float to, float width, struct Paint paint) {
    const float c[3][2] = {{from, -4}, {mid, 240}, {to, 484}};
    float p[25][2];
    curve(p, 25, c);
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
    const float c[3][2] = {{x - 34, y + (py - y) * .12f}, {x - 26, y}, {x - 14, y}};
    float p[11][2] = {{px, py}};
    curve(p + 1, 9, c);
    p[10][0] = x;
    p[10][1] = y;
    stroke((const float (*)[2])p, 11, 3, 0);
    fill(solid(ORANGE, 1));
    circle(px, py, 6, solid(ORANGE, 1));
}

enum { PANEL_ROWS = 8, ROW = 52, FIRST = 62, LEFT = 482, RIGHT = 1196 };

static void panel_row(const struct Row *r, int slot, int focused, int editing) {
    float y = (float)(FIRST + slot * ROW), x = LEFT + 22;
    unsigned ink = r->off ? 0x7d8896 : WHITE;
    if (focused) rect(425, y, RIGHT - 425, ROW - 2, fade(y, y + ROW - 2, 0x4b5768, 0x222935));
    if (r->check) {
        boxed(x, y + 14, 26, 26, 0x10151c, 3, ink);
        if (r->check == CHECKED) tick(x + 5, y + 25, ink, 5);
        x += 44;
    }
    text(PANEL_FONT, x, y + 38, r->label, 35, 0, ink);
    if (r->boxed) {
        boxed(800, y + 5, 380, ROW - 11, 0x0d1219, focused && editing ? 4 : 2, focused && editing ? ORANGE : 0x5c6c7e);
        text(PANEL_FONT, 990, y + 38, r->value, 33, 1, ink);
        if (focused && editing) arrows(836, 1144, y + 25, 12, 9, ORANGE);
    }
    if (!focused) return;
    frame(LEFT, y + 1, editing ? 306 : RIGHT - LEFT, ROW - 3, editing ? 2 : 4, editing ? 0x9a5631 : ORANGE);
    connector(y + ROW / 2, LEFT);
}

static void controller(void) {
    circle(405, 268, 70, solid(0x10151c, 1));
    ring(405, 268, 66, 5, sheen(202, 132, .7f));
    knob(400, 268, 60, 50);
    arrows(359, 441, 268, 12, 6, 0xcdd6df);
}

static void panel(const char *title, const char *clock, const struct Row *rows, int shown, int focus, int editing) {
    canvas_side(1);
    rect(340, 0, WIDTH - 340, HEIGHT, fade(0, HEIGHT, 0x191e27, 0x465162));
    rect(340, 0, WIDTH - 340, 56, fade(0, 56, 0x35465c, 0x151c27));
    rect(340, 56, WIDTH - 340, 2, solid(0x62748a, 1));
    canvas_side(0);
    text(PANEL_FONT, 462, 39, title, 33, 0, 0xe6f0fa);
    boxed(753, 9, 450, 38, 0x0d1219, 2, 0x5c6c7e);
    text(PANEL_FONT, 795, 39, clock ? clock : "--:--", 31, 0, 0xe6f0fa);
    arc_line(PANEL_TOP, PANEL_PULL, PANEL_BOTTOM, 9, sheen(-4, 488, 1));
    for (int i = 1; i < PANEL_ROWS; ++i)
        rect(425, (float)(FIRST + i * ROW - 1), RIGHT - 425, 2, solid(0x8b99aa, .3f));
    for (int i = 0; i < shown; ++i) panel_row(&rows[i], i, i == focus && !rows[i].info, editing);
    controller();
}

static void parent(const char *const *names, int count, int current) {
    struct Paint arc = {0, -4, 0, 488, 0, 1, 3, {{0, 0x26313d}, {.5f, 0x64798c}, {1, 0x26313d}}, 0};
    int start = current - 3 > count - 7 ? count - 7 : current - 3;
    if (start < 0) start = 0;
    canvas_side(-1);
    rect(0, 0, 450, HEIGHT, solid(0x0d1016, 1));
    rect(60, 55, 330, 2, solid(0x38424e, 1));
    text(PANEL_FONT, 120, 39, "Alerts", 32, 0, 0x93a0ae);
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
        [UI_MAX_AT] = "Maximum at:", [UI_MAX_ON] = "Maximum", [UI_MIN_AT] = "Minimum at:", [UI_MIN_ON] = "Minimum",
        [UI_NOTIFY] = "Alert above maximum", [UI_SAVE] = "Save", [UI_CANCEL] = "Cancel"};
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
    rows[UI_MAX_ON].check = UNCHECKED + d->has_max;
    rows[UI_MIN_ON].check = UNCHECKED + d->has_min;
    rows[UI_NOTIFY].check = UNCHECKED + (d->alert && d->has_max);
    parent(names, n, current);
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
    if (ui->popup == UI_OPTIONS) {
        title = "Options";
        rows[0].label = "Reset peaks";
        focus = 0;
        n = 1;
    } else {
        title = signals[ui->sensor].name;
        rows[0].label = "Minimum must be below maximum";
        rows[0].info = 1;
        rows[1].label = "OK";
    }
    dim();
    panel(title, clock, rows, n, focus, 0);
}

static void bend(float x, float y, float way, const float c[3][2], float width) {
    float p[9][2];
    curve(p, 9, c);
    for (int i = 0; i < 9; ++i) {
        p[i][0] = x + way * p[i][0];
        p[i][1] += y;
    }
    stroke((const float (*)[2])p, 9, width, 0);
}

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

static void warning(const struct Ui *ui) {
    const float lead[3][2] = {{128, 132}, {134, 118}, {146, 118}};
    int i = ui->alert_sensor;
    char line[ROW_MAX];
    float strip[27][2] = {{0, 0}}, arc[49][2];
    rect(0, 0, WIDTH, HEIGHT, solid(0x11131c, 1));
    for (int k = 0; k <= 24; ++k) {
        float t = (float)k / 24;
        strip[k + 1][0] = 42 + 144 * t * (1 - t);
        strip[k + 1][1] = HEIGHT * t;
    }
    strip[26][0] = 0;
    strip[26][1] = HEIGHT;
    polygon((const float (*)[2])strip, 27);
    fill(solid(0x161b22, 1));
    for (int k = 0; k < 13; ++k) {
        int n = 0;
        for (int a = 0; a <= 48; ++a) {
            float angle = -PI / 2 * (float)a / 48, t;
            float x = -70 + (float)(40 + k * 13) * cosf(angle), y = 560 + (float)(130 + k * 30) * sinf(angle);
            t = y / HEIGHT;
            if (x < 0 || y < 0 || y > HEIGHT || x > 36 + 144 * t * (1 - t)) continue;
            arc[n][0] = x;
            arc[n++][1] = y;
        }
        if (n > 1) stroke((const float (*)[2])arc, n, 3, 0);
    }
    fill(solid(0x8fa3b5, .3f));
    arc_line(42, 114, 42, 9, sheen(-4, 488, 1));
    rect(217, 0, 2, HEIGHT, solid(0x3d4753, 1));
    book(184, 38, -1);
    book(184, 442, 1);
    segment(96, 194, 128, 132, 3);
    bend(0, 0, 1, lead, 3);
    segment(146, 118, 154, 118, 3);
    fill(solid(ORANGE, 1));
    circle(78, 240, 62, solid(0x0d1116, 1));
    knob(78, 240, 57, 46);
    circle(96, 194, 5, solid(ORANGE, 1));
    boxed(154, 95, 63, 46, 0x12161c, 4, ORANGE);
    text(PANEL_FONT, 185.5f, 129, "OK", 30, 1, WHITE);
    icon(i, 244, 38, 1.5f, RED_ICON);
    text(PANEL_FONT, 350, 80, signals[i].name, 38, 0, 0xf1f5f9);
    int pos = append_reading(line, append_text(line, 0, "Now "), i, ui->now.sensors[i], ui->now.unit);
    pos = append_reading(line, append_text(line, pos, ". Your limit is "), i, (struct Reading){ui->limits[i].max, 1, 0}, ui->now.unit);
    append_text(line, pos, ".");
    text(PANEL_FONT, 244, 194, line, 38, 0, 0xf1f5f9);
    text(PANEL_FONT, 244, 242, "You set this limit in CIC Data Display.", 38, 0, 0xf1f5f9);
    text(PANEL_FONT, 244, 290, "It is not a BMW warning.", 38, 0, 0xf1f5f9);
}

void draw_inputs(const struct Ui *ui, struct Ui *shown) {
    int alert = ui->popup == UI_ALERT;
    memcpy(shown, ui, sizeof *shown);
    for (int i = 0; i < SENSOR_COUNT; ++i) {
        struct Reading *now = &shown->now.sensors[i], *peak = &shown->peaks.sensors[i];
        now->stamp = peak->stamp = 0;
        if (alert ? i != ui->alert_sensor : ui->screen != UI_DASH) memset(now, 0, sizeof *now);
        if (alert || ui->screen != UI_PEAKS) memset(peak, 0, sizeof *peak);
    }
}

void draw_ui(const struct Ui *ui, const char *clock, unsigned char *bgra, int width, int height) {
    if (!canvas_begin(bgra, width, height)) return;
    if (ui->popup == UI_ALERT) {
        canvas_clear();
        warning(ui);
        return;
    }
    if (ui->screen == UI_DASH || ui->screen == UI_PEAKS) dashboard(ui, ui->screen == UI_PEAKS);
    else {
        canvas_clear();
        if (ui->screen == UI_EDITOR) editor(ui, clock);
    }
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
