#include <stdio.h>
#include <string.h>
#include "values.h"

int main(int argc, char **argv) {
    struct DashboardFrame frame = {0};
    char rows[SENSOR_COUNT][CICFW_ROW_MAX];
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--fahrenheit")) frame.unit = FAHRENHEIT;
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
    for (int i = 0; i < SENSOR_COUNT; ++i) format_sensor(rows[i], i, frame.sensors[i], frame.unit);
    for (int i = 0; i < SENSOR_COUNT; ++i) puts(rows[i]);
    return 0;
}
