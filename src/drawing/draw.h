#ifndef CIC_DRAW_H
#define CIC_DRAW_H
#include "core/ui.h"
void draw_ui(const struct Ui *, const char *clock, unsigned char *bgra, int width, int height);
enum { MAX_AREAS = 12 };
struct Area { int x, y, width, height; };
int changed_areas(const unsigned char *before, const unsigned char *after, int width, int height,
                  struct Area areas[MAX_AREAS]);
#endif
