#ifndef CIC_TELEMETRY_H
#define CIC_TELEMETRY_H

#include "readings.h"
#include <stddef.h>

struct Measurement {
    double value;
    uint32_t stamp;
    int valid;
};

struct Telemetry {
    struct Measurement data[32];
    unsigned capabilities;
    int identified;
    enum Link link;
    char identity[192];
};

#define ENGINE_INPUTS 0x121fu  /* RPM, coolant, oil, MAP, ambient, IAT, EGT */
int telemetry_receive(struct Telemetry *t, const char *packet, size_t size, uint32_t now);
void telemetry_frame(const struct Telemetry *t, uint32_t now, struct DashboardFrame *frame);
#endif
