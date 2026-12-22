/* Minimal host test double. Never include this directory in a target build. */
#ifndef HOST_TEST
#error "Use the official CFW SDK for SH4"
#endif
#include <stdint.h>
#define CICFW_MODULE_ABI_MAJOR 1u
#define CICFW_ROW_MAX 64
#define CICFW_SEL_STAY 0
typedef struct { uint32_t abi_major, struct_size; } CicFwHostV1;
typedef struct {
    uint32_t abi_major, struct_size;
    int (*init)(const CicFwHostV1 *, void **);
    void (*shutdown)(void *);
    int (*rows)(void *, char (*)[CICFW_ROW_MAX], int);
    int (*select)(void *, int);
    int32_t (*event)(void *, uint32_t, uint32_t, const void *);
} CicFwModuleV1;
