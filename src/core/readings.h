#ifndef CIC_READINGS_H
#define CIC_READINGS_H
#include <stdint.h>

enum TemperatureUnit { CELSIUS, FAHRENHEIT };
enum { MAX_DASHBOARDS = 3 };
/* A row of text with its terminator. The CFW adapter checks that CFW gives a row the same length. */
enum { ROW_MAX = 64 };
enum Sensor {
#define S(symbol, ...) symbol,
#include "core/signals.def"
#undef S
    SENSOR_COUNT
};
struct Signal {
    const char *name;
    int id;
    const char *unit;
    int decimals, min, max;
    unsigned lifetime;
};
enum Link { LINK_OK, LINK_SEARCHING, LINK_NO_SERVICE, LINK_NO_ANSWER, LINK_LOST, LINK_UNSUPPORTED, LINK_STOPPED };
extern const struct Signal signals[SENSOR_COUNT];
struct Reading {
    int value;
    int valid;
    uint32_t stamp;
};
struct DashboardFrame {
    struct Reading sensors[SENSOR_COUNT];
    enum TemperatureUnit unit;
};

unsigned sensor_inputs(int sensor);
int sensor_scale(int sensor);
int round_step(long long range, int parts);
int append_text(char *row, int pos, const char *text);
int append_number(char *row, int pos, int number, int decimals);
int append_reading(char *row, int pos, int sensor, struct Reading, enum TemperatureUnit);
int display_temperature(int celsius, enum TemperatureUnit unit);
#endif
