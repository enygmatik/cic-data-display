/* Minimal host test double of the CFW graphics provider ABI. */
#ifndef HOST_TEST
#error "Use the official CFW SDK for SH4"
#endif
#include <stddef.h>
#include <stdint.h>
#define CICFW_GFX_ABI_MAJOR 1u
#define CICFW_GFX_QUERY_SYMBOL "cicfw_gfx_query"
typedef struct CicFwGfxV1 {
    uint32_t abi_major, struct_size;
    int (*open)(void **, int *, int *);
    int (*present)(void *, const unsigned char *, unsigned);
    int (*close)(void *);
    int (*restore)(void);
    int (*present_rect)(void *, const unsigned char *, unsigned, int, int, int, int);
} CicFwGfxV1;
#define CICFW_GFX_BASE_SIZE offsetof(CicFwGfxV1, present_rect)
#define CICFW_GFX_RECT_SIZE sizeof(CicFwGfxV1)
typedef const CicFwGfxV1 *(*CicFwGfxQueryFn)(void);
