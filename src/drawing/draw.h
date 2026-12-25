#ifndef CIC_DRAW_H
#define CIC_DRAW_H
#include "core/ui.h"
void draw_ui(const struct Ui *, const char *clock, unsigned char *bgra, int width, int height);
/* The snapshot with every reading its screen does not show cleared. Two snapshots that give the
 * same result draw the same picture, so the second need not be drawn. */
void draw_inputs(const struct Ui *, struct Ui *shown);
enum { MAX_AREAS = 12 };
struct Area { int x, y, width, height; };
int changed_areas(const unsigned char *before, const unsigned char *after, int width, int height,
                  struct Area areas[MAX_AREAS]);
#endif
