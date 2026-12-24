#ifndef CIC_CANVAS_H
#define CIC_CANVAS_H
#include "core/readings.h"

enum { WIDTH = 1280, HEIGHT = 480 };
enum { PANEL_FONT, DASH_FONT };
enum { TEXT = 0xdbe7ff, WHITE = 0xffffff, ORANGE = 0xff7a2f, RED = 0xc4281a, BLUE = 0x2a74d8, RED_ICON = 0xff3b24 };
#define PI 3.14159265f

struct Paint {
    float x, y, dx, dy, radius, alpha;
    int stops;
    struct { float at; unsigned rgb; } stop[4];
    int soft;
};
struct Paint solid(unsigned rgb, float alpha);
struct Paint fade(float y, float bottom, unsigned a, unsigned b);

int canvas_begin(unsigned char *bgra, int width, int height);
void canvas_clear(void);
unsigned char *canvas_pixels(int *width, int *height);
void canvas_side(int side);

void place(float x, float y, float scale);

void polygon(const float (*p)[2], int n);
void stroke(const float (*p)[2], int n, float width, int closed);     /* round caps and joins */
void segment(float ax, float ay, float bx, float by, float width);
void curve(float (*p)[2], int n, const float c[3][2]);
void fill(struct Paint);

void rect(float x, float y, float w, float h, struct Paint);
void frame(float x, float y, float w, float h, float line, unsigned rgb);
void circle(float x, float y, float r, struct Paint);
void ring(float x, float y, float r, float width, struct Paint);

float text_width(int font, const char *s, float size);
void text(int font, float x, float y, const char *s, float size, int align, unsigned rgb);
void icon(int sensor, float x, float y, float scale, unsigned rgb);
#endif
