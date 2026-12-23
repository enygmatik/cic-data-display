/* Units, precision and row bounds of the shared formatter. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "readings.h"
#include "values.h"

int main(void) {
    char row[CICFW_ROW_MAX];
    const char *want[] = {
        "Exhaust: 328 °C", "Intake: 42 °C", "Boost: 0.84 bar", "Engine: 2450 RPM",
        "Battery: 13.8 V", "Gearbox: 78 °C", "Coolant: 92 °C", "Oil: 99 °C"
    };
    assert(display_temperature(-40, FAHRENHEIT) == -40);
    assert(display_temperature(-19, FAHRENHEIT) == -2);
    assert(display_temperature(0, FAHRENHEIT) == 32);
    assert(display_temperature(100, FAHRENHEIT) == 212);
    assert(display_temperature(92, CELSIUS) == 92);
    const char *fahrenheit[] = {
        "Exhaust: 622 °F", "Intake: 108 °F", "Boost: 0.84 bar", "Engine: 2450 RPM",
        "Battery: 13.8 V", "Gearbox: 172 °F", "Coolant: 198 °F", "Oil: 210 °F"
    };
    struct DashboardFrame frame;
    test_frame(&frame);
    for (int i = 0; i < MAIN_SENSOR_COUNT; ++i) {
        format_sensor(row, i, frame.sensors[i], CELSIUS);
        assert(!strcmp(row, want[i]));
        format_sensor(row, i, frame.sensors[i], FAHRENHEIT);
        assert(!strcmp(row, fahrenheit[i]));
    }
    format_sensor(row, CORR1, (struct Reading){-5, 1, 0}, CELSIUS);
    assert(!strcmp(row, "Cylinder 1: -0.05 mg/cyc"));
    format_sensor(row, OIL_C, (struct Reading){0, 0, 0}, FAHRENHEIT);
    assert(!strcmp(row, "Oil: --"));
    int end = 0;
    for (int i = 0; i < 20; ++i) end = append_text(row, end, "long ");
    assert(end == CICFW_ROW_MAX - 1 && !row[end]);
    puts("Formatting passed");
    return 0;
}
