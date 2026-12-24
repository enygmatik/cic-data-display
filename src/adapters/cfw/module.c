/* Alerts, Settings and the service question are CFW's BMW screens (0.9.1). They only open from a
 * press or an answer, and CFW shows nothing drawn while its list screen is open. */
#include "adapters/cfw/app.h"
#include "adapters/os/os.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { NEEDED = CICFW_HOST_CAP_KEY | CICFW_HOST_CAP_VISIBILITY };
enum { UNITS_MODEL = 239 };
/* CFW's rows go straight into ui_rows. */
_Static_assert(ROW_MAX == CICFW_ROW_MAX, "the core and CFW disagree on the length of a row");

static void forward(struct App *app, enum Front front) {
    app->front = front;
    app->keep_from = now_ms();
    ++app->generation;
    pthread_cond_broadcast(&app->wake);
}

static int start(const CicFwHostV1 *h, void **state) {
    if (!h || !state || h->abi_major != CICFW_MODULE_ABI_MAJOR ||
        h->struct_size < offsetof(CicFwHostV1, spawn_logged) + sizeof h->spawn_logged ||
        !h->refresh || !h->set_message || !h->enter_fullscreen || !h->leave_fullscreen || !h->request_leave_fullscreen ||
        !h->spawn_logged || !h->gfx_library || !h->dir || !h->data_dir) return -1;
    struct App *app = calloc(1, sizeof *app);
    if (!app) return -1;
    if (strlen(h->dir) >= sizeof app->dir || strlen(h->data_dir) >= sizeof app->data ||
        strlen(h->gfx_library) >= sizeof app->gfx) { free(app); return -1; }
    strcpy(app->dir, h->dir);
    strcpy(app->data, h->data_dir);
    strcpy(app->gfx, h->gfx_library);
    app->host = h;
    app->ctx = h->ctx;
    app->refresh = h->refresh;
    app->request_leave = h->request_leave_fullscreen;
    app->spawn = h->spawn_logged;
    app->revision = 1;
    if (pthread_mutex_init(&app->lock, NULL)) { free(app); return -1; }
    if (pthread_cond_init(&app->wake, NULL)) { pthread_mutex_destroy(&app->lock); free(app); return -1; }
    pthread_t thread;
    app->threads = 3;           /* two workers and this call */
    int ok = !pthread_create(&thread, NULL, app_source_thread, app);
    if (ok) pthread_detach(thread);
    int both = ok && !pthread_create(&thread, NULL, app_screen_thread, app);
    if (both) pthread_detach(thread);
    pthread_mutex_lock(&app->lock);
    app->threads -= 2 - ok - both;
    app->closed = !both;
    pthread_cond_broadcast(&app->wake);
    pthread_mutex_unlock(&app->lock);
    app_release(app);
    if (!both) return -1;
    *state = app;
    return 0;
}

static void stop(void *state) {
    struct App *app = state;
    pthread_mutex_lock(&app->lock);
    app->closed = 1;
    pthread_cond_broadcast(&app->wake);
    pthread_mutex_unlock(&app->lock);
}

static void enter(struct App *app) {
    app->leaving = app->failed = app->refused = 0;
    ++app->revision;
    forward(app, SHOWN);
    app->host->enter_fullscreen(app->ctx);
}

/* CFW empties its status label on every open and draws it right after rows(). */
static void status(struct App *app) {
    const char *text = app->failed ? "Display failed. See the CFW log" :
                       app->refused ? "This screen needs a newer CFW" :
                       app->unsaved ? "Service mode could not be saved" :
                       app->ui.service ? "Service mode is on" : NULL;
    if (text || app->labelled) app->host->set_message(app->ctx, text);
    app->labelled = text != NULL;
}

/* CFW does not tell an app that it was opened, but it asks for the rows then. Unless we asked
 * for the redraw ourselves, read the engine for another minute, so that alerts reach the menu. */
static int rows(void *state, char out[][CICFW_ROW_MAX], int max) {
    struct App *app = state;
    if (!app || max <= 0) return 0;
    pthread_mutex_lock(&app->lock);
    if (app->front == MENU && (app->host->capabilities & NEEDED) == NEEDED &&
        !(app->loaded && pthread_equal(pthread_self(), app->reader))) forward(app, MENU);
    int n = ui_rows(&app->ui, out, max);
    memcpy(app->menu, out[0], sizeof app->menu);
    app->menu_at = now_ms();
    status(app);
    pthread_mutex_unlock(&app->lock);
    return n;
}

#define OFFERS(h, call, capability) ((h)->struct_size >= offsetof(CicFwHostV1, call) + sizeof (h)->call && \
                                      (h)->call && ((h)->capabilities & (capability)))

static void present(struct App *app, int listed) {
    const CicFwHostV1 *h = app->host;
    struct Ui *ui = &app->ui;
    int sent = 1;
    if (ui->popup == UI_SERVICE) {
        CicFwHmiPopupV1 popup = {sizeof popup, "Service mode", "Service mode is on. Turn it off?", "Turn off", "Keep on"};
        sent = OFFERS(h, hmi_popup, CICFW_HOST_CAP_HMI_POPUP) && !h->hmi_popup(app->ctx, &popup);
    } else if (ui_list(ui)) {
        CicFwHmiScreenV1 screen = {sizeof screen, ui_title(ui), NULL};
        sent = OFFERS(h, hmi_screen, CICFW_HOST_CAP_HMI_SCREEN) && !h->hmi_screen(app->ctx, &screen);
    } else if (ui_fullscreen(ui) && listed) {
        /* CFW ignores enter_fullscreen under its list. Close it, and enter when the menu is back. */
        app->then = !h->hmi_screen(app->ctx, NULL);
        if (app->then) return;
        ui->screen = UI_MENU;
        ui->popup = UI_NONE;
    } else if (ui_fullscreen(ui)) {
        enter(app);
        return;
    }
    if (!sent) {
        app->refused = !listed;
        ui->screen = UI_MENU;
        ui->popup = UI_NONE;
    }
    forward(app, MENU);
}

static int press(void *state, int row) {
    struct App *app = state;
    pthread_mutex_lock(&app->lock);
    app->refused = (app->host->capabilities & NEEDED) != NEEDED;
    if (!app->refused && app->front == MENU) {
        if (app->then) {
            app->then = 0;
            app->ui.screen = UI_MENU;
            app->ui.popup = UI_NONE;
        }
        int listed = ui_list(&app->ui);
        ui_select(&app->ui, row);
        present(app, listed);
        ++app->revision;
        pthread_cond_broadcast(&app->wake);
    }
    pthread_mutex_unlock(&app->lock);
    return CICFW_SEL_STAY;
}

static void key(struct App *app, const CicFwKeyEventV1 *k) {
    int steps = k->steps > 32 ? 32 : (int)k->steps;
    if (!k->pressed || app->front != SHOWN) return;
    if (app->leaving) {         /* never trap the user if an exit was lost */
        if (k->key == CICFW_KEY_BACK) app->host->leave_fullscreen(app->ctx);
        return;
    }
    struct Ui before;
    memcpy(&before, &app->ui, sizeof before);
    if (k->key == CICFW_KEY_CW || k->key == CICFW_KEY_CCW)
        ui_key(&app->ui, UI_TURN, k->key == CICFW_KEY_CW ? steps : -steps, now_ms());
    else if (k->key == CICFW_KEY_PUSH) ui_key(&app->ui, UI_PUSH, 0, now_ms());
    else if (k->key == CICFW_KEY_BACK) ui_key(&app->ui, UI_BACK, 0, now_ms());
    else if (k->key == CICFW_KEY_RIGHT) ui_key(&app->ui, UI_RIGHT, 0, now_ms());
    else if (k->key == CICFW_KEY_LEFT) ui_key(&app->ui, UI_LEFT, 0, now_ms());
    else return;
    pthread_cond_broadcast(&app->wake);
    if (memcmp(&before, &app->ui, sizeof before)) ++app->revision;
    if (ui_fullscreen(&app->ui)) return;
    app->leaving = 1;
    app->host->leave_fullscreen(app->ctx);
}

/* The encoding of the car's unit setting is undocumented. Log each new value so it
 * can be identified on a real unit. Temperatures stay in Celsius until then. */
static void log_units(struct App *app, const void *parcel) {
    const CicFwHostV1 *h = app->host;
    unsigned char bytes[16];
    char text[sizeof app->units];
    if (!parcel || !h->parcel_bytes || !h->log) return;
    int size = h->parcel_bytes(app->ctx, parcel, bytes, sizeof bytes);
    if (size < 0) return;
    int n = snprintf(text, sizeof text, "mmi.units size=%d bytes=", size);
    for (int i = 0; i < size && i < (int)sizeof bytes; ++i)
        n += snprintf(text + n, sizeof text - (size_t)n, "%02x", bytes[i]);
    if (!strcmp(text, app->units)) return;
    strcpy(app->units, text);
    h->log(app->ctx, text);
}

static int32_t event(void *state, uint32_t kind, uint32_t id, const void *parcel) {
    struct App *app = state;
    int32_t handled = 1;
    pthread_mutex_lock(&app->lock);
    if (kind == CICFW_MOD_EV_KEY && parcel && ((const CicFwKeyEventV1 *)parcel)->struct_size >= sizeof(CicFwKeyEventV1)) {
        key(app, parcel);
    } else if (kind == CICFW_MOD_EV_ACTION && (id == CICFW_HMI_POPUP_YES || id == CICFW_HMI_POPUP_NO)) {
        /* Back also answers no. Turning it off leaves the user on the menu, to choose again:
         * CFW is still closing its popup here. */
        ui_answer(&app->ui, id == CICFW_HMI_POPUP_YES);
        ++app->revision;
        pthread_cond_broadcast(&app->wake);
    } else if (kind == CICFW_MOD_EV_VISIBILITY && id) {
        /* CFW also reports its own list screen as visible. Only a drawn screen counts. */
        ++app->revision;
        if (app->front != SHOWN && ui_fullscreen(&app->ui) && !app->then) forward(app, SHOWN);
    } else if (kind == CICFW_MOD_EV_VISIBILITY) {
        if (app->front == SHOWN) app->front = app->leaving ? MENU : INTERRUPTED;
        app->keep_from = now_ms();
    } else if (kind == CICFW_MOD_EV_FOCUS && id && app->then && ui_fullscreen(&app->ui)) {
        app->then = 0;
        enter(app);
    } else if (kind == CICFW_MOD_EV_FOCUS && id) {
        /* Our own exit, Back from a BMW list, or the app was opened again while a screen was hidden. */
        app->then = 0;
        app->ui.screen = UI_MENU;
        app->ui.popup = UI_NONE;
        app->leaving = 0;
        forward(app, MENU);
    } else if (kind == CICFW_MOD_EV_DATA_UPDATE && id == UNITS_MODEL) {
        log_units(app, parcel);
    } else {
        handled = 0;
    }
    pthread_mutex_unlock(&app->lock);
    return handled;
}

__attribute__((visibility("default")))
const CicFwModuleV1 *cicfw_module_query(void) {
    static const CicFwDataModuleV1 module = {
        {CICFW_MODULE_ABI_MAJOR, sizeof(CicFwDataModuleV1), start, stop, rows, press, event},
        CICFW_DATA_UNITS
    };
    return &module.base;
}
