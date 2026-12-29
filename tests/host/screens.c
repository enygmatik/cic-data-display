/* Prints the lists of the app as text, with test values or those of a recorded session. */
#include "values.h"
#include "core/ui.h"
#include <stdio.h>
#include <string.h>

static struct Ui ui;
static char rows[32][ROW_MAX];
static int count;

static void render(void) { count = ui_rows(&ui, rows, 31); }
static void show(const char *what) {
    char title[ROW_MAX] = "Menu";
    if (ui_list(&ui)) ui_title(&ui, title);
    render();
    printf("%s, %s:\n", title, what);
    for (int i = 0; i < count; ++i) printf("  %s\n", rows[i]);
}
/* Pushes the row that starts with this text. */
static void push(const char *text) {
    render();
    for (int i = 0; i < count; ++i) if (!strncmp(rows[i], text, strlen(text))) { ui_select(&ui, i, 0); return; }
    fprintf(stderr, "no row \"%s\"\n", text);
}
static void open_list(const char *name) { ui_home(&ui); push(name); }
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
static void begin(const struct DashboardFrame *frame, const char *engine, unsigned capabilities) {
    memset(&ui, 0, sizeof ui);
    ui_identify(&ui, engine, capabilities);
    ui_sample(&ui, frame);
    open_list("Monitoring");
}

int main(int argc, char **argv) {
    const char *engine = NULL;
    struct DashboardFrame frame;
    memset(&frame, 0, sizeof frame);
    if (argc > 1 && !strcmp(argv[1], "--fahrenheit")) { frame.unit = FAHRENHEIT; --argc; ++argv; }
    if (argc > 2 && !strcmp(argv[1], "--engine")) { engine = argv[2]; argc -= 2; argv += 2; }
    if (argc != 1 && argc != 3) return 2;
    if (argc == 3) {
        if (load(argv[2], &frame)) return 2;
        begin(&frame, engine ? engine : "DDE", ~0u);
        memset(frame.sensors, 0, sizeof frame.sensors);
        if (load(argv[1], &frame)) return 2;
        ui_sample(&ui, &frame);
        show(engine ? engine : "recorded");
        open_list("Session peaks");
        show(engine ? engine : "recorded");
        return 0;
    }
    test_frame(&frame);
    begin(&frame, "DDE / D73N57B0 N57", 0x03ffffffu);
    show("diesel");
    begin(&frame, "DME / MSD80 N54", ~0u);
    show("petrol turbo");
    begin(&frame, "DME / MSV70 N52", ~0u);
    show("petrol without turbo");
    unsigned few = sensor_inputs(COOLANT_C) | sensor_inputs(INTAKE_C) | sensor_inputs(AIRFLOW);
    struct DashboardFrame partial = frame;
    for (int i = 0; i < SENSOR_COUNT; ++i) partial.sensors[i].valid = sensor_inputs(i) && !(sensor_inputs(i) & ~few);
    begin(&partial, "DME / ME9N62 N62", few);
    show("an engine with few sensors");
    begin(&frame, "DDE / D73N57B0 N57", 0x03ffffffu);
    frame.sensors[EXHAUST_C].value = 612;
    ui_sample(&ui, &frame);
    test_frame(&frame);
    ui_sample(&ui, &frame);
    open_list("Session peaks"); show("after a drive");
    open_list("Alerts"); show("no limits");
    push("Coolant"); show("no limits");
    push("Maximum"); show("around the reading");
    push(frame.unit == FAHRENHEIT ? "212 " : "100 "); show("maximum chosen");
    push("Minimum"); push(frame.unit == FAHRENHEIT ? "176 " : "80 "); show("all set");
    push("Back"); show("limits set");
    open_list("Monitoring");
    coolant(72); show("below the minimum");
    coolant(101); show("above the maximum");
    ui_home(&ui); show("above the maximum");
    push("!"); show("after confirming the warning");
    open_list("Monitoring"); show("after confirming the warning");
    ui_suspend(&ui);
    ui.engine = ENGINE_UNKNOWN; ui.link = LINK_NO_ANSWER; ui.capabilities = 0;
    show("the engine does not answer");
    open_list("Settings"); show("reading");
    push("Service mode"); show("service mode");
    return 0;
}
