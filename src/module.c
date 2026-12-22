#include "readings.h"

static int start(const CicFwHostV1 *host, void **state) {
    /* No verified CIC preference adapter yet. Use the demo default. */
    static enum TemperatureUnit instance = CELSIUS;
    if (!host || !state || host->abi_major != CICFW_MODULE_ABI_MAJOR ||
        host->struct_size < sizeof host->abi_major + sizeof host->struct_size)
        return -1;
    *state = &instance;
    return 0;
}

static void stop(void *state) { (void)state; }

static int rows(void *state, char out[][CICFW_ROW_MAX], int max) {
    if (!state) return 0;
    return demo_rows(out, max, *(const enum TemperatureUnit *)state);
}

static int press(void *state, int row) {
    (void)state;
    (void)row;
    return CICFW_SEL_STAY;
}

static int32_t event(void *state, uint32_t kind, uint32_t id, const void *parcel) {
    (void)state;
    (void)kind;
    (void)id;
    (void)parcel;
    return 0;
}

__attribute__((visibility("default")))
const CicFwModuleV1 *cicfw_module_query(void) {
    static const CicFwModuleV1 module = {
        .abi_major = CICFW_MODULE_ABI_MAJOR,
        .struct_size = sizeof(CicFwModuleV1),
        .init = start, .shutdown = stop, .rows = rows, .select = press, .event = event
    };
    return &module;
}
