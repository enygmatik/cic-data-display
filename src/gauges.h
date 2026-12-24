/* The dials of this app: which sensors have one, and the scale each shows. See dials.def */
#ifndef CIC_GAUGES_H
#define CIC_GAUGES_H
#include "ui.h"
int has_dial(int sensor);
/* The dial of a sensor with its current reading and limit state. x, y and size as for a dial in
 * widgets.h. Draws nothing for a sensor without a dial. */
void sensor_dial(const struct Ui *, int sensor, float x, float y, float size);
#endif
