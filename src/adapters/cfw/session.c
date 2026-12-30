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
extern unsigned test_keep_ms, test_unseen_ms, test_silent_ms, test_check_ms, test_answer_ms, test_minute_ms;
#define KEEP_MS test_keep_ms
#define UNSEEN_MS test_unseen_ms
#define SILENT_MS test_silent_ms
#define CHECK_MS test_check_ms
#define ANSWER_MS test_answer_ms
#define MINUTE_MS test_minute_ms
#else
#define KEEP_MS 60000
#define UNSEEN_MS 1800000
#define SILENT_MS 60000
#define CHECK_MS 60000      /* with an alert, from one stop to the next look whether the engine answers */
#define ANSWER_MS 20000     /* how long that takes: finding the engine needs several requests of up to 2 s */
#define MINUTE_MS 60000
#endif
enum { REFRESH_MS = 1000 };

const char *app_dir(const struct App *app) { return app->dir; }
const char *app_data(const struct App *app) { return app->data; }
pid_t app_spawn(struct App *app, const char *path, char *const argv[]) { return app->spawn(app->ctx, path, argv); }

/* CFW does not report that the user left the menu. Without an alert, stop a minute after it appeared.
 * CFW does report when one of its lists is hidden, so reading goes on for as long as that is open. */
static int recent(const struct App *app) { return now_ms() - app->keep_from < KEEP_MS; }

/* The CFW.so in the flash of a released CFW does not say whether the dashboard is in front. The driver
 * may have left it with MENU, so without an alert reading stops half an hour after the last push. */
static int unseen(const struct App *app) {
    return app->watched && app->ui.table && !app->reported && now_ms() - app->used_at >= UNSEEN_MS;
}

static int wanted(const struct App *app) {
    if (app->closed || !app->loaded || app->ui.service || app->stopped) return 0;
    return ui_alerts(&app->ui) || (app->opened && ((app->watched && !unseen(app)) || recent(app)));
}

void app_used(struct App *app) {
    app->keep_from = now_ms();
    if (app->checking) app->heard_at = app->keep_from;
    app->opened = 1;
    app->stopped = app->checking = 0;
}

static void end_reading(struct App *app) {
    if (!app->checks) app->quiet_from = app->heard_at;
    app->stopped = 1;
    app->stopped_at = now_ms();
}

static int waiting(const struct App *app) {
    return app->stopped && !app->closed && !app->ui.service && ui_alerts(&app->ui);
}
static uint32_t until_check(const struct App *app) {
    uint32_t passed = now_ms() - app->stopped_at;
    return passed < CHECK_MS ? CHECK_MS - passed : 0;
}
static int check_due(const struct App *app) { return waiting(app) && !until_check(app); }

/* With the lock held. CFW replaces the text in place, and an empty one removes it. One that it does
 * not take is sent again on the next round. */
void app_warn(struct App *app) {
    char text[ROW_MAX] = "";
    if (app->closed || !app->notice) return;
    if (!app->ui.service) ui_warning(&app->ui, text);
    CicFwNoticeV1 notice = {sizeof notice, text, CICFW_NOTICE_FIXED, 0};
    if (strcmp(text, app->warning) && !app->notice(app->ctx, &notice)) strcpy(app->warning, text);
}

static void keep_limits(struct App *app);

/* The reader asks this on every round, on the reader worker. Limits changed since are saved here,
 * because that worker is busy with the reader for as long as a session lasts. */
struct Need app_need(struct App *app) {
    keep_limits(app);
    pthread_mutex_lock(&app->lock);
    app_warn(app);
    if (!app->stopped && now_ms() - app->heard_at >= (app->checking ? ANSWER_MS : SILENT_MS)) end_reading(app);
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
 * row, and then this returns 1. The rows of a list that the driver just opened are no surprise. */
int app_sent(struct App *app, char rows[][CICFW_ROW_MAX], int count) {
    int other = app->loaded && pthread_equal(pthread_self(), app->reader) && app->sent_count && count != app->sent_count &&
                app->ui.screen == app->sent_screen;
    if (other) moved(app);
    memcpy(app->sent, rows, (size_t)count * sizeof *rows);
    app->sent_count = count;
    app->sent_screen = app->ui.screen;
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

static void hear(struct App *app, const struct DashboardFrame *f) {
    for (int i = 0; i < SENSOR_COUNT; ++i) {
        if (!f->sensors[i].valid || (int32_t)(f->sensors[i].stamp - app->heard_at) <= 0) continue;
        app->heard_at = f->sensors[i].stamp;
        app->checking = 0;
        app->checks = 0;
    }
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
    hear(app, frame);
    ui_sample(&app->ui, frame);
    trial_sample(&app->trial, frame);
    int redraw = may_refresh(app) && outdated(app);
    pthread_mutex_unlock(&app->lock);
    if (redraw) refresh_list(app);
}

void app_link(struct App *app, enum Link link) {
    pthread_mutex_lock(&app->lock);
    if (!app->checking || link != LINK_SEARCHING) app->ui.link = link;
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
 * the sensor, then "max <value>". Older versions also wrote "min <value>" before it and "alert" after
 * it, which no longer mean anything. Change the 1 when a stored value comes to mean something else; a
 * file of another version counts as no limits. */
#define LIMITS_HEAD "limits 1\n"
enum { STORED_MAX = 64 };
struct Stored {
    int id, has_dropped_field;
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
    int min = 0, alert = 0, value;
    memset(out, 0, sizeof *out);
    if (!number(&line, &out->id)) return 0;
    while (*line == ' ') {
        struct Limit *l = &out->limit;
        ++line;
        if (!strncmp(line, "min ", 4) && !min && !l->has_max && !alert) {
            line += 4;
            if (!number(&line, &value)) return 0;
            min = 1;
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
    out->has_dropped_field = min || alert;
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
    for (int i = 0; i < SENSOR_COUNT; ++i) any |= limits[i].has_max;
    if (!any) return !unlink(path) || errno == ENOENT;
    if (!os_data_folder(app->data)) return 0;
    FILE *f = fopen(fresh, "w");
    if (!f) return 0;
    fputs(LIMITS_HEAD, f);
    for (int i = 0; i < SENSOR_COUNT; ++i) {
        if (limits[i].has_max) fprintf(f, "%d max %d\n", signals[i].id, limits[i].max);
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
        if (a->has_max != b->has_max || (a->has_max && a->max != b->max)) return 1;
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
    struct Stored list[STORED_MAX];
    dashboard_load(app);
    int stored = load_service(app), found = load_limits(app, list);
    pthread_mutex_lock(&app->lock);
    app->rewrite = found < 0;
    for (int i = 0; i < found; ++i) {
        int kept = list[i].limit.has_max && ui_restore(&app->ui, list[i].id, list[i].limit.max);
        app->rewrite |= list[i].has_dropped_field || !kept;
    }
    memcpy(app->tried, app->ui.limits, sizeof app->tried);
    app->reader = pthread_self();
    app->loaded = 1;
    app->ui.service = stored;
    pthread_mutex_unlock(&app->lock);
    if (stored) app->refresh(app->ctx);
    for (;;) {
        pthread_mutex_lock(&app->lock);
        while (!app->closed && app->ui.service == stored && !limits_changed(app) &&
               !wanted(app) && !check_due(app)) {
            if (!outdated(app)) {
                if (waiting(app)) os_cond_wait_ms(&app->wake, &app->lock, until_check(app));
                else pthread_cond_wait(&app->wake, &app->lock);
                continue;
            }
            int now = may_refresh(app);
            pthread_mutex_unlock(&app->lock);
            if (now) refresh_list(app); else pause_ms(50);
            pthread_mutex_lock(&app->lock);
        }
        int closed = app->closed, service = app->ui.service, change = service != stored;
        int dirty = limits_changed(app);
        char text[80] = "";
        if (!closed && !change && !dirty) {
            app->ui.reading = 1;
            app->heard_at = now_ms();
            app->checking = app->stopped;
            app->stopped = 0;
            if (app->checking) snprintf(text, sizeof text, "check %u, %lu min without engine data", ++app->checks,
                                        (unsigned long)(app->heard_at - app->quiet_from) / MINUTE_MS);
        }
        pthread_mutex_unlock(&app->lock);
        if (*text && app->log) app->log(app->ctx, text);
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
        app_warn(app);
        app->ui.reading = 0;
        app->checking = 0;
        if (broken) end_reading(app);
        app->ui.link = waiting(app) ? LINK_NO_ANSWER : app->stopped || unseen(app) ? LINK_STOPPED : LINK_SEARCHING;
        pthread_mutex_unlock(&app->lock);
    }
    pthread_cond_destroy(&app->wake);
    pthread_mutex_destroy(&app->lock);
    free(app);
    return NULL;
}
