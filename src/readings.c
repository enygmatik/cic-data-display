#include "readings.h"

/* Preformatted fixtures avoid locale, floating point and libc imports. */
static const char samples[][CICFW_ROW_MAX] = {
    "Engine: 2450 RPM",
    "Coolant: 92 °C",
    "Battery: 13.8 V"
};

int demo_rows(char rows[][CICFW_ROW_MAX], int max) {
    int i, j;
    if (!rows) return 0;
    for (i = 0; i < max && i < (int)(sizeof samples / sizeof samples[0]); ++i) {
        for (j = 0; j < CICFW_ROW_MAX - 1 && samples[i][j]; ++j)
            rows[i][j] = samples[i][j];
        rows[i][j] = 0;
    }
    return i;
}
