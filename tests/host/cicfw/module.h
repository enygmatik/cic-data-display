/* Minimal host test double of the CFW module ABI, same member order as the SDK.
 * Never include this directory in a target build. */
#ifndef HOST_TEST
#error "Use the official CFW SDK for SH4"
#endif
#ifndef HOST_MODULE_H
#define HOST_MODULE_H
#include <stdint.h>
#define CICFW_MODULE_ABI_MAJOR 1u
#define CICFW_ROW_MAX 64
#define CICFW_SEL_STAY 0
#define CICFW_MOD_EV_ACTION 1u
#define CICFW_MOD_EV_DATA_UPDATE 2u
#define CICFW_MOD_EV_FOCUS 3u
#define CICFW_MOD_EV_KEY 4u
#define CICFW_MOD_EV_VISIBILITY 5u
#define CICFW_HOST_CAP_KEY 1u
#define CICFW_HOST_CAP_VISIBILITY 2u
#define CICFW_KEY_BACK 2u
#define CICFW_KEY_PUSH 8u
#define CICFW_KEY_UP 9u
#define CICFW_KEY_LEFT 11u
#define CICFW_KEY_RIGHT 12u
#define CICFW_KEY_CW 13u
#define CICFW_KEY_CCW 14u
typedef struct { uint32_t struct_size, key, steps, pressed; } CicFwKeyEventV1;
#define CICFW_HOST_CAP_HMI_SCREEN 8u
#define CICFW_HOST_CAP_HMI_POPUP 32u
#define CICFW_HMI_POPUP_YES 122u
#define CICFW_HMI_POPUP_NO 123u
typedef struct { uint32_t struct_size; const char *title, *label; } CicFwHmiScreenV1;
typedef struct { uint32_t struct_size; const char *title, *text, *yes, *no; } CicFwHmiPopupV1;
typedef struct {
    uint32_t abi_major, struct_size;
    void *ctx;
    void (*refresh)(void *);
    void (*enter_fullscreen)(void *);
    void (*leave_fullscreen)(void *);
    void (*set_message)(void *, const char *);
    void (*log)(void *, const char *);
    int (*parcel_bytes)(void *, const void *, unsigned char *, unsigned);
    const char *dir;
    void *native_app;
    uint32_t capabilities;
    const char *gfx_library;
    void (*request_leave_fullscreen)(void *);
    const char *data_dir;
    int (*spawn_logged)(void *, const char *, char *const []);
    int (*hmi_page)(void *, const void *);
    int (*hmi_screen)(void *, const CicFwHmiScreenV1 *);
    int (*hmi_options)(void *, const void *);
    int (*hmi_popup)(void *, const CicFwHmiPopupV1 *);
} CicFwHostV1;
typedef struct {
    uint32_t abi_major, struct_size;
    int (*init)(const CicFwHostV1 *, void **);
    void (*shutdown)(void *);
    int (*rows)(void *, char (*)[CICFW_ROW_MAX], int);
    int (*select)(void *, int);
    int32_t (*event)(void *, uint32_t, uint32_t, const void *);
} CicFwModuleV1;
#define CICFW_DATA_UNITS (1u << 9)
typedef struct { CicFwModuleV1 base; uint32_t data_mask; } CicFwDataModuleV1;
#endif
