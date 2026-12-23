#ifndef CIC_TELEMETRY_H
#define CIC_TELEMETRY_H

#include "readings.h"
#include <stddef.h>

/* Signals from one local collector session. No ECU addressing in display code. */
struct Measurement {
    double value;
    uint32_t stamp;
    int valid;
};

struct Telemetry {
    struct Measurement data[32];
    struct Measurement turning, power;  /* previous RPM, and kW at the time of a torque reading */
    unsigned capabilities, epoch;
    int identified;
    enum Link link;
    char identity[192];
};

#define ENGINE_INPUTS 0x121fu  /* RPM, coolant, oil, MAP, ambient, IAT, EGT */
int telemetry_receive(struct Telemetry *t, const char *packet, size_t size, uint32_t now);
void telemetry_frame(const struct Telemetry *t, uint32_t now, enum TemperatureUnit unit,
                     struct DashboardFrame *frame);
#endif
