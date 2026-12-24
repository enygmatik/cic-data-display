/* The state the CFW callbacks and the two workers share, and the worker that runs the engine reader. */
#include "adapters/cfw/app.h"
#include "adapters/os/os.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef HOST_TEST
extern unsigned test_keep_ms;
#define KEEP_MS test_keep_ms
#else
#define KEEP_MS 60000
#endif

const char *app_dir(const struct App *app) { return app->dir; }
const char *app_data(const struct App *app) { return app->data; }
pid_t app_spawn(struct App *app, const char *path, char *const argv[]) { return app->spawn(app->ctx, path, argv); }

/* CFW does not report that the user left the menu. Stop a minute after it appeared. */
int app_recent(const struct App *app) { return now_ms() - app->keep_from < KEEP_MS; }

static int wanted(const struct App *app) {
    return !app->closed && app->loaded && !app->ui.service &&
           (app->front == SHOWN || (app->front == MENU && app->generation && app_recent(app)));
}

struct Need app_need(struct App *app) {
    pthread_mutex_lock(&app->lock);
    struct Need need = {wanted(app), app->ui.page, ui_requested(&app->ui)};
    pthread_mutex_unlock(&app->lock);
    return need;
}

static int menu_changed(struct App *app) {
    struct Ui copy = app->ui;
    char rows[5][CICFW_ROW_MAX];
    if (app->front != MENU || app->closed) return 0;
    ui_rows(&copy, rows, 5);
    int appeared = copy.menu_alert != app->ui.menu_alert;
    if (!strcmp(rows[0], app->menu) || (copy.menu_alert && !appeared && now_ms() - app->menu_at < 1000)) return 0;
    return 1;
}

void app_publish(struct App *app, const struct DashboardFrame *frame, unsigned capabilities,
                 const char *identity) {
    pthread_mutex_lock(&app->lock);
    int changed = 0;
    if (identity) {
        int renamed = strcmp(identity, app->identity) != 0;
        if (renamed) {
            if (*app->identity) ui_new_session(&app->ui);
            snprintf(app->identity, sizeof app->identity, "%s", identity);
        }
        if (renamed || capabilities != app->ui.capabilities) changed = ui_identify(&app->ui, identity, capabilities);
    }
    if (ui_sample(&app->ui, frame) || changed) ++app->revision;
    int redraw = menu_changed(app);
    pthread_mutex_unlock(&app->lock);
    /* CFW calls rows() from here on this thread. Never hold the lock. */
    if (redraw) app->refresh(app->ctx);
}

void app_link(struct App *app, enum Link link) {
    pthread_mutex_lock(&app->lock);
    if (app->ui.link != link) ++app->revision;
    app->ui.link = link;
    pthread_mutex_unlock(&app->lock);
}

void app_release(struct App *app) {
    pthread_mutex_lock(&app->lock);
    int last = !--app->threads;
    pthread_mutex_unlock(&app->lock);
    if (!last) return;
    pthread_cond_destroy(&app->wake);
    pthread_mutex_destroy(&app->lock);
    free(app);
}

static int data_file(struct App *app, const char *name, char *path, size_t size) {
    int n = snprintf(path, size, "%s/%s", app->data, name);
    return n > 0 && (size_t)n < size;
}

static int load_service(struct App *app) {
    char path[400];
    return data_file(app, "service-mode", path, sizeof path) && !access(path, F_OK);
}

static int save_service(struct App *app, int on) {
    char path[400];
    if (!data_file(app, "service-mode", path, sizeof path)) return 0;
    if (!on) return !unlink(path) || errno == ENOENT;
    if (!os_data_folder(app->data)) return 0;
    int fd = open(path, O_WRONLY | O_CREAT, 0600);
    if (fd < 0) return 0;
    int ok = !fsync(fd);
    return !close(fd) && ok;
}

void *app_source_thread(void *arg) {
    struct App *app = arg;
    unsigned done = 0;
    int stored = load_service(app);
    pthread_mutex_lock(&app->lock);
    app->reader = pthread_self();
    app->loaded = 1;
    ui_service(&app->ui, stored);
    ++app->revision;
    pthread_mutex_unlock(&app->lock);
    if (stored) app->refresh(app->ctx);
    for (;;) {
        pthread_mutex_lock(&app->lock);
        while (!app->closed && app->ui.service == stored && (!wanted(app) || app->generation == done))
            pthread_cond_wait(&app->wake, &app->lock);
        int closed = app->closed, service = app->ui.service, change = service != stored;
        if (!closed && !change) app->ui.reading = 1;
        pthread_mutex_unlock(&app->lock);
        if (change) {
            int saved = save_service(app, service);
            stored = service;
            pthread_mutex_lock(&app->lock);
            int redraw = app->unsaved == saved;
            app->unsaved = !saved;
            closed = app->closed;
            pthread_mutex_unlock(&app->lock);
            if (redraw && !closed) app->refresh(app->ctx);
            continue;
        }
        if (closed) break;
        int broken = source_session(app);
        pthread_mutex_lock(&app->lock);
        ui_suspend(&app->ui);
        app->ui.reading = 0;
        ++app->revision;
        int redraw = menu_changed(app);
        done = broken ? app->generation : 0;
        pthread_mutex_unlock(&app->lock);
        if (redraw) app->refresh(app->ctx);
    }
    app_release(app);
    return NULL;
}
