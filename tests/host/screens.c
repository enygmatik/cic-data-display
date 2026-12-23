/* Host-only: saves screens drawn by the firmware renderer as PPM files.
 *   screens [--fahrenheit] DIR                 every screen, with test values
 *   screens [--fahrenheit] DIR CURRENT PEAKS   the last instant and maxima of a recording
 * Prints one "file<TAB>caption" line per screen. */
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
/* Turns in the open picker to a row and takes it. */
static void pick(int choice) {
    int list[UI_PICKER_ROWS], cursor, shows;
    for (int i = 0; i < UI_PICKER_ROWS && ui_picker(&ui, list, &cursor, &shows) && list[cursor] != choice; ++i) key(UI_TURN, 1);
    if (!ui_picker(&ui, list, &cursor, &shows) || list[cursor] != choice) {
        fprintf(stderr, "the sensor list has no row %d\n", choice);
        exit(1);
    }
    key(UI_PUSH, 0);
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
static void pages(const char *const captions[3]) {
    for (int i = 0; i < 3; ++i) { shot(captions[i]); key(UI_RIGHT, 0); }
}

int main(int argc, char **argv) {
    static const char *const live[] = {"Dash: Engine", "Dash: Performance", "Dash: Diagnostics"};
    static const char *const peaks[] = {"Session peaks: Engine", "Session peaks: Performance", "Session peaks: Diagnostics"};
    struct DashboardFrame frame;
    memset(&frame, 0, sizeof frame);
    if (argc > 1 && !strcmp(argv[1], "--fahrenheit")) { frame.unit = FAHRENHEIT; --argc; ++argv; }
    if (argc != 2 && argc != 4) return 2;
    folder = argv[1];
    ui.recorded = 1;
    ui_select(&ui, 0);
    if (argc == 4) {
        if (load(argv[3], &frame)) return 2;
        ui_sample(&ui, &frame);
        memset(frame.sensors, 0, sizeof frame.sensors);
        if (load(argv[2], &frame)) return 2;
        ui_sample(&ui, &frame);
        pages(live);
        key(UI_BACK, 0); ui_select(&ui, 1);
        pages(peaks);
        return 0;
    }
    test_frame(&frame);
    ui_sample(&ui, &frame);
    pages(live);
    key(UI_TURN, 3); shot("Dash: turning moves the frame");
    key(UI_PUSH, 0); shot("Dash: Push opens the sensors for the framed place");
    key(UI_TURN, 8); shot("Sensor list: the next eight rows");
    pick(OIL_C); key(UI_TURN, 1); key(UI_PUSH, 0); pick(UI_EMPTY);
    shot("Dash: Oil in Intake's place, and an emptied place");
    key(UI_TURN, -3); key(UI_PUSH, 0); shot("Dash: the dial has its own short list");
    pick(ENGINE_RPM); shot("Dash: the dial with Engine");
    key(UI_PUSH, 0); pick(UI_RESET);
    frame.sensors[EXHAUST_C].value = 612; frame.sensors[ENGINE_RPM].value = 4120;
    ui_sample(&ui, &frame);
    test_frame(&frame);
    ui_sample(&ui, &frame);
    key(UI_BACK, 0); ui_select(&ui, 1);
    pages(peaks);
    key(UI_PUSH, 0); shot("Session peaks: Push opens Options");
    key(UI_BACK, 0); key(UI_BACK, 0); ui_select(&ui, 2);
    ui_rows(&ui, rows, SENSOR_COUNT + 1); ui_select(&ui, COOLANT_C);        /* Alerts is a BMW list */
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
    ui.recorded = 0; ui.link = LINK_SEARCHING; ui.capabilities = 0;
    shot("No engine data yet: the reason is shown");
    ui.link = LINK_NO_ANSWER; shot("No engine data: the engine does not answer");
    return 0;
}
