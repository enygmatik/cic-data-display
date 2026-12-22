#include "readings.h"

/* One unit preference per frame. All temperature inputs are whole degrees C. */
int display_temperature(int celsius, enum TemperatureUnit unit) {
    if (unit != FAHRENHEIT) return celsius;
    int scaled = 9 * celsius + 160;
    return (scaled + (scaled < 0 ? -2 : 2)) / 5;
}

struct Sample {
    const char *text;
    int celsius;
    int is_temperature;
};

static const struct Sample main_dashboard[] = {
    {"Exhaust: ", 328, 1},
    {"Intake: ", 42, 1},
    {"Boost: 0.84 bar", 0, 0},
    {"Engine: 2450 RPM", 0, 0},
    {"Battery: 13.8 V", 0, 0},
    {"Gearbox: ", 78, 1},
    {"Coolant: ", 92, 1},
    {"Oil: ", 99, 1}
};

static int append(char *row, int pos, const char *text) {
    while (*text && pos < CICFW_ROW_MAX - 1) row[pos++] = *text++;
    row[pos] = 0;
    return pos;
}

static void append_temperature(char *row, int pos, int degrees, enum TemperatureUnit unit) {
    char digits[12];
    int i = sizeof digits - 1;
    unsigned value = degrees < 0 ? 0u - (unsigned)degrees : (unsigned)degrees;
    digits[i] = 0;
    do {
        digits[--i] = '0' + value % 10;
        value /= 10;
    } while (value);
    if (degrees < 0) digits[--i] = '-';
    pos = append(row, pos, digits + i);
    append(row, pos, unit == FAHRENHEIT ? " °F" : " °C");
}

int demo_rows(char rows[][CICFW_ROW_MAX], int max, enum TemperatureUnit unit) {
    int i;
    if (!rows) return 0;
    for (i = 0; i < max && i < (int)(sizeof main_dashboard / sizeof *main_dashboard); ++i) {
        const struct Sample *sample = &main_dashboard[i];
        int pos = append(rows[i], 0, sample->text);
        if (sample->is_temperature)
            append_temperature(rows[i], pos, display_temperature(sample->celsius, unit), unit);
    }
    return i;
}
