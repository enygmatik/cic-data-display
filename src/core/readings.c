#include "core/readings.h"

int display_temperature(int celsius, enum TemperatureUnit unit) {
    if (unit != FAHRENHEIT) return celsius;
    int scaled = 9 * celsius + 160;
    return (scaled + (scaled < 0 ? -2 : 2)) / 5;
}

const struct Signal signals[SENSOR_COUNT] = {
#define S(symbol, ...) [symbol] = {__VA_ARGS__},
#include "core/signals.def"
#undef S
};

int append_text(char *row, int pos, const char *text) {
    while (*text && pos < ROW_MAX - 1) row[pos++] = *text++;
    row[pos] = 0;
    return pos;
}

int append_number(char *row, int pos, int number, int decimals) {
    char digits[14];
    int i = sizeof digits - 1;
    unsigned value = number < 0 ? 0u - (unsigned)number : (unsigned)number;
    digits[i] = 0;
    for (int place = 0; place < decimals; ++place) {
        digits[--i] = '0' + value % 10;
        value /= 10;
    }
    if (decimals) digits[--i] = '.';
    do {
        digits[--i] = '0' + value % 10;
        value /= 10;
    } while (value);
    if (number < 0) digits[--i] = '-';
    return append_text(row, pos, digits + i);
}

static int is_temperature(int i) { return signals[i].unit[0] == '\xc2' && signals[i].unit[2] == 'C'; }

int append_reading(char *row, int pos, int i, struct Reading r, enum TemperatureUnit unit) {
    const struct Signal *s = &signals[i];
    const char *suffix = s->unit;
    if (!r.valid) return append_text(row, pos, "--");
    if (i == REGEN) return append_text(row, pos, r.value ? "ON" : "OFF");
    if (unit == FAHRENHEIT && is_temperature(i)) {
        r.value = display_temperature(r.value, unit);
        suffix = "°F";
    }
    pos = append_number(row, pos, r.value, s->decimals);
    return *suffix ? append_text(row, append_text(row, pos, " "), suffix) : pos;
}

int sensor_scale(int i) { return signals[i].decimals == 2 ? 100 : signals[i].decimals ? 10 : 1; }

int round_step(long long range, int parts) {
    long long step = 1;
    for (int turn = 0; step * parts < range; ++turn) step = turn % 3 == 1 ? step / 2 * 5 : step * 2;
    return (int)step;
}

unsigned sensor_inputs(int i) {
    if (i == BOOST_CENTIBAR) return 1u << signals[MANIFOLD].id | 1u << signals[ATMOSPHERE].id;
    unsigned id = signals[i].id;
    return id < 32 ? 1u << id : 0;
}
