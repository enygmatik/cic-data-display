/* Every screen is a BMW list, page or question that CFW shows for the app. They only open from a press. */
#include "adapters/cfw/app.h"
#include "adapters/cfw/dashboard.h"
#include "adapters/os/os.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { NEEDED = CICFW_HOST_CAP_VISIBILITY | CICFW_HOST_CAP_HMI_SCREEN | CICFW_HOST_CAP_HMI_POPUP };
enum { UNITS_MODEL = 239 };
enum { SETTLE_MS = 1000 };
#ifdef HOST_TEST
extern unsigned test_trial_ms;
#define TRIAL_MS test_trial_ms
extern int test_create(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);
#define pthread_create test_create
#else
#define TRIAL_MS 10000
#endif
_Static_assert(ROW_MAX == CICFW_ROW_MAX, "the core and CFW disagree on the length of a row");

static void forward(struct App *app) {
    app_used(app);
    pthread_cond_broadcast(&app->wake);
}

static int start(const CicFwHostV1 *h, void **state) {
    if (!h || !state || h->abi_major != CICFW_MODULE_ABI_MAJOR ||
        h->struct_size < offsetof(CicFwHostV1, spawn_logged) + sizeof h->spawn_logged ||
        !h->refresh || !h->set_message || !h->spawn_logged || !h->dir || !h->data_dir) return -1;
    struct App *app = calloc(1, sizeof *app);
    if (!app) return -1;
    if (strlen(h->dir) >= sizeof app->dir || strlen(h->data_dir) >= sizeof app->data) { free(app); return -1; }
    strcpy(app->dir, h->dir);
    strcpy(app->data, h->data_dir);
    app->host = h;
    app->ctx = h->ctx;
    app->refresh = h->refresh;
    app->spawn = h->spawn_logged;
    app->log = h->log;
    app->notice = OFFERS(h, hmi_notice) ? h->hmi_notice : NULL;
    app->ui.link = LINK_SEARCHING;
    app->ui.categories = OFFERS(h, hmi_dashboard) != 0;
    if (pthread_mutex_init(&app->lock, NULL)) { free(app); return -1; }
    if (os_cond_init(&app->wake)) { pthread_mutex_destroy(&app->lock); free(app); return -1; }
    pthread_t thread;
    if (pthread_create(&thread, NULL, app_source_thread, app)) {
        pthread_cond_destroy(&app->wake);
        pthread_mutex_destroy(&app->lock);
        free(app);
        return -1;
    }
    pthread_detach(thread);     /* it frees the app after stop() */
    *state = app;
    return 0;
}

static void stop(void *state) {
    struct App *app = state;
    pthread_mutex_lock(&app->lock);
    ui_suspend(&app->ui);
    app_warn(app);
    app->closed = 1;
    pthread_cond_broadcast(&app->wake);
    pthread_mutex_unlock(&app->lock);
}

/* CFW empties its status label on every open and draws it right after rows(). */
static void status(struct App *app) {
    const char *text = app->refused ? "This screen needs a newer CFW" :
                       app->unsaved ? "Service mode could not be saved" :
                       app->limits_unsaved ? "Alerts could not be saved" :
                       app->ui.service ? "Service mode is on" : NULL;
    if (text || app->labelled) app->host->set_message(app->ctx, text);
    app->labelled = text != NULL;
}

/* For the test in the car. For each sensor of the open dashboard: how many values came, and the
 * longest time between two of them. Written from here because CFW is asking on its own terms. */
static void log_trial(struct App *app) {
    struct Trial *t = &app->trial;
    char text[400];
    int list[MAX_PLACES], n = ui_places(&app->ui, app->ui.page, list), pos;
    uint32_t now = now_ms();
    if (app->ui.screen != UI_DASH || !app->watched || now - t->since < TRIAL_MS || !app->host->log) return;
    pos = snprintf(text, sizeof text, "list: %lu ms, refreshes %u, longest %u ms", (unsigned long)(now - t->since),
                   t->refreshes, t->longest);
    for (int k = 0; k < n; ++k)
        pos += snprintf(text + pos, sizeof text - (size_t)pos, ", %s %u/%u ms", signals[list[k]].name,
                        t->sensors[list[k]].count, t->sensors[list[k]].gap);
    app->host->log(app->ctx, text);
    t->since = now;
    t->refreshes = t->longest = 0;
    for (int i = 0; i < SENSOR_COUNT; ++i) t->sensors[i].count = t->sensors[i].gap = 0;
}

/* CFW does not tell an app that it was opened, but it asks for the rows then. Unless we asked
 * for the redraw ourselves, read the engine for another minute. */
static int rows(void *state, char out[][CICFW_ROW_MAX], int max) {
    struct App *app = state;
    if (!app || max <= 0) return 0;
    pthread_mutex_lock(&app->lock);
    if ((app->host->capabilities & NEEDED) == NEEDED &&
        !(app->loaded && pthread_equal(pthread_self(), app->reader))) forward(app);
    if (max > CICFW_ROWS_MAX) max = CICFW_ROWS_MAX;
    int n = ui_rows(&app->ui, out, max);
    app->room = max;
    app_sent(app, out, n);
    log_trial(app);
    dashboard_draw(app);
    status(app);
    pthread_mutex_unlock(&app->lock);
    return n;
}

static int open_list(struct App *app, const char *title) {
    const CicFwHostV1 *h = app->host;
    app->ui.table = (app->ui.screen == UI_DASH || app->ui.screen == UI_PEAKS) && dashboard_open(app, title);
    if (app->ui.table) return 1;
    CicFwHmiScreenV1 screen = {sizeof screen, title, NULL};
    return OFFERS(h, hmi_screen) && !h->hmi_screen(app->ctx, &screen);
}

/* A list that replaces another one keeps CFW's list screen open and changes its title and rows. */
static void present(struct App *app, int listed) {
    const CicFwHostV1 *h = app->host;
    int sent = 1;
    app->watched = 0;
    app->used_at = now_ms();
    if (!listed) app->reported = 0;
    if (app->ui.asking) {
        CicFwHmiPopupV1 popup = {sizeof popup, "Service mode", "Service mode is on. Turn it off?", "Turn off", "Keep on"};
        sent = OFFERS(h, hmi_popup) && !h->hmi_popup(app->ctx, &popup);
    } else if (ui_list(&app->ui)) {
        char title[ROW_MAX];
        ui_title(&app->ui, title);
        sent = open_list(app, title);
        app->watched = sent;
        if (sent && !listed) app->trial = (struct Trial){.since = now_ms()};
    }
    if (!sent) {
        app->refused = !listed;
        ui_home(&app->ui);
    }
    forward(app);
}

static int press(void *state, int row) {
    struct App *app = state;
    pthread_mutex_lock(&app->lock);
    /* A row that just came or went moved the others: the driver may have meant another one. */
    if (app->moved && now_ms() - app->moved_at >= SETTLE_MS) app->moved = 0;
    app->refused = (app->host->capabilities & NEEDED) != NEEDED;
    if (!app->refused && !app->moved) {
        int listed = ui_list(&app->ui);
        ui_select(&app->ui, row, now_ms());
        present(app, listed);
    }
    pthread_mutex_unlock(&app->lock);
    return CICFW_SEL_STAY;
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
    if (kind == CICFW_MOD_EV_ACTION && (id == CICFW_HMI_POPUP_YES || id == CICFW_HMI_POPUP_NO)) {
        /* Back also answers no. Turning it off leaves the user on the menu, to choose again:
         * CFW is still closing its popup here. */
        ui_answer(&app->ui, id == CICFW_HMI_POPUP_YES);
        pthread_cond_broadcast(&app->wake);
    } else if (kind == CICFW_MOD_EV_ACTION && dashboard_category(app, id)) {
        present(app, 1);
    } else if (kind == CICFW_MOD_EV_VISIBILITY && id) {
        if (ui_list(&app->ui)) {
            app->reported = app->watched = 1;
            forward(app);
        }
    } else if (kind == CICFW_MOD_EV_VISIBILITY) {
        app->watched = 0;
        app->keep_from = now_ms();
    } else if (kind == CICFW_MOD_EV_FOCUS && id) {
        /* Back from a BMW list, or the app was opened again. */
        ui_home(&app->ui);
        app->watched = 0;
        forward(app);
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
