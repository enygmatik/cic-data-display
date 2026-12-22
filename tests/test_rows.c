#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "readings.h"

extern const CicFwModuleV1 *cicfw_module_query(void);

int main(int argc, char **argv) {
    const CicFwModuleV1 *app = cicfw_module_query();
    CicFwHostV1 host = { .abi_major = CICFW_MODULE_ABI_MAJOR, .struct_size = sizeof host };
    char rows[MAIN_SENSOR_COUNT + 1][CICFW_ROW_MAX];
    void *state = NULL;
    const char *want[] = {
        "Exhaust: 328 °C", "Intake: 42 °C", "Boost: 0.84 bar", "Engine: 2450 RPM",
        "Battery: 13.8 V", "Gearbox: 78 °C",
        "Coolant: 92 °C", "Oil: 99 °C"
    };
    assert(display_temperature(-40, FAHRENHEIT) == -40);
    assert(display_temperature(-19, FAHRENHEIT) == -2);
    assert(display_temperature(0, FAHRENHEIT) == 32);
    assert(display_temperature(100, FAHRENHEIT) == 212);
    assert(display_temperature(92, CELSIUS) == 92);
    assert(demo_rows(rows, MAIN_SENSOR_COUNT, FAHRENHEIT) == MAIN_SENSOR_COUNT);
    assert(strcmp(rows[0], "Exhaust: 622 °F") == 0);
    assert(strcmp(rows[1], "Intake: 108 °F") == 0);
    assert(strcmp(rows[5], "Gearbox: 172 °F") == 0);
    assert(strcmp(rows[6], "Coolant: 198 °F") == 0);
    assert(strcmp(rows[7], "Oil: 210 °F") == 0);
    assert(app && app->abi_major == host.abi_major && app->struct_size == sizeof *app);
    assert(app->init(NULL, &state) != 0);
    host.abi_major++;
    assert(app->init(&host, &state) != 0);
    host.abi_major--;
    host.struct_size = 0;
    assert(app->init(&host, &state) != 0);
    host.struct_size = sizeof host;
    for (int pass = 0; pass < 2; ++pass) {
        assert(app->init(&host, &state) == 0);
        for (int limit = -1; limit <= MAIN_SENSOR_COUNT + 1; ++limit) {
            memset(rows, '!', sizeof rows);
            int n = app->rows(state, rows, limit);
            assert(n == (limit < 0 ? 0 : limit > MAIN_SENSOR_COUNT ? MAIN_SENSOR_COUNT : limit));
            for (int i = 0; i < n; ++i) assert(strcmp(rows[i], want[i]) == 0);
            assert(rows[n][0] == '!');
        }
        assert(app->select(state, 0) == CICFW_SEL_STAY);
        assert(app->event(state, 0, 0, NULL) == 0);
        app->shutdown(state);
    }
    if (argc == 2 && strcmp(argv[1], "--fahrenheit") == 0)
        demo_rows(rows, MAIN_SENSOR_COUNT, FAHRENHEIT);
    for (int i = 0; i < MAIN_SENSOR_COUNT; ++i) puts(rows[i]);
    return 0;
}
