/* Host-only bridge for normalized log snapshots. No vehicle I/O. */
#include <stdio.h>
#include <string.h>
#include "readings.h"

int main(int argc, char **argv) {
    struct DashboardFrame frame = {0};
    char rows[SENSOR_COUNT][CICFW_ROW_MAX];
    int all = 0;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--fahrenheit")) frame.unit = FAHRENHEIT;
        else if (!strcmp(argv[i], "--all")) all = 1;
        else return 2;
    }
    int sensor, value;
    int result;
    while ((result = scanf("%d %d", &sensor, &value)) == 2) {
        if (sensor < 0 || sensor >= SENSOR_COUNT || value < -100000 || value > 100000)
            return 2;
        frame.sensors[sensor] = (struct Reading){value, 1, 0};
    }
    if (result != EOF) return 2;
    int count = all ? SENSOR_COUNT : MAIN_SENSOR_COUNT;
    for (int i = 0; i < count; ++i) format_sensor(rows[i], i, frame.sensors[i], frame.unit);
    for (int i = 0; i < count; ++i) puts(rows[i]);
    return 0;
}
