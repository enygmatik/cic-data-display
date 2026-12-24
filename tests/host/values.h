#ifndef TEST_VALUES_H
#define TEST_VALUES_H
#include "readings.h"

static inline void test_frame(struct DashboardFrame *frame) {
    static const int values[SENSOR_COUNT] = {
        [EXHAUST_C] = 328,
        [INTAKE_C] = 42,
        [BOOST_CENTIBAR] = 84,
        [ENGINE_RPM] = 2450,
        [COOLANT_C] = 92,
        [OIL_C] = 99,
        [TORQUE_NM] = 360,
        [POWER_KW] = 924,
        [PEDAL] = 57,
        [AIRFLOW] = 768,
        [INJECTION] = 423,
        [MANIFOLD] = 1840,
        [TARGET_MAP] = 1900,
        [ATMOSPHERE] = 1000,
        [RAIL_BAR] = 1210,
        [TARGET_RAIL] = 1250,
        [DPF_C] = 316,
        [DPF_DROP] = 183,
        [SOOT] = 123,
        [ASH] = 346,
        [REGEN] = 0,
        [SINCE_REGEN] = 243,
        [CORR1] = 14,
        [CORR2] = -32,
        [CORR3] = 6,
        [CORR4] = 23,
        [CORR5] = -20,
        [CORR6] = 9,
        [ADVANCE] = 145,
        [LAMBDA1] = 101,
        [LAMBDA2] = 99,
        [THROTTLE] = 46,
        [WASTEGATE] = 32,
        [LOW_FUEL] = 524,
    };
    for (int i = 0; i < SENSOR_COUNT; ++i) frame->sensors[i] = (struct Reading){values[i], 1, 0};
}

static inline void format_sensor(char *row, int i, struct Reading r, enum TemperatureUnit unit) {
    append_reading(row, append_text(row, append_text(row, 0, signals[i].name), ": "), i, r, unit);
}
#endif
