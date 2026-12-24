#ifndef CIC_READINGS_H
#define CIC_READINGS_H
#include <cicfw/module.h>

enum TemperatureUnit { CELSIUS, FAHRENHEIT };
enum { MAX_DASHBOARDS = 3 };
enum Sensor {
#define S(symbol, ...) symbol,
#include "signals.def"
#undef S
    SENSOR_COUNT, MAIN_SENSOR_COUNT = TORQUE_NM
};
struct Signal {
    const char *name;
    int id;
    const char *unit;
    int decimals, min, max;
    unsigned lifetime;
};
/* Why there are no engine readings. LINK_OK when they can be expected. */
enum Link { LINK_OK, LINK_SEARCHING, LINK_NO_SERVICE, LINK_NO_ANSWER, LINK_LOST, LINK_UNSUPPORTED, LINK_STOPPED };
extern const struct Signal signals[SENSOR_COUNT];
/* A zero-initialized frame has no readings. Zero itself is a valid value. */
struct Reading {
    int value;
    int valid;
    uint32_t stamp;     /* acquisition time, oldest input for derived values */
};
struct DashboardFrame {
    struct Reading sensors[SENSOR_COUNT];
    enum TemperatureUnit unit;
};

unsigned sensor_inputs(int sensor);  /* collector signals a sensor is derived from */
/* Bounded row building. Both return the new length. */
int append_text(char *row, int pos, const char *text);
int append_number(char *row, int pos, int number, int decimals);   /* fixed point */
int append_reading(char *row, int pos, int sensor, struct Reading, enum TemperatureUnit);
void format_sensor(char *, int, struct Reading, enum TemperatureUnit);
int display_temperature(int celsius, enum TemperatureUnit unit);
#endif
