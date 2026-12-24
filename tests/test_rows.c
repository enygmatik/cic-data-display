#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "values.h"

int main(void) {
    char row[CICFW_ROW_MAX];
    const char *want[] = {
        "Exhaust: 328 °C", "Intake: 42 °C", "Boost: 0.84 bar", "Coolant: 92 °C", "Oil: 99 °C"
    };
    assert(display_temperature(-40, FAHRENHEIT) == -40);
    assert(display_temperature(-19, FAHRENHEIT) == -2);
    assert(display_temperature(0, FAHRENHEIT) == 32);
    assert(display_temperature(100, FAHRENHEIT) == 212);
    assert(display_temperature(92, CELSIUS) == 92);
    const char *fahrenheit[] = {
        "Exhaust: 622 °F", "Intake: 108 °F", "Boost: 0.84 bar", "Coolant: 198 °F", "Oil: 210 °F"
    };
    struct DashboardFrame frame;
    test_frame(&frame);
    for (unsigned i = 0; i < sizeof want / sizeof *want; ++i) {
        format_sensor(row, i, frame.sensors[i], CELSIUS);
        assert(!strcmp(row, want[i]));
        format_sensor(row, i, frame.sensors[i], FAHRENHEIT);
        assert(!strcmp(row, fahrenheit[i]));
    }
    format_sensor(row, BOOST_CENTIBAR, (struct Reading){-5, 1, 0}, CELSIUS);
    assert(!strcmp(row, "Boost: -0.05 bar"));
    format_sensor(row, REGEN, (struct Reading){1, 1, 0}, CELSIUS);
    assert(!strcmp(row, "Regeneration: ON"));
    format_sensor(row, OIL_C, (struct Reading){0, 0, 0}, FAHRENHEIT);
    assert(!strcmp(row, "Oil: --"));
    int end = 0;
    for (int i = 0; i < 20; ++i) end = append_text(row, end, "long ");
    assert(end == CICFW_ROW_MAX - 1 && !row[end]);
    puts("Formatting passed");
    return 0;
}
