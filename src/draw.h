/* Draws one UI snapshot. Renderer process and host preview only. */
#ifndef CIC_DRAW_H
#define CIC_DRAW_H
#include "ui.h"
/* clock is "HH:MM" or NULL. Pixels are BGRA8888, stride width * 4. Not reentrant. */
void draw_ui(const struct Ui *, const char *clock, unsigned char *bgra, int width, int height);
/* Rectangles covering every difference between two frames. Returns how many, up to MAX_AREAS. */
enum { MAX_AREAS = 12 };
struct Area { int x, y, width, height; };
int changed_areas(const unsigned char *before, const unsigned char *after, int width, int height,
                  struct Area areas[MAX_AREAS]);
#endif
