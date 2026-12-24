/* Draws the components by themselves, on a canvas with no app state behind it. */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "widgets.h"

static unsigned char *pixels;

static int near(float x, float y, unsigned rgb) {
    const unsigned char *p = pixels + ((int)y * 1280 + (int)x) * 4;
    return abs(p[2] - (int)(rgb >> 16)) + abs(p[1] - (int)(rgb >> 8 & 255)) + abs(p[0] - (int)(rgb & 255)) < 40;
}
static void clear(void) { assert(canvas_begin(pixels, 1280, 480)); }
static int colored(float x, float y, float half, unsigned rgb) {
    int n = 0;
    for (float j = y - half; j <= y + half; ++j) for (float i = x - half; i <= x + half; ++i) n += near(i, j, rgb);
    return n;
}

#define LIT 0xf04a3a
#define UNLIT 0x5c1a22
#define TICK 0xf4f7ff
#define POINTER 0xff6a55
static struct Dial d;
/* A point of the dial: how far along the arc, and how far from the center at the size of the Engine page. */
static float px(float along, float radius) { return d.x + radius * DIAL_ZOOM * d.size * cosf((150 + 240 * along) * PI / 180); }
static float py(float along, float radius) { return d.y + radius * DIAL_ZOOM * d.size * sinf((150 + 240 * along) * PI / 180); }
static int arc(float along, unsigned rgb) { return near(px(along, 84.7f), py(along, 84.7f), rgb); }
static int tick(float along) { return near(px(along, 92), py(along, 92), TICK); }
static int number(float along) { return colored(px(along, 60), py(along, 60), 7 * d.size, TEXT) > 0; }
static int pointer(float along) { return near(px(along, 95.5f), py(along, 95.5f), POINTER); }
/* The middle of one of the 48 segments of the arc. */
static float segment_at(int i) { return ((float)i + .5f) / 48; }
static void draw(int min, int max, int decimals, int value, int has_value) {
    d.min = min; d.max = max; d.format.decimals = decimals; d.value = value; d.has_value = has_value;
    clear();
    dial(&d);
}

static void steps(void) {
    assert(dial_step(0, 200) == 50 && dial_step(0, 350) == 100 && dial_step(-200, 600) == 200);
    assert(dial_step(40, 120) == 20 && dial_step(0, 7) == 2 && dial_step(0, 4) == 1 && dial_step(0, 100000) == 50000);
    assert(dial_step(5, 5) == 0 && dial_step(9, 2) == 0);
}

static void faces(void) {
    d = (struct Dial){.name = "Boost", .format = {2, "bar"}, .x = 320, .y = 270, .size = 1};
    /* 0 to 2: nine ticks, a number at every second one. */
    draw(0, 200, 2, 0, 0);
    for (int i = 0; i <= 8; ++i) assert(tick((float)i / 8) && number((float)i / 8) == !(i % 2));
    assert(!tick(1.f / 16) && !tick(15.f / 16));
    /* 0 to 3.5: eight ticks half a bar apart, the last at the end, and numbers at 0, 1, 2, 3. */
    draw(0, 350, 2, 0, 0);
    for (int i = 0; i <= 7; ++i) assert(tick((float)i / 7) && number((float)i / 7) == !(i % 2));
    assert(!tick(1.f / 8) && !tick(.5f));
    /* -20 to 60 in tenths: the face of the ignition dial. */
    draw(-200, 600, 1, 0, 0);
    for (int i = 0; i <= 8; ++i) assert(tick((float)i / 8) && number((float)i / 8) == !(i % 2));
    /* 0 to 7: numbers at 0, 2, 4, 6 and a tick at every whole number. */
    draw(0, 7, 0, 0, 0);
    for (int i = 0; i <= 7; ++i) assert(tick((float)i / 7) && number((float)i / 7) == !(i % 2));
    /* A range that starts between two round numbers has its first number at the next one. */
    draw(30, 120, 0, 30, 0);
    assert(dial_step(30, 120) == 50 && number(20.f / 90) && number(70.f / 90) && !number(0) && tick(45.f / 90) && !tick(0));
}

static void values(void) {
    d = (struct Dial){.name = "Level", .format = {0, "%"}, .x = 320, .y = 270, .size = 1};
    draw(0, 100, 0, 50, 1);
    for (int i = 0; i < 48; ++i) assert(arc(segment_at(i), i < 24 ? LIT : UNLIT));
    assert(pointer(.5f) && !pointer(0) && !pointer(1));
    /* Past either end the pointer stays at the end. */
    draw(0, 100, 0, -30, 1);
    for (int i = 0; i < 48; ++i) assert(arc(segment_at(i), UNLIT));
    assert(pointer(0) && !pointer(.5f));
    draw(0, 100, 0, 140, 1);
    for (int i = 0; i < 48; ++i) assert(arc(segment_at(i), LIT));
    assert(pointer(1) && !pointer(.5f));
    /* No value: nothing lit and no pointer. */
    draw(0, 100, 0, 50, 0);
    for (int i = 0; i < 48; ++i) assert(arc(segment_at(i), UNLIT));
    assert(!pointer(0) && !pointer(.5f));
    /* The limit state colors the box behind the value. */
    draw(0, 100, 0, 50, 1);
    assert(!near(d.x - 50, d.y + 58, RED) && !near(d.x - 50, d.y + 58, BLUE));
    d.level = 1; draw(0, 100, 0, 50, 1); assert(near(d.x - 50, d.y + 58, RED) && near(d.x + 50, d.y + 100, RED));
    d.level = -1; draw(0, 100, 0, 50, 1); assert(near(d.x - 50, d.y + 58, BLUE) && near(d.x + 50, d.y + 100, BLUE));
    d.level = 0;
    /* Anywhere, at any size. */
    d.x = 900; d.y = 200; d.size = .5f;
    draw(0, 100, 0, 50, 1);
    assert(arc(segment_at(0), LIT) && arc(segment_at(23), LIT) && arc(segment_at(24), UNLIT) && pointer(.5f) && tick(.25f));
    assert(!colored(320, 270, 150, LIT) && !colored(320, 270, 150, UNLIT));
    /* A range that is no range: the face alone. */
    d.x = 320; d.y = 270; d.size = 1;
    for (int max = 50; max >= 20; max -= 30) {
        draw(50, max, 0, 50, 1);
        for (int i = 0; i < 48; ++i) assert(arc(segment_at(i), UNLIT));
        assert(!pointer(0) && !pointer(1) && !tick(0) && !number(0));
    }
}

/* What a component wrote is checked against the same text drawn by itself: the two pictures agree
 * in the rectangle around it. The component's picture is put back afterwards. */
static unsigned char *kept;
static void keep(void) { memcpy(kept, pixels, 1280 * 480 * 4); clear(); }
static int agrees(float x, float y, float half_width, float half_height) {
    int same = 1, inked = 0;
    for (int j = (int)(y - half_height); j <= (int)(y + half_height); ++j)
        for (int i = (int)(x - half_width); i <= (int)(x + half_width); ++i) {
            const unsigned char *a = pixels + (j * 1280 + i) * 4, *b = kept + (j * 1280 + i) * 4;
            /* A faint line of the dial may cross the rectangle. Text is bright. */
            if (a[0] + a[1] + a[2] < 300 && b[0] + b[1] + b[2] < 300) continue;
            same &= abs(a[0] - b[0]) + abs(a[1] - b[1]) + abs(a[2] - b[2]) < 40;
            inked = 1;
        }
    memcpy(pixels, kept, 1280 * 480 * 4);
    return same && inked;
}
static int face_says(float along, const char *number) {
    float a = (150 + 240 * along) * PI / 180;
    keep();
    place(d.x, d.y, DIAL_ZOOM * d.size);
    text(DASH_FONT, 60 * cosf(a), 60 * sinf(a) + 6.7f, number, 20, 1, TEXT);
    place(0, 0, 1);
    return agrees(px(along, 60), py(along, 60), 24 * d.size, 16 * d.size);
}
static int middle_says(const char *name, const char *unit) {
    keep();
    place(d.x, d.y, DIAL_ZOOM * d.size);
    text(DASH_FONT, 0, -5, name, 17, 1, 0x9fb0d0);
    text(DASH_FONT, 0, 17, unit, 22, 1, TEXT);
    place(0, 0, 1);
    return agrees(d.x, d.y, 70 * d.size, 38 * d.size);
}
static int value_says(const char *value) {
    float top = floorf(d.y + 51.64f * d.size + .5f);
    keep();
    text(DASH_FONT, d.x, top + 42 * d.size, value, 44 * d.size, 1, d.level ? WHITE : TEXT);
    return agrees(d.x, top + 27 * d.size, 56 * d.size, 26 * d.size);
}

static void texts(void) {
    /* The face of the boost dial reads 0, 1, 2, 3, with the name and the unit in the middle. */
    d = (struct Dial){.name = "Boost", .format = {2, "bar"}, .x = 320, .y = 270, .size = 1};
    draw(0, 350, 2, 175, 1);
    assert(face_says(0, "0") && face_says(2.f / 7, "1") && face_says(4.f / 7, "2") && face_says(6.f / 7, "3"));
    assert(!face_says(2.f / 7, "2") && !face_says(2.f / 7, "1.00") && !face_says(2.f / 7, "100"));
    assert(middle_says("Boost", "bar") && !middle_says("Boost", "") && !middle_says("", "bar"));
    /* The value under it has the decimals of the format, also past the end of the scale. */
    assert(value_says("1.75") && !value_says("175") && !value_says("1.8"));
    draw(0, 350, 2, 390, 1); assert(value_says("3.90"));
    draw(0, 350, 2, 175, 0); assert(value_says("--") && !value_says("0"));
    /* Half a bar apart on a scale to 2 bar, and no trailing zeros. */
    draw(0, 200, 2, 0, 0);
    assert(face_says(.25f, "0.5") && face_says(.5f, "1") && face_says(.75f, "1.5") && face_says(1, "2"));
    /* The ignition face, below zero too, anywhere and at any size. */
    d = (struct Dial){.name = "Ignition", .format = {1, "\xc2\xb0"}, .x = 900, .y = 200, .size = .5f};
    draw(-200, 600, 1, -35, 1);
    assert(face_says(0, "-20") && face_says(.25f, "0") && face_says(.5f, "20") && face_says(.75f, "40") && face_says(1, "60"));
    assert(value_says("-3.5") && !value_says("3.5"));
}

static int ink(int x, int y) {
    const unsigned char *p = pixels + (y * 1280 + x) * 4;
    return p[0] || p[1] || p[2];
}
/* Pixels that are not background inside a rectangle, or everywhere outside it. */
static int inked(int x, int y, int w, int h, int inside) {
    int n = 0;
    if (inside) {
        for (int j = y; j < y + h; ++j) for (int i = x; i < x + w; ++i) n += ink(i, j);
        return n;
    }
    for (int j = 0; j < 480; ++j) for (int i = 0; i < 1280; ++i)
        if (i < x || i >= x + w || j < y || j >= y + h) n += ink(i, j);
    return n;
}
/* The rightmost column with ink in a rectangle, or -1. */
static int right_end(int x, int y, int w, int h) {
    for (int i = x + w - 1; i >= x; --i) if (inked(i, y, 1, h, 1)) return i;
    return -1;
}
static void show(int sensor, int value, int valid, int level, float left, float middle) {
    clear();
    indicator(sensor, (struct Reading){value, valid, 0}, CELSIUS, level, left, middle);
}

static void indicators(void) {
    /* The icon, then the value with its unit, and nothing outside the place of one reading. */
    show(COOLANT_C, 92, 1, 0, 200, 100);
    assert(inked(200, 62, 94, 76, 1) > 300 && inked(294, 62, 222, 76, 1) > 300);
    assert(!inked(200, 62, INDICATOR_WIDTH, 2 * INDICATOR_HALF, 0));
    assert(!colored(210, 66, 2, RED) && !colored(210, 66, 2, BLUE));
    int with_unit = right_end(294, 62, 222, 76);
    /* It shows the value it is handed, whatever that is. */
    show(COOLANT_C, 104, 1, 0, 200, 100);
    assert(right_end(294, 62, 222, 76) > with_unit);
    /* The number is the one it was handed. */
    keep();
    text(DASH_FONT, 294, 115, "104", 42, 0, TEXT);
    assert(agrees(294 + 40, 100, 40, 24));
    show(COOLANT_C, 104, 1, 0, 200, 100);
    keep();
    text(DASH_FONT, 294, 115, "888", 42, 0, TEXT);
    assert(!agrees(294 + 40, 100, 40, 24));
    /* Without a value: two dashes and no unit. */
    show(COOLANT_C, 92, 0, 0, 200, 100);
    int dashes = right_end(294, 62, 222, 76);
    assert(dashes > 294 && dashes < with_unit && inked(200, 62, 94, 76, 1) > 300);
    /* The limit state colors its background. */
    show(COOLANT_C, 92, 1, 1, 200, 100);
    assert(near(203, 65, RED) && near(512, 135, RED) && !inked(200, 62, INDICATOR_WIDTH, 2 * INDICATOR_HALF, 0));
    show(COOLANT_C, 92, 1, -1, 200, 100);
    assert(near(203, 65, BLUE) && near(512, 135, BLUE));
    /* Regeneration is on or off, not a number, and has no unit. */
    show(REGEN, 1, 1, 0, 200, 100);
    int on = right_end(294, 62, 222, 76);
    show(REGEN, 0, 1, 0, 200, 100);
    assert(on > dashes && right_end(294, 62, 222, 76) > on);
    /* The same anywhere. */
    static unsigned char first[76][316 * 4];
    show(EXHAUST_C, 328, 1, 0, 200, 100);
    for (int j = 0; j < 76; ++j) memcpy(first[j], pixels + ((62 + j) * 1280 + 200) * 4, sizeof first[j]);
    show(EXHAUST_C, 328, 1, 0, 700, 300);
    for (int j = 0; j < 76; ++j) assert(!memcmp(first[j], pixels + ((262 + j) * 1280 + 700) * 4, sizeof first[j]));
    assert(!inked(700, 262, INDICATOR_WIDTH, 2 * INDICATOR_HALF, 0));
}

static void pieces(void) {
    /* The controller knob: a bright rim from the top, a dark face, and nothing beyond the rim. */
    clear();
    knob(600, 240, 57, 46);
    assert(near(600, 186, 0xffffff) && near(600, 217, 0x5d6570) && near(600, 262, 0x050608));
    for (int j = 0; j < 480; ++j) for (int i = 0; i < 1280; ++i)
        if ((i - 600) * (i - 600) + (j - 240) * (j - 240) > 59 * 59) assert(!ink(i, j));
    /* A box with a border. */
    clear();
    boxed(100, 100, 200, 60, 0x07090d, 2, 0x4a5563);
    assert(near(100, 130, 0x4a5563) && near(300, 130, 0x4a5563) && near(200, 100, 0x4a5563) && near(200, 130, 0x07090d));
    assert(!inked(98, 98, 204, 64, 0));
    /* Two arrows that point apart. */
    clear();
    arrows(400, 500, 200, 10, 8, ORANGE);
    assert(near(405, 200, ORANGE) && near(495, 200, ORANGE) && !near(450, 200, ORANGE) && !inked(400, 192, 101, 17, 0));
    assert(inked(400, 192, 2, 17, 1) < inked(408, 192, 2, 17, 1));
}

int main(void) {
    assert((pixels = malloc(1280 * 480 * 4)) && (kept = malloc(1280 * 480 * 4)));
    steps(); faces(); values(); texts(); indicators(); pieces();
    puts("Components passed");
    return 0;
}
