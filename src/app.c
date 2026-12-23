/* CFW module adapter. The HMI thread only updates struct Ui under a short lock.
 * One thread owns the renderer process, another one the data source.
 * Alerts, Settings and the service question are CFW's BMW screens (0.9.1). They only open from a
 * press or an answer, and CFW shows nothing drawn while its list screen is open. */
#include "app.h"
#include "transport.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifdef HOST_TEST
/* The test harness supplies a socket pair on hosts without filesystem sockets. */
extern int test_bind(int, const struct sockaddr *, socklen_t);
extern ssize_t test_sendto(int, const void *, size_t, int, const struct sockaddr *, socklen_t);
#define bind test_bind
#define sendto test_sendto
#endif

#ifdef HOST_TEST
extern unsigned test_keep_ms;
#define KEEP_MS test_keep_ms
#else
#define KEEP_MS 60000
#endif
enum { NEEDED = CICFW_HOST_CAP_KEY | CICFW_HOST_CAP_VISIBILITY };
enum { UNITS_MODEL = 239 };
enum Front { MENU, SHOWN, INTERRUPTED };

struct App {
    pthread_mutex_t lock;
    pthread_cond_t wake;
    const CicFwHostV1 *host;    /* only inside CFW callbacks, except for the copies below */
    void *ctx;
    void (*refresh)(void *);
    void (*request_leave)(void *);
    int (*spawn)(void *, const char *, char *const []);
    char dir[384], data[384], gfx[256];
    struct Ui ui;
    unsigned revision;          /* bumped when ui changes */
    unsigned generation;        /* bumped when the user or BMW brings the app forward */
    uint32_t keep_from;
    enum Front front;
    int leaving, failed, closed, threads;
    pthread_t reader;           /* the source thread, the only one that calls refresh */
    int loaded;                 /* the saved service mode and arrangement are known */
    int unsaved;                /* service mode could not be written to the disk */
    unsigned char kept[MAX_DASHBOARDS][MAX_PLACES];     /* the arrangement as last read or written */
    int unkept;                 /* the arrangement could not be written to the disk */
    int refused;                /* a screen was chosen that this CFW cannot show */
    int then;                   /* the BMW list is closing to make room for a drawn screen */
    int labelled;               /* the BMW status label holds our text */
    char identity[192];
    char menu[CICFW_ROW_MAX];   /* first row as last drawn */
    uint32_t menu_at;
    char units[64];             /* last logged unit setting */
};

uint32_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)ts.tv_sec * 1000u + (uint32_t)ts.tv_nsec / 1000000u;
}

void pause_ms(unsigned ms) {
    struct timespec ts = {0, (long)ms * 1000000L};
    nanosleep(&ts, NULL);
}

void stop_child(pid_t pid) {
    if (pid <= 0) return;
    kill(pid, SIGTERM);
    for (int i = 0; i < 60; i++) {
        pid_t result = waitpid(pid, NULL, WNOHANG);
        if (result == pid || (result < 0 && errno == ECHILD)) return;
        pause_ms(50);
    }
    kill(pid, SIGKILL);
    while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {}
}

int open_channel(const char *data, const char *prefix, const char *name, char *folder, size_t size) {
    static unsigned count;
    static pthread_mutex_t counting = PTHREAD_MUTEX_INITIALIZER;
    struct sockaddr_un address;
    if (mkdir(data, 0700) && errno != EEXIST) return -1;
    pthread_mutex_lock(&counting);
    unsigned id = ++count;
    pthread_mutex_unlock(&counting);
    int len = snprintf(folder, size, "%s/%s-%lu-%u", data, prefix, (unsigned long)getpid(), id);
    if (len < 0 || (size_t)len + 8 > sizeof address.sun_path || (size_t)len >= size || mkdir(folder, 0700)) {
        *folder = 0;
        return -1;
    }
    memset(&address, 0, sizeof address);
    address.sun_family = AF_UNIX;
    snprintf(address.sun_path, sizeof address.sun_path, "%s/%s", folder, name);
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0), room = 4 * (int)sizeof(struct ScreenMessage);
    if (fd < 0) return -1;
    setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &room, sizeof room);  /* the default may be one message or less */
    if (fcntl(fd, F_SETFD, FD_CLOEXEC) < 0 || fcntl(fd, F_SETFL, O_NONBLOCK) < 0 ||
        bind(fd, (struct sockaddr *)&address, sizeof address)) {
        close(fd);
        return -1;
    }
    return fd;
}

void close_channel(int fd, const char *folder, const char *const *names) {
    char path[512];
    if (fd >= 0) close(fd);
    if (!*folder) return;
    for (; *names; ++names) {
        snprintf(path, sizeof path, "%s/%s", folder, *names);
        unlink(path);
    }
    rmdir(folder);
}

const char *app_dir(const struct App *app) { return app->dir; }
const char *app_data(const struct App *app) { return app->data; }
pid_t app_spawn(struct App *app, const char *path, char *const argv[]) { return app->spawn(app->ctx, path, argv); }

/* CFW does not report that the user left the menu. Stop a minute after it appeared. */
static int recent(const struct App *app) { return now_ms() - app->keep_from < KEEP_MS; }

static int wanted(const struct App *app) {
    return !app->closed && app->loaded && !app->ui.service &&
           (app->front == SHOWN || (app->front == MENU && app->generation && recent(app)));
}

static void forward(struct App *app, enum Front front) {
    app->front = front;
    app->keep_from = now_ms();
    ++app->generation;
    pthread_cond_broadcast(&app->wake);
}

struct Need app_need(struct App *app) {
    pthread_mutex_lock(&app->lock);
    struct Need need = {wanted(app), app->ui.page, ui_requested(&app->ui)};
    pthread_mutex_unlock(&app->lock);
    return need;
}

/* A BMW list shows an alert as its first row. Returns nonzero when the first row changed. */
static int menu_changed(struct App *app) {
    struct Ui copy = app->ui;
    char rows[5][CICFW_ROW_MAX];
    if (app->front != MENU || app->closed) return 0;
    ui_rows(&copy, rows, 5);
    int appeared = copy.menu_alert != app->ui.menu_alert;
    /* A live value is redrawn once a second at most. */
    if (!strcmp(rows[0], app->menu) || (copy.menu_alert && !appeared && now_ms() - app->menu_at < 1000)) return 0;
    return 1;
}

void app_publish(struct App *app, const struct DashboardFrame *frame, unsigned capabilities,
                 const char *identity) {
    pthread_mutex_lock(&app->lock);
    int changed = app->ui.capabilities != capabilities && identity;
    if (identity) {
        if (strcmp(identity, app->identity)) {
            if (*app->identity) ui_new_session(&app->ui);
            snprintf(app->identity, sizeof app->identity, "%s", identity);
        }
        app->ui.capabilities = capabilities;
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

static void release(struct App *app) {
    pthread_mutex_lock(&app->lock);
    int last = !--app->threads;
    pthread_mutex_unlock(&app->lock);
    if (!last) return;
    pthread_cond_destroy(&app->wake);
    pthread_mutex_destroy(&app->lock);
    free(app);
}

/* What must outlive the app, updates and restarts is a file in its data folder. */
static int data_file(struct App *app, const char *name, char *path, size_t size) {
    int n = snprintf(path, size, "%s/%s", app->data, name);
    return n > 0 && (size_t)n < size;
}

static int load_service(struct App *app) {
    char path[400];
    return data_file(app, "service-mode", path, sizeof path) && !access(path, F_OK);
}

static int data_folder(struct App *app) { return !mkdir(app->data, 0700) || errno == EEXIST; }

static int save_service(struct App *app, int on) {
    char path[400];
    if (!data_file(app, "service-mode", path, sizeof path)) return 0;
    if (!on) return !unlink(path) || errno == ENOENT;
    if (!data_folder(app)) return 0;
    int fd = open(path, O_WRONLY | O_CREAT, 0600);
    if (fd < 0) return 0;
    int ok = !fsync(fd);
    return !close(fd) && ok;
}

/* The arrangement of the dashboards. A missing file gives the pages as delivered. */
static void load_places(struct App *app, char text[UI_ARRANGEMENT]) {
    char path[400];
    int fd = data_file(app, "dashboards", path, sizeof path) ? open(path, O_RDONLY) : -1;
    ssize_t n = fd < 0 ? 0 : read(fd, text, UI_ARRANGEMENT - 1);
    if (fd >= 0) close(fd);
    text[n > 0 ? n : 0] = 0;
}

/* Written beside the file and moved over it, so that a power cut leaves the old or the new one. */
static int save_places(struct App *app, const char *text, int length) {
    char path[400], fresh[400];
    if (!data_file(app, "dashboards", path, sizeof path) || !data_file(app, "dashboards.new", fresh, sizeof fresh)) return 0;
    if (!data_folder(app)) return 0;
    int fd = open(fresh, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return 0;
    int ok = write(fd, text, (size_t)length) == length && !fsync(fd);
    if (close(fd) || !ok || rename(fresh, path)) return 0;
    /* The new name is in the folder. Ask for that to be written too; not every file system can. */
    int folder = open(app->data, O_RDONLY);
    if (folder >= 0) {
        fsync(folder);
        close(folder);
    }
    return 1;
}

/* Runs on the renderer thread: the source thread stays with the engine for as long as a dashboard is
 * shown, and a place chosen there must be on the disk before the ignition goes off. */
static void keep_places(struct App *app) {
    char text[UI_ARRANGEMENT];
    pthread_mutex_lock(&app->lock);
    int changed = app->loaded && memcmp(app->kept, app->ui.places, sizeof app->kept);
    int length = changed ? ui_arrangement(&app->ui, text) : 0;
    if (changed) memcpy(app->kept, app->ui.places, sizeof app->kept);
    pthread_mutex_unlock(&app->lock);
    if (!changed) return;
    int saved = save_places(app, text, length);
    pthread_mutex_lock(&app->lock);
    app->unkept = !saved;
    pthread_mutex_unlock(&app->lock);
}

static void *source_thread(void *arg) {
    struct App *app = arg;
    unsigned done = 0;
    char places[UI_ARRANGEMENT];
    int stored = load_service(app);
    load_places(app, places);
    pthread_mutex_lock(&app->lock);
    app->reader = pthread_self();
    app->loaded = 1;
    ui_arrange(&app->ui, places);
    memcpy(app->kept, app->ui.places, sizeof app->kept);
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
            int redraw = app->unsaved == saved;     /* the status label changes */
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
    release(app);
    return NULL;
}

struct Renderer {
    pid_t pid;
    int fd, ready, visible;
    unsigned sent;
    char folder[128];
    struct ScreenMessage message;
};

static void close_renderer(struct Renderer *r) {
    static const char *const names[] = {"app", "view", NULL};
    close_channel(r->fd, r->folder, names);
    memset(r, 0, sizeof *r);
    r->fd = r->pid = -1;
}

static int open_renderer(struct App *app, struct Renderer *r) {
    char path[400], parent[24];
    snprintf(path, sizeof path, "%s/renderer", app->dir);
    snprintf(parent, sizeof parent, "%lu", (unsigned long)getpid());
    r->fd = open_channel(app->data, "v", "app", r->folder, sizeof r->folder);
    if (r->fd < 0) return -1;
    char *argv[] = {path, r->folder, app->gfx, parent, NULL};
    r->pid = app_spawn(app, path, argv);
    return r->pid > 0 ? 0 : -1;
}

/* A renderer that died with the overlay open must not leave it on the screen. */
static void restore_screen(struct App *app) {
    char path[400];
    snprintf(path, sizeof path, "%s/renderer", app->dir);
    char *argv[] = {path, "--restore", app->gfx, NULL};
    pid_t pid = app_spawn(app, path, argv);
    for (int i = 0; pid > 0 && i < 40; ++i) {
        if (waitpid(pid, NULL, WNOHANG)) return;
        pause_ms(50);
    }
    stop_child(pid);
}

static void leave(struct App *app) {
    app->leaving = 1;
    app->request_leave(app->ctx);
}

/* Returns the generation that failed, so that only a new user action retries. */
static unsigned failure(struct App *app) {
    pthread_mutex_lock(&app->lock);
    unsigned generation = app->generation;
    app->failed = 1;
    app->ui.screen = UI_MENU;
    app->ui.popup = UI_NONE;
    /* While another BMW screen is in front, leaving waits until it is gone. */
    if (app->front == SHOWN && !app->closed) leave(app);
    pthread_mutex_unlock(&app->lock);
    return generation;
}

static void show(struct App *app, struct Renderer *r) {
    struct sockaddr_un address;
    pthread_mutex_lock(&app->lock);
    /* An alert opened from the menu can end by itself. */
    if (app->front == SHOWN && !ui_fullscreen(&app->ui) && !app->leaving) leave(app);
    int visible = app->front == SHOWN && ui_fullscreen(&app->ui);
    unsigned revision = app->revision;
    if (visible != r->visible || (visible && revision != r->sent)) {
        r->message.version = SCREEN_VERSION;
        r->message.size = sizeof r->message;
        r->message.visible = visible;
        r->message.ui = app->ui;
    } else revision = 0;
    pthread_mutex_unlock(&app->lock);
    if (!revision) return;
    memset(&address, 0, sizeof address);
    address.sun_family = AF_UNIX;
    snprintf(address.sun_path, sizeof address.sun_path, "%.90s/view", r->folder);
    /* A full queue is retried with a newer snapshot on the next tick. */
    if (sendto(r->fd, &r->message, sizeof r->message, 0, (struct sockaddr *)&address, sizeof address) !=
        (ssize_t)sizeof r->message) return;
    r->visible = visible;
    r->sent = revision;
}

static void *renderer_thread(void *arg) {
    struct App *app = arg;
    struct Renderer r = {0};
    unsigned tried = 0;
    r.fd = r.pid = -1;
    for (;;) {
        pthread_mutex_lock(&app->lock);
        while (!app->closed && r.pid <= 0 && (app->front != SHOWN || app->generation == tried))
            pthread_cond_wait(&app->wake, &app->lock);
        int closed = app->closed, idle = app->front != SHOWN && !recent(app);
        pthread_mutex_unlock(&app->lock);
        if (closed) break;
        if (r.pid <= 0) {
            if (open_renderer(app, &r)) {
                close_renderer(&r);
                tried = failure(app);
            }
            continue;
        }
        if (idle) {
            stop_child(r.pid);
            close_renderer(&r);
            continue;
        }
        unsigned char reply;
        while (recv(r.fd, &reply, 1, 0) == 1) if (reply == REPLY_READY) r.ready = 1;
        int status = 0;
        pid_t result = waitpid(r.pid, &status, WNOHANG);
        if (result == r.pid || (result < 0 && errno == ECHILD)) {
            close_renderer(&r);
            if (result < 0 || !WIFEXITED(status) || WEXITSTATUS(status)) restore_screen(app);
            tried = failure(app);
            continue;
        }
        if (r.ready) show(app, &r);
        keep_places(app);
        pause_ms(10);
    }
    stop_child(r.pid);
    close_renderer(&r);
    release(app);
    return NULL;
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
    int ok = !pthread_create(&thread, NULL, source_thread, app);
    if (ok) pthread_detach(thread);
    int both = ok && !pthread_create(&thread, NULL, renderer_thread, app);
    if (both) pthread_detach(thread);
    pthread_mutex_lock(&app->lock);
    app->threads -= 2 - ok - both;
    app->closed = !both;
    pthread_cond_broadcast(&app->wake);
    pthread_mutex_unlock(&app->lock);
    release(app);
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
                       app->unkept ? "Dashboards could not be saved" :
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

/* Brings CFW to what the press asked for. listed: its list screen was open before the press. */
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
        if (app->then) {        /* the list never closed: start again from the menu */
            app->then = 0;
            app->ui.screen = UI_MENU;
            app->ui.popup = UI_NONE;
        }
        int listed = ui_list(&app->ui);
        ui_select(&app->ui, row);
        present(app, listed);
        ++app->revision;
        pthread_cond_broadcast(&app->wake);     /* service mode may have changed */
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
    pthread_cond_broadcast(&app->wake);     /* service mode may have changed */
    /* A key that changed nothing, such as a turn on Session peaks, costs no drawing. */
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
