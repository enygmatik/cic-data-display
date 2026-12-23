/* Bench test, not part of the app: does a BMW popup appear over another CIC screen?
 * CFW 0.9.2 only opens its popup right after a press in the module, so this goes around it.
 * It reuses CFW's popup (event 62 in CFW.xml) and the way CFW schedules work on the HMI
 * thread (runtime/cic_hmi.c). Never copy this into the app. */
#include <cicfw/module.h>
#include <dlfcn.h>
#include <stddef.h>
#include <string.h>

enum { DELAY_MS = 30000, POPUP_EVENT = 62 };
#define TRIGGER "_ZN3bmw9PluginApp12triggerEventEj"
#define POST "_ZN3bmw9PluginApp4postEPNS_8RunnableEj"

static struct {
    const CicFwHostV1 *host;
    void *app;                          /* our own BMW entry */
    void (*trigger)(void *, unsigned);
    void (*post)(void *, void *, unsigned);
    int filled, waiting;                /* the popup has its texts, a popup is due */
} test;

static void note(const char *text) { test.host->log(test.host->ctx, text); }

/* A bmw::Runnable as CFW builds it: {vtable}, vtable = offset, type, two destructors, run. */
static void nothing(void *self) { (void)self; }
static void fire(void *self) {
    (void)self;
    if (!test.waiting) return;
    test.waiting = 0;
    note("popup test: opening from the background");
    test.trigger(test.app, POPUP_EVENT);
    note("popup test: requested");
}
static void (*const vtable[5])(void *) = {0, 0, nothing, nothing, fire};
static const void *runnable[1];

static int start(const CicFwHostV1 *h, void **state) {
    if (!h || !state || h->abi_major != CICFW_MODULE_ABI_MAJOR ||
        h->struct_size < offsetof(CicFwHostV1, hmi_popup) + sizeof h->hmi_popup || !h->log || !h->hmi_popup) return -1;
    void *self = dlopen(NULL, RTLD_NOW);
    if (!self) return -1;
    memset(&test, 0, sizeof test);
    test.host = h;
    *(void **)&test.trigger = dlsym(self, TRIGGER);
    *(void **)&test.post = dlsym(self, POST);
    runnable[0] = &vtable[2];
    *state = &test;
    return 0;
}

static void stop(void *state) { (void)state; test.waiting = 0; }

static void row(char *out, const char *text) { strncpy(out, text, CICFW_ROW_MAX - 1); out[CICFW_ROW_MAX - 1] = 0; }

static int rows(void *state, char out[][CICFW_ROW_MAX], int max) {
    (void)state;
    if (max < 2) return 0;
    row(out[0], "1. Show the popup here");
    row(out[1], !test.trigger || !test.post ? "2. Not possible on this CIC" :
                !test.filled ? "2. First do step 1" :
                test.waiting ? "2. Popup coming. Open navigation now" : "2. Show it in 30 seconds");
    return 2;
}

static int press(void *state, int n) {
    const CicFwHostV1 *h = test.host;
    (void)state;
    if (n == 0 && !test.waiting) {
        CicFwHmiPopupV1 popup = {sizeof popup, "Popup test", "Test alert. Which screen is behind this?", "OK", NULL};
        test.filled = (h->capabilities & CICFW_HOST_CAP_HMI_POPUP) && !h->hmi_popup(h->ctx, &popup);
        note(test.filled ? "popup test: shown by CFW" : "popup test: CFW refused");
    } else if (n == 1 && test.filled && !test.waiting && test.trigger && test.post && h->native_app) {
        test.app = h->native_app;
        test.waiting = 1;
        note("popup test: due in 30 seconds");
        test.post(test.app, runnable, DELAY_MS);
    }
    return CICFW_SEL_STAY;
}

static int32_t event(void *state, uint32_t kind, uint32_t id, const void *parcel) {
    (void)state; (void)parcel;
    if (kind != CICFW_MOD_EV_ACTION) return 0;
    if (id == CICFW_HMI_POPUP_YES) note("popup test: OK");
    else if (id == CICFW_HMI_POPUP_NO) note("popup test: dismissed");
    else return 0;
    return 1;
}

__attribute__((visibility("default")))
const CicFwModuleV1 *cicfw_module_query(void) {
    static const CicFwModuleV1 module = {
        CICFW_MODULE_ABI_MAJOR, sizeof(CicFwModuleV1), start, stop, rows, press, event
    };
    return &module;
}
