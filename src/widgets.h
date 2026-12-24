/* Components: each draws only what it is handed. No app state, no screen, no engine. */
#ifndef CIC_WIDGETS_H
#define CIC_WIDGETS_H
#include "canvas.h"

/* How a number is written: fixed point with this many decimals, and its unit. */
struct Format {
    int decimals;
    const char *unit;
};

/* A round dial. Value, min and max are in the fixed point of the format. */
struct Dial {
    const char *name;
    int value, has_value;
    int min, max;
    struct Format format;
    int level;          /* the value against a limit: -1 below, 1 above, 0 otherwise */
    float x, y, size;   /* the center, and 1 for the size on the Engine page */
};
/* Without a value: -- under the dial, no pointer, nothing lit. A value past an end stays at that end.
 * A range with max not above min draws the face alone. */
/* How much larger than its design a dial of size 1 is drawn. Its arc is 91 of the design across. */
#define DIAL_ZOOM 1.68f
void dial(const struct Dial *);
/* Between two numbers on the face: the smallest of 1, 2 or 5 times a power of ten that crosses the
 * range in at most four steps. Ticks stand at every half step. 0 without a range. */
int dial_step(int min, int max);

/* One reading: the icon of its sensor, then the value it is handed and its unit. left and middle say
 * where: the left edge and the middle line of a place INDICATOR_WIDTH wide and twice INDICATOR_HALF high.
 * level colors the place: -1 below a limit, 1 above, 0 otherwise. */
enum { INDICATOR_WIDTH = 316, INDICATOR_HALF = 38 };
void indicator(int sensor, struct Reading, enum TemperatureUnit, int level, float left, float middle);
/* A reading as the driver sees it: regeneration is on or off, not a number. Returns the new length. */
int append_shown(char *row, int pos, int sensor, struct Reading, enum TemperatureUnit);

/* The controller knob, from its center and the radius of its rim and of its face. */
void knob(float x, float y, float rim, float face);
void boxed(float x, float y, float w, float h, unsigned rgb, float line, unsigned border);
/* Two arrows that point apart, from the tip of each. */
void arrows(float left, float right, float y, float depth, float half, unsigned rgb);
/* The light along the controller's arc, from top to bottom. */
struct Paint sheen(float y, float height, float alpha);
#endif
