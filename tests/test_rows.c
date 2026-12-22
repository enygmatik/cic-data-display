#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "readings.h"

extern const CicFwModuleV1 *cicfw_module_query(void);

int main(void) {
    const CicFwModuleV1 *app = cicfw_module_query();
    CicFwHostV1 host = { .abi_major = CICFW_MODULE_ABI_MAJOR, .struct_size = sizeof host };
    char rows[4][CICFW_ROW_MAX];
    void *state = NULL;
    const char *want[] = {"Engine: 2450 RPM", "Coolant: 92 °C", "Battery: 13.8 V"};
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
        for (int limit = -1; limit <= 4; ++limit) {
            memset(rows, '!', sizeof rows);
            int n = app->rows(state, rows, limit);
            assert(n == (limit < 0 ? 0 : limit > 3 ? 3 : limit));
            for (int i = 0; i < n; ++i) assert(strcmp(rows[i], want[i]) == 0);
            assert(rows[n][0] == '!');
        }
        assert(app->select(state, 0) == CICFW_SEL_STAY);
        assert(app->event(state, 0, 0, NULL) == 0);
        app->shutdown(state);
    }
    for (int i = 0; i < 3; ++i) puts(rows[i]);
    return 0;
}
