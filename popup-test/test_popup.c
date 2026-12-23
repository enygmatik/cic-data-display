/* The popup test against stand-ins for the two BMW functions it looks up. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <cicfw/module.h>

extern const CicFwModuleV1 *cicfw_module_query(void);
static int app, shown, refuse;
static unsigned fired, delay;
static void *job;
void _ZN3bmw9PluginApp12triggerEventEj(void *a, unsigned id) { assert(a == &app); fired = id; }
void _ZN3bmw9PluginApp4postEPNS_8RunnableEj(void *a, void *r, unsigned ms) { assert(a == &app); job = r; delay = ms; }
static void run(void) { (*(void (***)(void *))job)[2](job); }
static void log_line(void *ctx, const char *text) { (void)ctx; puts(text); }
static int popup(void *ctx, const CicFwHmiPopupV1 *p) {
    (void)ctx;
    assert(p->struct_size == sizeof *p && p->title && p->text && p->yes);
    if (!refuse) ++shown;
    return refuse ? -1 : 0;
}

int main(void) {
    const CicFwModuleV1 *m = cicfw_module_query();
    CicFwHostV1 h = {.abi_major = 1, .struct_size = 8, .log = log_line, .hmi_popup = popup, .native_app = &app,
                     .capabilities = CICFW_HOST_CAP_HMI_POPUP};
    char list[4][CICFW_ROW_MAX];
    void *self;
    assert(m->init(&h, &self));
    h.struct_size = sizeof h;
    assert(!m->init(&h, &self) && m->rows(self, list, 4) == 2);
    m->select(self, 1); assert(!job);                       /* no texts yet */
    refuse = 1; m->select(self, 0); m->select(self, 1); assert(!shown && !job);
    refuse = 0; m->select(self, 0); assert(shown == 1);
    m->select(self, 1); assert(job && delay == 30000 && !fired);
    m->rows(self, list, 4); assert(strstr(list[1], "coming"));
    m->select(self, 0); assert(shown == 1);                 /* nothing else while waiting */
    run(); assert(fired == 62);
    fired = 0; run(); assert(!fired);
    m->select(self, 1); m->shutdown(self); run(); assert(!fired);
    puts("Popup test passed");
    return 0;
}
