#include "draw.h"
#include "values.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct Ui ui;
static char rows[SENSOR_COUNT + 1][CICFW_ROW_MAX];
static unsigned char pixels[1280 * 480 * 4], line[1280 * 3];
static const char *folder;
static int count;

static void shot(const char *caption) {
    char path[400];
    snprintf(path, sizeof path, "%s/%02d.ppm", folder, count);
    FILE *f = fopen(path, "wb");
    if (!f) exit(3);
    draw_ui(&ui, "21:23", pixels, 1280, 480);
    fputs("P6 1280 480 255\n", f);
    for (int y = 0; y < 480; ++y) {
        const unsigned char *p = pixels + y * 5120;
        for (int x = 0; x < 1280; ++x) for (int c = 0; c < 3; ++c) line[x * 3 + c] = p[x * 4 + 2 - c];
        if (fwrite(line, 1, sizeof line, f) != sizeof line) exit(3);
    }
    if (fclose(f)) exit(3);
    printf("%02d.ppm\t%s\n", count++, caption);
}
static void key(enum UiKey k, int steps) { ui_key(&ui, k, steps, 0); }
static void coolant(int value) {
    struct DashboardFrame f = ui.now;
    f.sensors[COOLANT_C].value = value;
    ui_sample(&ui, &f);
}
static int load(const char *path, struct DashboardFrame *f) {
    FILE *in = fopen(path, "r");
    int sensor, value, got = EOF;
    while (in && (got = fscanf(in, "%d %d", &sensor, &value)) == 2) {
        if (sensor < 0 || sensor >= SENSOR_COUNT || value < -100000 || value > 100000) return -1;
        f->sensors[sensor] = (struct Reading){value, 1, 0};
    }
    if (in) fclose(in);
    return in && got == EOF ? 0 : -1;
}
static const char *title(int page) {
    static const struct { int engine; const char *title; int count; signed char sensors[8]; } groups[] = {
#define G(engine, title, limit, ...) {ENGINE_##engine, title, sizeof((signed char[]){__VA_ARGS__}), {__VA_ARGS__}},
#include "groups.def"
#undef G
    };
    int shows[MAX_PLACES], engine = ui.engine ? ui.engine : ENGINE_DIESEL;
    ui_places(&ui, page, shows);
    for (unsigned g = 0; g < sizeof groups / sizeof *groups; ++g)
        for (int k = 0; groups[g].engine == engine && k < groups[g].count; ++k)
            if (groups[g].sensors[k] == shows[0]) return groups[g].title;
    return "";
}
static void pages(const char *what) {
    for (int i = 0, n = ui_pages(&ui); i < n; ++i) {
        char caption[80];
        snprintf(caption, sizeof caption, "%s: %s", what, title(i));
        shot(caption);
        key(UI_RIGHT, 0);
    }
}
static void begin(const struct DashboardFrame *frame) {
    memset(&ui, 0, sizeof ui);
    ui_identify(&ui, "DDE / D73N57B0 N57", 0x03ffffffu);
    ui_select(&ui, 0);
    ui_sample(&ui, frame);
}

int main(int argc, char **argv) {
    const char *engine = NULL;
    struct DashboardFrame frame;
    memset(&frame, 0, sizeof frame);
    if (argc > 1 && !strcmp(argv[1], "--fahrenheit")) { frame.unit = FAHRENHEIT; --argc; ++argv; }
    if (argc > 2 && !strcmp(argv[1], "--engine")) { engine = argv[2]; argc -= 2; argv += 2; }
    if (argc != 2 && argc != 4) return 2;
    folder = argv[1];
    if (argc == 4) {
        if (load(argv[3], &frame)) return 2;
        begin(&frame);
        if (engine) ui_identify(&ui, engine, ~0u);
        memset(frame.sensors, 0, sizeof frame.sensors);
        if (load(argv[2], &frame)) return 2;
        ui_sample(&ui, &frame);
        pages("Dash");
        key(UI_BACK, 0); ui_select(&ui, 1);
        pages("Session peaks");
        return 0;
    }
    test_frame(&frame);
    begin(&frame);
    pages("Dash");
    ui_identify(&ui, "DME / MSD80 N54", ~0u);
    pages("Petrol turbo");
    ui_identify(&ui, "DME / MSV70 N52", ~0u);
    pages("Naturally aspirated");
    unsigned few = sensor_inputs(ENGINE_RPM) | sensor_inputs(COOLANT_C) | sensor_inputs(INTAKE_C) | sensor_inputs(AIRFLOW);
    struct DashboardFrame partial = frame;
    for (int i = 0; i < SENSOR_COUNT; ++i) partial.sensors[i].valid = sensor_inputs(i) && !(sensor_inputs(i) & ~few);
    ui_identify(&ui, "DME / ME9N62 N62", few);
    ui_sample(&ui, &partial);
    pages("An engine with few sensors");
    begin(&frame);
    frame.sensors[EXHAUST_C].value = 612;
    ui_sample(&ui, &frame);
    test_frame(&frame);
    ui_sample(&ui, &frame);
    key(UI_BACK, 0); ui_select(&ui, 1);
    pages("Session peaks");
    key(UI_PUSH, 0); shot("Session peaks, Push: Options");
    key(UI_BACK, 0); key(UI_BACK, 0); ui_select(&ui, 2);
    ui_rows(&ui, rows, SENSOR_COUNT + 1); ui_select(&ui, 2);
    key(UI_PUSH, 0);                                                        /* maximum on */
    key(UI_TURN, 1); key(UI_PUSH, 0); key(UI_TURN, 1); key(UI_PUSH, 0);     /* minimum and alert on */
    key(UI_TURN, -2); key(UI_PUSH, 0); key(UI_TURN, -12); key(UI_PUSH, 0);  /* minimum 80 */
    key(UI_TURN, -2); key(UI_PUSH, 0); key(UI_TURN, 8);                     /* maximum 100 */
    shot("Alert setup: turn to change the maximum");
    key(UI_PUSH, 0); key(UI_TURN, 5); shot("Alert setup: Save");
    key(UI_PUSH, 0); ui_select(&ui, 0);
    coolant(72); shot("Below the minimum: blue, no message");
    coolant(101); shot("Above the maximum: a warning opens over any screen");
    key(UI_PUSH, 0); shot("After OK the reading stays red");
    ui_suspend(&ui);
    ui.engine = ENGINE_UNKNOWN; ui.link = LINK_SEARCHING; ui.capabilities = 0;
    shot("No engine data yet: the reason is shown");
    ui.link = LINK_NO_ANSWER; shot("No engine data: the engine does not answer");
    return 0;
}
