#include "gauges.h"
#include "widgets.h"

static const struct Scale { int sensor, min, max; } scales[] = {
#define D(sensor, min, max) {sensor, min, max},
#include "dials.def"
#undef D
};

static const struct Scale *scale_of(int sensor) {
    for (unsigned i = 0; i < sizeof scales / sizeof *scales; ++i) if (scales[i].sensor == sensor) return &scales[i];
    return 0;
}

int has_dial(int sensor) { return scale_of(sensor) != 0; }

void sensor_dial(const struct Ui *ui, int sensor, float x, float y, float size) {
    const struct Scale *scale = scale_of(sensor);
    const struct Signal *s = &signals[sensor];
    struct Reading r = ui->now.sensors[sensor];
    if (!scale) return;
    struct Dial d = {s->name, r.value, r.valid, scale->min, scale->max, {s->decimals, s->unit}, ui_level(ui, sensor), x, y, size};
    dial(&d);
}
