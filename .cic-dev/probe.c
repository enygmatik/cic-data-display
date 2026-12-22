/* Link-only ABI probe. Never package or load this module. */
#include <cicfw/module.h>
__attribute__((visibility("default")))
const CicFwModuleV1 *cicfw_module_query(void) {
    static const CicFwModuleV1 probe = {
        .abi_major = CICFW_MODULE_ABI_MAJOR, .struct_size = sizeof(CicFwModuleV1)
    };
    return &probe;
}
