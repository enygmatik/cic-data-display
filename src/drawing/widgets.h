#ifndef CIC_WIDGETS_H
#define CIC_WIDGETS_H
#include "core/readings.h"
#include "drawing/canvas.h"

struct Format {
    int decimals;
    const char *unit;
};

struct Dial {
    const char *name;
    int value, has_value;
    int min, max;
    struct Format format;
    int level;
    float x, y, size;
};
#define DIAL_ZOOM 1.68f
void dial(const struct Dial *);
int dial_step(int min, int max);

/* A reading is its icon, value and unit in one line, starting inset pixels into its box. The icon
 * takes the first INDICATOR_ICON pixels of the line, with the space after it. */
enum { INDICATOR_WIDTH = 316, INDICATOR_HALF = 38, INDICATOR_ICON = 80, INDICATOR_UNIT_GAP = 10 };
float indicator_width(int sensor, struct Reading, enum TemperatureUnit);
void indicator(int sensor, struct Reading, enum TemperatureUnit, int level, float left, float middle, float inset);

void knob(float x, float y, float rim, float face);
void boxed(float x, float y, float w, float h, unsigned rgb, float line, unsigned border);
void arrows(float left, float right, float y, float depth, float half, unsigned rgb);
struct Paint sheen(float y, float height, float alpha);
#endif
