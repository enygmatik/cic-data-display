/* Approved screens from docs/ui/ui-demo.html, in a 1280 x 480 space. */
#include "draw.h"
#include "assets.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH = 1280, HEIGHT = 480, MAX_EDGES = 4096, MAX_WIDTH = 4096, SAMPLES = 4 };
enum { PANEL_FONT, DASH_FONT };
enum { TEXT = 0xdbe7ff, WHITE = 0xffffff, ORANGE = 0xff7a2f, RED = 0xc4281a, BLUE = 0x2a74d8, RED_ICON = 0xff3b24 };
#define PI 3.14159265f

/* Fill: a color, or a gradient along a line or outward from a point. */
struct Paint {
    float x, y, dx, dy, radius, alpha;
    int stops;
    struct { float at; unsigned rgb; } stop[4];
    int soft;                   /* fade out toward both ends of the line */
};
struct Edge { float x, y, bottom, slope; int way; };

static struct {
    unsigned char *bgra;
    int width, height;
    float zoom, left, top;      /* design space to pixels */
    float scale, x, y;          /* current shape to design space */
    int side;                   /* -1 left of the panel curve, 1 right of it */
} view;
static struct Edge edges[MAX_EDGES];
static int edge_count;
static float coverage[MAX_WIDTH + 1];

static struct Paint solid(unsigned rgb, float alpha) {
    struct Paint p = {0, 0, 0, 0, 0, alpha, 1, {{0, rgb}}, 0};
    return p;
}

static struct Paint fade(float y, float bottom, unsigned a, unsigned b) {
    struct Paint p = {0, y, 0, bottom - y, 0, 1, 2, {{0, a}, {1, b}}, 0};
    return p;
}

static unsigned mix(unsigned a, unsigned b, float t) {
    unsigned out = 0;
    for (int s = 0; s < 24; s += 8) {
        float x = (float)(a >> s & 255), y = (float)(b >> s & 255);
        out |= (unsigned)(x + (y - x) * t + .5f) << s;
    }
    return out;
}

static unsigned color(const struct Paint *p, float x, float y) {
    if (p->stops == 1) return p->stop[0].rgb;
    float t;
    x -= p->x;
    y -= p->y;
    if (p->radius) t = sqrtf(x * x + y * y) / p->radius;
    else t = (x * p->dx + y * p->dy) / (p->dx * p->dx + p->dy * p->dy);
    int i = 0;
    while (i < p->stops && t >= p->stop[i].at) ++i;
    if (!i) return p->stop[0].rgb;
    if (i == p->stops) return p->stop[i - 1].rgb;
    return mix(p->stop[i - 1].rgb, p->stop[i].rgb,
               (t - p->stop[i - 1].at) / (p->stop[i].at - p->stop[i - 1].at));
}

static void place(float x, float y, float scale) {
    view.x = x;
    view.y = y;
    view.scale = scale;
}

static void edge(float ax, float ay, float bx, float by) {
    float k = view.scale * view.zoom, ox = view.left + view.x * view.zoom, oy = view.top + view.y * view.zoom;
    ax = ax * k + ox; bx = bx * k + ox; ay = ay * k + oy; by = by * k + oy;
    if (ay == by || edge_count == MAX_EDGES) return;
    int way = ay < by ? 1 : -1;
    if (way < 0) { float t = ax; ax = bx; bx = t; t = ay; ay = by; by = t; }
    edges[edge_count++] = (struct Edge){ax, ay, by, (bx - ax) / (by - ay), way};
}

static int by_top(const void *a, const void *b) {
    float x = ((const struct Edge *)a)->y, y = ((const struct Edge *)b)->y;
    return (x > y) - (x < y);
}

/* The curved border between a dimmed screen and the panel over it. */
static float curve_x(float y) {
    float t = y / HEIGHT, u = 1 - t;
    return u * u * 362 + 2 * u * t * 440 + t * t * 378;
}

/* Nonzero winding with four sub-scanlines and exact horizontal coverage. */
static void fill(struct Paint paint) {
    static int active[MAX_EDGES];
    static struct { float x; int way; } hit[MAX_EDGES];
    int next = 0, live = 0, count = edge_count;
    edge_count = 0;
    if (!count) return;
    qsort(edges, (size_t)count, sizeof *edges, by_top);
    int y = (int)floorf(edges[0].y);
    if (y < 0) y = 0;
    for (; y < view.height && (live || next < count); ++y) {
        int first = view.width, last = -1;
        float design = ((float)y + .5f - view.top) / view.zoom;
        float border = view.left + curve_x(design) * view.zoom;
        float low = view.side > 0 ? border : 0, high = view.side < 0 ? border : (float)view.width;
        while (next < count && edges[next].y < (float)y + 1) active[live++] = next++;
        for (int s = 0; s < SAMPLES; ++s) {
            float line = (float)y + ((float)s + .5f) / SAMPLES;
            int hits = 0, wind = 0;
            for (int i = 0; i < live; ++i) {
                const struct Edge *e = &edges[active[i]];
                if (line < e->y || line >= e->bottom) continue;
                float x = e->x + (line - e->y) * e->slope;
                int k = hits++;
                while (k && hit[k - 1].x > x) { hit[k] = hit[k - 1]; --k; }
                hit[k].x = x;
                hit[k].way = e->way;
            }
            for (int i = 0; i + 1 < hits; ++i) {
                wind += hit[i].way;
                if (!wind) continue;
                float a = hit[i].x < low ? low : hit[i].x, b = hit[i + 1].x > high ? high : hit[i + 1].x;
                if (a >= b) continue;
                int from = (int)a, to = (int)b;
                if (from < first) { memset(coverage + from, 0, (size_t)((last < 0 ? from + 1 : first) - from) * sizeof *coverage); first = from; }
                if (last < 0) last = from;
                if (to > last) { memset(coverage + last + 1, 0, (size_t)(to - last) * sizeof *coverage); last = to; }
                if (from == to) coverage[from] += b - a;
                else {
                    coverage[from] += (float)(from + 1) - a;
                    for (int x = from + 1; x < to; ++x) coverage[x] += 1;
                    coverage[to] += b - (float)to;
                }
            }
        }
        if (last >= view.width) last = view.width - 1;
        int flat = paint.stops == 1 || (!paint.radius && !paint.dx);
        unsigned rgb = color(&paint, 0, design);
        unsigned char *px = view.bgra + ((size_t)y * (size_t)view.width + (size_t)first) * 4;
        for (int x = first; x <= last; ++x, px += 4) {
            float a = coverage[x] * paint.alpha / SAMPLES;
            if (a <= 0) continue;
            if (a > 1) a = 1;
            if (!flat) rgb = color(&paint, ((float)x + .5f - view.left) / view.zoom, design);
            if (paint.soft) {
                float t = 4 * (((float)x + .5f - view.left) / view.zoom - paint.x) / paint.dx;
                if (t > 2) t = 4 - t;
                if (t < 1) a *= t > 0 ? t : 0;
            }
            int w = (int)(a * 256);
            for (int c = 0; c < 3; ++c)
                px[c] = (unsigned char)(px[c] + ((((int)(rgb >> (8 * c) & 255)) - px[c]) * w >> 8));
        }
        int kept = 0;
        for (int i = 0; i < live; ++i) if (edges[active[i]].bottom > (float)y + 1) active[kept++] = active[i];
        live = kept;
    }
}

static void polygon(const float (*p)[2], int n, int reverse) {
    for (int i = 0; i < n; ++i) {
        const float *a = p[i], *b = p[(i + 1) % n];
        if (reverse) edge(b[0], b[1], a[0], a[1]);
        else edge(a[0], a[1], b[0], b[1]);
    }
}

static void disc(float x, float y, float r) {
    float px = x + r, py = y;
    int n = r > 12 ? 48 : 10;
    for (int i = 1; i <= n; ++i) {
        float a = 2 * PI * (float)i / (float)n, qx = x + r * cosf(a), qy = y + r * sinf(a);
        edge(px, py, qx, qy);
        px = qx;
        py = qy;
    }
}

/* Round caps and joins. All pieces wind the same way, so overlaps merge. */
static void stroke(const float (*p)[2], int n, float width, int closed) {
    float r = width / 2;
    for (int i = 0; i < n; ++i) {
        disc(p[i][0], p[i][1], r);
        if (i + 1 == n && !closed) break;
        const float *a = p[i], *b = p[(i + 1) % n];
        float dx = b[0] - a[0], dy = b[1] - a[1], len = sqrtf(dx * dx + dy * dy);
        if (len < .001f) continue;
        dx *= r / len;
        dy *= r / len;
        const float quad[4][2] = {{a[0] + dy, a[1] - dx}, {b[0] + dy, b[1] - dx},
                                  {b[0] - dy, b[1] + dx}, {a[0] - dy, a[1] + dx}};
        polygon(quad, 4, 0);
    }
}

static void segment(float ax, float ay, float bx, float by, float width) {
    float dx = bx - ax, dy = by - ay, len = sqrtf(dx * dx + dy * dy);
    dx *= width / 2 / len;
    dy *= width / 2 / len;
    const float quad[4][2] = {{ax + dy, ay - dx}, {bx + dy, by - dx}, {bx - dy, by + dx}, {ax - dy, ay + dx}};
    polygon(quad, 4, 0);
}

static void box(float x, float y, float w, float h) {
    const float p[4][2] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
    polygon(p, 4, 0);
}

static void rect(float x, float y, float w, float h, struct Paint paint) {
    box(x, y, w, h);
    fill(paint);
}

static void frame(float x, float y, float w, float h, float line, unsigned rgb) {
    const float p[4][2] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
    stroke(p, 4, line, 1);
    fill(solid(rgb, 1));
}

static void circle(float x, float y, float r, struct Paint paint) {
    disc(x, y, r);
    fill(paint);
}

static void ring(float x, float y, float r, float width, struct Paint paint) {
    float p[48][2];
    for (int i = 0; i < 48; ++i) {
        p[i][0] = x + r * cosf(2 * PI * (float)i / 48);
        p[i][1] = y + r * sinf(2 * PI * (float)i / 48);
    }
    stroke((const float (*)[2])p, 48, width, 1);
    fill(paint);
}

static void divider(float x, float y) {
    struct Paint p = {x, 0, 624, 0, 0, 1, 3, {{0, 0x5d6c98}, {.5f, 0x93a4d0}, {1, 0x5d6c98}}, 1};
    rect(x, y, 624, 2, p);
}

static int glyph(const char **s) {
    unsigned char c = (unsigned char)*(*s)++;
    if (c == 0xc2 && (unsigned char)**s == 0xb0) { ++*s; return 95; }
    return c >= 32 && c < 127 ? c - 32 : 0;
}

static float text_width(int font, const char *s, float size) {
    int width = 0;
    while (*s) width += fonts[font][glyph(&s)].width;
    return (float)width * size / 1000;
}

/* align: 0 left, 1 middle, 2 right */
static void text(int font, float x, float y, const char *s, float size, int align, unsigned rgb) {
    float ox = view.x, oy = view.y, k = view.scale;
    x -= text_width(font, s, size) * (float)align / 2;
    while (*s) {
        int g = glyph(&s);
        place(ox + x * k, oy + y * k, k * size / 1000);
        for (int i = 0; i < fonts[font][g].count; ++i) {
            int n = lines[fonts[font][g].first + i].count, at = lines[fonts[font][g].first + i].first;
            for (int j = 0; j < n; ++j) {
                const short *a = points[at + j], *b = points[at + (j + 1) % n];
                edge(a[0], a[1], b[0], b[1]);
            }
        }
        fill(solid(rgb, 1));
        x += (float)fonts[font][g].width * size / 1000;
    }
    place(ox, oy, k);
}

static void icon(int sensor, float x, float y, float scale, unsigned rgb) {
    float p[64][2];
    place(x, y, scale);
    for (int i = 0; i < icons[sensor].strokes; ++i) {
        int first = lines[icons[sensor].stroke + i].first, n = lines[icons[sensor].stroke + i].count;
        for (int j = 0; j < n && j < 64; ++j) {
            p[j][0] = (float)points[first + j][0] / 20;
            p[j][1] = (float)points[first + j][1] / 20;
        }
        stroke((const float (*)[2])p, n < 64 ? n : 64, 3, lines[icons[sensor].stroke + i].closed);
    }
    fill(solid(rgb, 1));
    for (int i = 0; i < icons[sensor].solids; ++i) {
        int first = lines[icons[sensor].solid + i].first, n = lines[icons[sensor].solid + i].count;
        for (int j = 0; j < n; ++j) {
            const short *a = points[first + j], *b = points[first + (j + 1) % n];
            edge((float)a[0] / 20, (float)a[1] / 20, (float)b[0] / 20, (float)b[1] / 20);
        }
        fill(solid(rgb, 1));
    }
    if ((sensor >= CORR1 && sensor <= CORR6) || sensor == LAMBDA1 || sensor == LAMBDA2) {
        char digit[2] = {(char)('1' + sensor - (sensor <= CORR6 ? CORR1 : LAMBDA1)), 0};
        if (sensor <= CORR6) text(DASH_FONT, 24, 28, digit, 19, 1, rgb == RED_ICON ? rgb : WHITE);
        else text(DASH_FONT, 37, 35, digit, 19, 1, rgb == RED_ICON ? rgb : WHITE);
    }
    place(0, 0, 1);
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

static void cell(const struct Ui *ui, int i, float x, float y, float w, int big, int peak) {
    char row[CICFW_ROW_MAX];
    const struct DashboardFrame *f = peak ? &ui->peaks : &ui->now;
    int level = peak ? 0 : ui_level(ui, i);
    const char *unit = reading(row, i, f->sensors[i], f->unit);
    icon(i, x, y - 24, 1, 0xdfe9ff);
    if (level) rect(x + 66, y - (big ? 31 : 26), w - 66, big ? 62 : 52, solid(level > 0 ? RED : BLUE, 1));
    text(DASH_FONT, x + w - (big ? 86 : 88), y + (big ? 16 : 12), row, big ? 47 : 36, 2, level ? WHITE : TEXT);
    text(DASH_FONT, x + w - (big ? 74 : 78), y + (big ? 12 : 9), unit, big ? 28 : 21, 0, level ? WHITE : TEXT);
}

/* One place of a page: a reading, or a faint box when it was emptied. The frame marks where Push acts. */
static void spot(const struct Ui *ui, int shows, float x, float y, float w, int big, int peak, int framed) {
    float half = big ? 36 : 31;
    if (shows == UI_EMPTY) frame(x - 8, y - half, w + 16, 2 * half, 1.5f, 0x4a5563);
    else cell(ui, shows, x, y, w, big, peak);
    if (framed) frame(x - 8, y - half, w + 16, 2 * half, 4, ORANGE);
}

/* Bottom-left hint, as on the BMW map: tilting changes the number shown. */
static void helper(const struct Ui *ui, int peak) {
    char page[4] = {(char)('1' + ui->page), '/', (char)('0' + MAX_DASHBOARDS), 0};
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
    const float left[3][2] = {{70, 443}, {80, 435}, {80, 451}}, right[3][2] = {{144, 443}, {134, 451}, {134, 435}};
    polygon(left, 3, 0);
    polygon(right, 3, 0);
    fill(solid(ORANGE, 1));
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
    rect(640 - w / 2, 424, w, 42, solid(0x07090d, 1));
    frame(640 - w / 2, 424, w, 42, 1.5f, 0x4a5563);
    text(DASH_FONT, 640, 454, message, 25, 1, ORANGE);
}

static float left_of(int count, float w) { return .5f * WIDTH / (float)count - w / 2; }
static float column_x(int column, int count, float w) { return (float)column * WIDTH / (float)count + left_of(count, w); }

static void grid(const struct Ui *ui, int peak) {
    int list[MAX_PLACES], n = ui_places(ui, ui->page, list), places = n;
    if (peak) {         /* nothing was recorded for an emptied place */
        int kept = 0;
        for (int i = 0; i < n; ++i) if (list[i] != UI_EMPTY) list[kept++] = list[i];
        n = kept;
    }
    if (places && !n) return;   /* a page the driver emptied stays blank */
    int columns = n > 12 ? 4 : n > 8 ? 3 : 2, rows = (n + columns - 1) / columns, big = columns == 2;
    float w = big ? 320 : columns == 4 ? 256 : 300;
    if (!n) {
        const char *message = link_text(ui);
        if (peak || !*message) text(DASH_FONT, WIDTH / 2, 252, *message ? message : "No supported sensors", 36, 1, TEXT);
        return;
    }
    /* Keep a strip free when the last row would reach the helper or the status box. */
    int last = n - (rows - 1) * columns, strip = left_of(last, w) < 158;
    for (int i = 0; i < last && !peak && *link_text(ui); ++i) {
        float x = column_x(i, last, w);
        if (((float)rows - .5f) * HEIGHT / (float)rows + 31 > 424 && x < 806 && x + w > 474) strip = 1;
    }
    float h = (float)(strip ? 416 : HEIGHT) / (float)rows;
    for (int i = 1; i < rows + strip; ++i) {
        divider(8, (float)(int)((float)i * h + .5f));
        divider(648, (float)(int)((float)i * h + .5f));
    }
    for (int i = 0; i < n; ++i) {
        int row = i / columns, count = n - row * columns < columns ? n - row * columns : columns;
        float x = column_x(i % columns, count, w), y = ((float)row + .5f) * h;
        spot(ui, list[i], x, y, w, big, peak, !peak && i == ui->focus);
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

/* The dial shows one of the sensors that have a scale for it. */
static void dial(const struct Ui *ui, int sensor, int framed) {
    const struct Dial *scale = ui_dial(sensor);
    struct Reading r = ui->now.sensors[sensor];
    char row[CICFW_ROW_MAX];
    int level = ui_level(ui, sensor);
    const float cx = 320, cy = 57 + 127 * 1.68f, zoom = 1.68f, rim = 91 * zoom;
    struct Paint off = {cx, cy, 0, 0, rim, 1, 3, {{.86f, 0x2a0d16}, {.95f, 0x5c1a22}, {1, 0x47141c}}, 0};
    struct Paint lit = {cx, cy, 0, 0, rim, 1, 3, {{.86f, 0xc92a1f}, {.93f, 0xf04a3a}, {1, 0xff7566}}, 0};
    float at = r.valid ? (float)r.value / (float)scale->full : 0, line[41][2], size = 22;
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
    if (framed) frame(148, 98, 344, 288, 4, ORANGE);
}

static void dashboard(const struct Ui *ui, int peak) {
    /* The first page, in the order the frame visits it. The dial is drawn by itself. */
    static const float main_page[][2] = {{174, 44}, {0, 0}, {174, 436}, {814, 44}, {814, 142}, {814, 240},
                                         {814, 338}, {814, 436}};
    struct Paint navy = {0, 0, WIDTH, 144 * .375f, 0, 1, 3, {{0, 0x2b3454}, {.57f, 0x1e2540}, {1, 0x151a2f}}, 0};
    static unsigned char *cache;
    static int cached_width, cached_height;
    size_t size = (size_t)view.width * (size_t)view.height * 4;
    if (cache && cached_width == view.width && cached_height == view.height) memcpy(view.bgra, cache, size);
    else {
        rect(0, 0, WIDTH, HEIGHT, navy);
        free(cache);
        if ((cache = malloc(size))) memcpy(cache, view.bgra, size);
        cached_width = view.width;
        cached_height = view.height;
    }
    if (ui->page || peak) grid(ui, peak);
    else {
        int shows[MAX_PLACES], n = ui_places(ui, 0, shows);
        for (int i = 0; i < 4; ++i) divider(i % 2 ? 648 : 8, i < 2 ? 86 : 392);
        for (int i = 0; i < n; ++i) {
            if (i == DIAL_PLACE) dial(ui, shows[i], i == ui->focus);
            else spot(ui, shows[i], main_page[i][0], main_page[i][1], 292, 1, 0, i == ui->focus);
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
    int current;                    /* ticked: what is in use now */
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
    if (r->current) tick(RIGHT - 62, y + 28, ink, 5);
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

/* Everything right of the curve. rows holds the visible slots only. */
static void panel(const char *title, const char *clock, const struct Row *rows,
                  int shown, int start, int count, int focus, int editing) {
    struct Paint arc = {0, -4, 0, 488, 0, 1, 4, {{0, 0x4f7396}, {.45f, 0xeaf7ff}, {.62f, 0xb9dcf3}, {1, 0x4f7396}}, 0};
    view.side = 1;
    rect(340, 0, WIDTH - 340, HEIGHT, fade(0, HEIGHT, 0x191e27, 0x465162));
    rect(340, 0, WIDTH - 340, 56, fade(0, 56, 0x35465c, 0x151c27));
    rect(340, 56, WIDTH - 340, 2, solid(0x62748a, 1));
    view.side = 0;
    text(PANEL_FONT, 462, 39, title, 33, 0, 0xe6f0fa);
    rect(753, 9, 450, 38, solid(0x0d1219, 1));
    frame(753, 9, 450, 38, 2, 0x5c6c7e);
    text(PANEL_FONT, 795, 39, clock ? clock : "--:--", 31, 0, 0xe6f0fa);
    arc_line(362, 440, 378, 9, arc);
    for (int i = 1; i < SHOWN; ++i)
        rect(425, (float)(FIRST + i * ROW - 1), RIGHT - 425, 2, solid(0x8b99aa, .3f));
    for (int i = 0; i < shown; ++i) panel_row(&rows[i], i, start + i == focus && !rows[i].info, editing);
    if (count > SHOWN) {
        rect(RIGHT + 6, 65, 5, 410, solid(0x10151c, 1));
        rect(RIGHT + 6, 65 + 410 * (float)start / (float)count, 5, 410 * (float)SHOWN / (float)count, solid(0xc4d6e6, 1));
    }
    knob();
}

/* The list a panel was opened from, left of the curve. */
static void parent(const char *title, const char *const *names, int count, int current) {
    struct Paint arc = {0, -4, 0, 488, 0, 1, 3, {{0, 0x26313d}, {.5f, 0x64798c}, {1, 0x26313d}}, 0};
    int start = current - 3 > count - 7 ? count - 7 : current - 3;
    if (start < 0) start = 0;
    view.side = -1;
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
    view.side = 0;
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
    panel(signals[ui->sensor].name, clock, rows, UI_FIELDS, 0, UI_FIELDS, ui->focus, ui->editing);
}

/* A panel opened over a screen leaves that screen dimmed, left of the curve. */
static void dim(void) {
    view.side = -1;
    rect(0, 0, 450, HEIGHT, solid(0x05070b, .58f));
    view.side = 0;
}

/* The sensors for the framed place, eight rows at a time: a click then redraws two rows, not the list. */
static void picker(const struct Ui *ui, const char *clock) {
    static const char *const groups[] = {"Engine", "Performance", "Diagnostics"};
    int list[UI_PICKER_ROWS], cursor, shows, count = ui_picker(ui, list, &cursor, &shows);
    struct Row rows[SHOWN];
    if (!count) return;
    int start = cursor / SHOWN * SHOWN, n = count - start < SHOWN ? count - start : SHOWN;
    memset(rows, 0, sizeof rows);
    for (int i = 0; i < n; ++i) {
        int row = list[start + i];
        rows[i].label = row == UI_EMPTY ? "Empty" : row == UI_RESET ? "Reset this page" :
                        row <= UI_HEADING ? groups[UI_HEADING - row] : signals[row].name;
        rows[i].info = rows[i].off = row <= UI_HEADING;
        rows[i].current = row == shows;
    }
    dim();
    panel(shows == UI_EMPTY ? "Empty" : signals[shows].name, clock, rows, n, start, count, cursor, 0);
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
    panel(title, clock, rows, n, 0, n, focus, 0);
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
    static struct Ui behind;
    if (width <= 0 || height <= 0 || width > MAX_WIDTH) return;
    if (ui->popup == UI_PICKER) {       /* the screen behind the picker holds still */
        behind = *ui;
        behind.now = ui->held;
        ui = &behind;
    }
    memset(&view, 0, sizeof view);
    view.bgra = bgra;
    view.width = width;
    view.height = height;
    view.zoom = (float)width / WIDTH < (float)height / HEIGHT ? (float)width / WIDTH : (float)height / HEIGHT;
    view.left = ((float)width - WIDTH * view.zoom) / 2;
    view.top = ((float)height - HEIGHT * view.zoom) / 2;
    place(0, 0, 1);
    for (int i = 0; i < width * height; ++i) {
        const unsigned char black[4] = {0, 0, 0, 255};
        memcpy(bgra + i * 4, black, 4);
    }
    if (ui->popup == UI_ALERT) {
        warning(ui);
        return;
    }
    if (ui->screen == UI_DASH || ui->screen == UI_PEAKS) dashboard(ui, ui->screen == UI_PEAKS);
    else if (ui->screen == UI_EDITOR) editor(ui, clock);
    else rect(0, 0, WIDTH, HEIGHT, fade(0, HEIGHT, 0x3a4452, 0xa4b1c1));
    if (ui->popup == UI_PICKER) picker(ui, clock);
    else if (ui->popup) popup(ui, clock);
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
