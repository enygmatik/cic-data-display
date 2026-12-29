#include "adapters/cfw/app.h"
#include "adapters/cfw/dashboard.h"
#include "adapters/os/os.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef HOST_TEST
extern unsigned test_keep_ms, test_unseen_ms;
#define KEEP_MS test_keep_ms
#define UNSEEN_MS test_unseen_ms
#else
#define KEEP_MS 60000
#define UNSEEN_MS 1800000
#endif
enum { REFRESH_MS = 1000 };

const char *app_dir(const struct App *app) { return app->dir; }
const char *app_data(const struct App *app) { return app->data; }
pid_t app_spawn(struct App *app, const char *path, char *const argv[]) { return app->spawn(app->ctx, path, argv); }

/* CFW does not report that the user left the menu. Stop a minute after it appeared. It does report
 * when one of its lists is hidden, so reading goes on for as long as that is open. */
static int recent(const struct App *app) { return now_ms() - app->keep_from < KEEP_MS; }

/* The CFW.so in the flash of a released CFW does not say whether the dashboard is in front. The driver
 * may have left it with MENU, so reading stops half an hour after the last push. */
static int unseen(const struct App *app) {
    return app->watched && app->ui.table && !app->reported && now_ms() - app->used_at >= UNSEEN_MS;
}

static int wanted(const struct App *app) {
    return !app->closed && app->loaded && !app->ui.service && app->generation &&
           ((app->watched && !unseen(app)) || recent(app));
}

static void keep_limits(struct App *app);

/* The reader asks this on every round, on the reader worker. Limits changed since are saved here,
 * because that worker is busy with the reader for as long as a session lasts. */
struct Need app_need(struct App *app) {
    keep_limits(app);
    pthread_mutex_lock(&app->lock);
    struct Need need = {wanted(app), app->ui.page, ui_requested(&app->ui)};
    pthread_mutex_unlock(&app->lock);
    return need;
}

/* CFW sends the whole list on every refresh. Ask for one only when a row reads differently. */
static int outdated(const struct App *app) {
    struct Ui copy = app->ui;
    char rows[CICFW_ROWS_MAX][CICFW_ROW_MAX];
    if (app->closed || app->room <= 0) return 0;
    int n = ui_rows(&copy, rows, app->room);
    if (n != app->sent_count) return 1;
    if (dashboard_outdated(app)) return 1;
    for (int i = 0; i < n; ++i) if (strcmp(rows[i], app->sent[i])) return 1;
    return 0;
}

static void moved(struct App *app) {
    app->moved = 1;
    app->moved_at = now_ms();
}

/* Remembers what CFW shows. A push does not count for a moment after this worker added or removed a
 * row, and then this returns 1. A row that the driver's own push moved is no surprise. */
int app_sent(struct App *app, char rows[][CICFW_ROW_MAX], int count) {
    int other = app->loaded && pthread_equal(pthread_self(), app->reader) && app->sent_count && count != app->sent_count;
    if (other) moved(app);
    memcpy(app->sent, rows, (size_t)count * sizeof *rows);
    app->sent_count = count;
    app->sent_at = now_ms();
    return other;
}

/* At most once a second. A change that comes too early is found again later. */
static int may_refresh(const struct App *app) { return now_ms() - app->sent_at >= REFRESH_MS; }

/* CFW calls rows() from here on this thread, so the lock must be free. While another app is open it
 * does not, and takes these rows when ours is opened again: they count as sent either way. */
static void refresh_list(struct App *app) {
    uint32_t from = now_ms();
    pthread_mutex_lock(&app->lock);
    struct Ui copy = app->ui;
    char rows[CICFW_ROWS_MAX][CICFW_ROW_MAX];
    int other = app_sent(app, rows, ui_rows(&copy, rows, app->room));
    pthread_mutex_unlock(&app->lock);
    app->refresh(app->ctx);
    pthread_mutex_lock(&app->lock);
    if (other) moved(app);      /* from when the new rows are there */
    uint32_t took = now_ms() - from;
    ++app->trial.refreshes;
    if (took > app->trial.longest) app->trial.longest = took;
    pthread_mutex_unlock(&app->lock);
}

static void trial_sample(struct Trial *t, const struct DashboardFrame *f) {
    for (int i = 0; i < SENSOR_COUNT; ++i) {
        const struct Reading *r = &f->sensors[i];
        unsigned gap = r->stamp - t->sensors[i].stamp;
        if (!r->valid || !gap) continue;
        ++t->sensors[i].count;
        if (t->sensors[i].stamp && gap > t->sensors[i].gap) t->sensors[i].gap = gap;
        t->sensors[i].stamp = r->stamp;
    }
}

void app_publish(struct App *app, const struct DashboardFrame *frame, unsigned capabilities,
                 const char *identity) {
    pthread_mutex_lock(&app->lock);
    if (identity) {
        int renamed = strcmp(identity, app->identity) != 0;
        if (renamed) {
            if (*app->identity) ui_new_session(&app->ui);
            snprintf(app->identity, sizeof app->identity, "%s", identity);
        }
        if (renamed || capabilities != app->ui.capabilities) {
            int screen = app->ui.screen;
            ui_identify(&app->ui, identity, capabilities);
            if (app->ui.screen != screen) moved(app);
        }
    }
    ui_sample(&app->ui, frame);
    trial_sample(&app->trial, frame);
    int redraw = may_refresh(app) && outdated(app);
    pthread_mutex_unlock(&app->lock);
    if (redraw) refresh_list(app);
}

void app_link(struct App *app, enum Link link) {
    pthread_mutex_lock(&app->lock);
    app->ui.link = link;
    pthread_mutex_unlock(&app->lock);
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

/* The limits file is "limits 1", then a line for each sensor with a limit: the reader's number of
 * the sensor, then "min <value>", "max <value>" as they apply. Versions before 0.4
 * added "alert", which no longer means anything. Change the 1 when a
 * stored value comes to mean something else; a file of another version counts as no limits. */
#define LIMITS_HEAD "limits 1\n"
enum { STORED_MAX = 64 };
struct Stored {
    int id;
    struct Limit limit;
};

static int number(const char **text, int *value) {
    char *end;
    long n = strtol(*text, &end, 10);
    if (end == *text || n < INT_MIN || n > INT_MAX) return 0;
    *value = (int)n;
    *text = end;
    return 1;
}

static int stored_line(const char *line, struct Stored *out) {
    int alert = 0;
    memset(out, 0, sizeof *out);
    if (!number(&line, &out->id)) return 0;
    while (*line == ' ') {
        struct Limit *l = &out->limit;
        ++line;
        if (!strncmp(line, "min ", 4) && !l->has_min && !l->has_max && !alert) {
            line += 4;
            if (!number(&line, &l->min)) return 0;
            l->has_min = 1;
        } else if (!strncmp(line, "max ", 4) && !l->has_max && !alert) {
            line += 4;
            if (!number(&line, &l->max)) return 0;
            l->has_max = 1;
        } else if (!strncmp(line, "alert", 5) && !alert) {
            line += 5;
            alert = 1;
        } else {
            return 0;
        }
    }
    return !*line;
}

/* The number of limits read, or -1 for a file that cannot be read or is not in this format. */
static int load_limits(struct App *app, struct Stored list[STORED_MAX]) {
    char path[400], line[ROW_MAX];
    int n = 0;
    if (!data_file(app, "limits", path, sizeof path)) return 0;
    FILE *f = fopen(path, "r");
    if (!f) return errno == ENOENT ? 0 : -1;
    if (!fgets(line, sizeof line, f) || strcmp(line, LIMITS_HEAD)) n = -1;
    while (n >= 0 && fgets(line, sizeof line, f)) {
        size_t length = strlen(line);
        if (!length || line[length - 1] != '\n' || n == STORED_MAX) { n = -1; break; }
        line[length - 1] = 0;
        if (!stored_line(line, &list[n++])) n = -1;
    }
    if (ferror(f)) n = -1;
    fclose(f);
    return n;
}

/* The new file replaces the old one in one step, so that switching the car off during a save
 * leaves one of the two. Without limits there is no file. */
static int save_limits(struct App *app, const struct Limit *limits) {
    char path[400], fresh[400];
    int any = 0;
    if (!data_file(app, "limits", path, sizeof path) || !data_file(app, "limits.new", fresh, sizeof fresh)) return 0;
    for (int i = 0; i < SENSOR_COUNT; ++i) any |= limits[i].has_min || limits[i].has_max;
    if (!any) return !unlink(path) || errno == ENOENT;
    if (!os_data_folder(app->data)) return 0;
    FILE *f = fopen(fresh, "w");
    if (!f) return 0;
    fputs(LIMITS_HEAD, f);
    for (int i = 0; i < SENSOR_COUNT; ++i) {
        const struct Limit *l = &limits[i];
        if (!l->has_min && !l->has_max) continue;
        fprintf(f, "%d", signals[i].id);
        if (l->has_min) fprintf(f, " min %d", l->min);
        if (l->has_max) fprintf(f, " max %d", l->max);
        fputc('\n', f);
    }
    int ok = !ferror(f) && !fflush(f) && !fsync(fileno(f));
    ok = !fclose(f) && ok;
    ok = ok && !rename(fresh, path);
    if (!ok) unlink(fresh);
    return ok;
}

/* A value behind a limit that is off does not count. */
static int limits_changed(const struct App *app) {
    if (!app->loaded) return 0;
    if (app->rewrite) return 1;
    for (int i = 0; i < SENSOR_COUNT; ++i) {
        const struct Limit *a = &app->ui.limits[i], *b = &app->tried[i];
        if (a->has_min != b->has_min || a->has_max != b->has_max ||
            (a->has_min && a->min != b->min) || (a->has_max && a->max != b->max)) return 1;
    }
    return 0;
}

/* Only the reader worker comes here, without the lock. A save that failed is not tried again
 * until a limit changes: the status label says so, and the limits work until the CIC restarts. */
static void keep_limits(struct App *app) {
    struct Limit limits[SENSOR_COUNT];
    pthread_mutex_lock(&app->lock);
    int changed = limits_changed(app);
    memcpy(limits, app->ui.limits, sizeof limits);
    pthread_mutex_unlock(&app->lock);
    if (!changed) return;
    int saved = save_limits(app, limits);
    pthread_mutex_lock(&app->lock);
    memcpy(app->tried, limits, sizeof limits);
    app->rewrite = 0;
    int redraw = app->limits_unsaved == saved && !app->closed;
    app->limits_unsaved = !saved;
    pthread_mutex_unlock(&app->lock);
    if (redraw) app->refresh(app->ctx);
}

void *app_source_thread(void *arg) {
    struct App *app = arg;
    unsigned done = 0;
    struct Stored list[STORED_MAX];
    dashboard_load(app);
    int stored = load_service(app), found = load_limits(app, list);
    pthread_mutex_lock(&app->lock);
    app->rewrite = found < 0;
    for (int i = 0; i < found; ++i) app->rewrite |= !ui_restore(&app->ui, list[i].id, list[i].limit);
    memcpy(app->tried, app->ui.limits, sizeof app->tried);
    app->reader = pthread_self();
    app->loaded = 1;
    app->ui.service = stored;
    pthread_mutex_unlock(&app->lock);
    if (stored) app->refresh(app->ctx);
    for (;;) {
        pthread_mutex_lock(&app->lock);
        while (!app->closed && app->ui.service == stored && !limits_changed(app) &&
               (!wanted(app) || app->generation == done)) {
            if (!outdated(app)) {
                pthread_cond_wait(&app->wake, &app->lock);
                continue;
            }
            /* No reading comes any more that would show the last change. */
            int now = may_refresh(app);
            pthread_mutex_unlock(&app->lock);
            if (now) refresh_list(app); else pause_ms(50);
            pthread_mutex_lock(&app->lock);
        }
        int closed = app->closed, service = app->ui.service, change = service != stored;
        int dirty = limits_changed(app);
        if (!closed && !change && !dirty) app->ui.reading = 1;
        pthread_mutex_unlock(&app->lock);
        if (dirty) {
            keep_limits(app);
            continue;
        }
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
        if (!broken) app->ui.link = unseen(app) ? LINK_STOPPED : LINK_SEARCHING;
        done = broken ? app->generation : 0;
        pthread_mutex_unlock(&app->lock);
    }
    pthread_cond_destroy(&app->wake);
    pthread_mutex_destroy(&app->lock);
    free(app);
    return NULL;
}
