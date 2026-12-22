#ifndef CIC_READINGS_H
#define CIC_READINGS_H
#include <cicfw/module.h>

enum TemperatureUnit { CELSIUS, FAHRENHEIT };
enum { MAX_DASHBOARDS = 3, MAIN_SENSOR_COUNT = 8 };

int display_temperature(int celsius, enum TemperatureUnit unit);
int demo_rows(char rows[][CICFW_ROW_MAX], int max, enum TemperatureUnit unit);
#endif
