#include "canvas.h"
#include "assets.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_EDGES = 4096, MAX_WIDTH = 4096, SAMPLES = 4 };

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

struct Paint solid(unsigned rgb, float alpha) {
    struct Paint p = {0, 0, 0, 0, 0, alpha, 1, {{0, rgb}}, 0};
    return p;
}

struct Paint fade(float y, float bottom, unsigned a, unsigned b) {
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

void place(float x, float y, float scale) {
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
void fill(struct Paint paint) {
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

void polygon(const float (*p)[2], int n, int reverse) {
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

void stroke(const float (*p)[2], int n, float width, int closed) {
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

void segment(float ax, float ay, float bx, float by, float width) {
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

void curve(float (*p)[2], int n, const float c[3][2]) {
    for (int i = 0; i < n; ++i) {
        float t = (float)i / (float)(n - 1), u = 1 - t;
        p[i][0] = u * u * c[0][0] + 2 * u * t * c[1][0] + t * t * c[2][0];
        p[i][1] = u * u * c[0][1] + 2 * u * t * c[1][1] + t * t * c[2][1];
    }
}

void rect(float x, float y, float w, float h, struct Paint paint) {
    box(x, y, w, h);
    fill(paint);
}

void frame(float x, float y, float w, float h, float line, unsigned rgb) {
    const float p[4][2] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
    stroke(p, 4, line, 1);
    fill(solid(rgb, 1));
}

void circle(float x, float y, float r, struct Paint paint) {
    disc(x, y, r);
    fill(paint);
}

void ring(float x, float y, float r, float width, struct Paint paint) {
    float p[48][2];
    for (int i = 0; i < 48; ++i) {
        p[i][0] = x + r * cosf(2 * PI * (float)i / 48);
        p[i][1] = y + r * sinf(2 * PI * (float)i / 48);
    }
    stroke((const float (*)[2])p, 48, width, 1);
    fill(paint);
}

static int glyph(const char **s) {
    unsigned char c = (unsigned char)*(*s)++;
    if (c == 0xc2 && (unsigned char)**s == 0xb0) { ++*s; return 95; }
    return c >= 32 && c < 127 ? c - 32 : 0;
}

float text_width(int font, const char *s, float size) {
    int width = 0;
    while (*s) width += fonts[font][glyph(&s)].width;
    return (float)width * size / 1000;
}

void text(int font, float x, float y, const char *s, float size, int align, unsigned rgb) {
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

void icon(int sensor, float x, float y, float scale, unsigned rgb) {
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

int canvas_begin(unsigned char *bgra, int width, int height) {
    if (width <= 0 || height <= 0 || width > MAX_WIDTH) return 0;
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
    return 1;
}

unsigned char *canvas_pixels(int *width, int *height) {
    *width = view.width;
    *height = view.height;
    return view.bgra;
}

void canvas_side(int side) { view.side = side; }
