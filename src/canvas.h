/* The drawing surface: shapes, text and sensor icons in a 1280 x 480 design space.
 * Renderer process and host preview only. Knows no screen and no app state. Not reentrant. */
#ifndef CIC_CANVAS_H
#define CIC_CANVAS_H
#include "readings.h"

enum { WIDTH = 1280, HEIGHT = 480 };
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
struct Paint solid(unsigned rgb, float alpha);
struct Paint fade(float y, float bottom, unsigned a, unsigned b);

/* Starts a frame on black. Pixels are BGRA8888, stride width * 4. Zero if the size cannot be drawn. */
int canvas_begin(unsigned char *bgra, int width, int height);
unsigned char *canvas_pixels(int *width, int *height);
void canvas_side(int side);     /* -1 draws left of the panel curve only, 1 right of it, 0 everywhere */

/* Where the shapes that follow go: an origin in the design space and a scale. */
void place(float x, float y, float scale);

/* Shapes collect until fill paints them together. All wind the same way, so overlaps merge. */
void polygon(const float (*p)[2], int n, int reverse);
void disc(float x, float y, float r);
void stroke(const float (*p)[2], int n, float width, int closed);     /* round caps and joins */
void segment(float ax, float ay, float bx, float by, float width);
void box(float x, float y, float w, float h);
/* n points along the curve from c[0] to c[2] that bends toward c[1], for stroke. */
void curve(float (*p)[2], int n, const float c[3][2]);
void fill(struct Paint);

/* Shapes painted at once. */
void rect(float x, float y, float w, float h, struct Paint);
void frame(float x, float y, float w, float h, float line, unsigned rgb);
void circle(float x, float y, float r, struct Paint);
void ring(float x, float y, float r, float width, struct Paint);

float text_width(int font, const char *s, float size);
/* align: 0 left, 1 middle, 2 right */
void text(int font, float x, float y, const char *s, float size, int align, unsigned rgb);
void icon(int sensor, float x, float y, float scale, unsigned rgb);
#endif
