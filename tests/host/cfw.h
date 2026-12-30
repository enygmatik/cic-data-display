/* A CFW runtime double with the ordering and locking of runtime.c: refresh() calls
 * rows() on the calling thread, and screen changes wait until callbacks return. */
#undef NDEBUG
#include "core/readings.h"
#include <cicfw/module.h>
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <spawn.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

extern char **environ;
unsigned test_keep_ms = 60000, test_trial_ms = 60000, test_unseen_ms = 60000;
unsigned test_silent_ms = 60000, test_check_ms = 60000, test_answer_ms = 20000, test_minute_ms = 60000;
const char *const test_folders[3] = {"out/pictures", "out/none", "out/none"};
extern const CicFwModuleV1 *cicfw_module_query(void);
static const CicFwModuleV1 *module;
static void *self;
static CicFwHostV1 host;
static pthread_mutex_t runtime = PTHREAD_MUTEX_INITIALIZER;
static char list[32][CICFW_ROW_MAX];
static int count, pending;
static int native, asking, callback, away;     /* away: another app is open */
static int on_page;            /* the open list is on the dashboard */
static int unreported;         /* the CFW.so of a released CFW: it does not say that the dashboard is in front */
static char title[96], note[96], question[96], names[96];
static int layout, refuse_page, images_sent;
static unsigned char image[4][16];      /* the end of each picture on the dashboard, as CFW copied it */
static _Atomic int refreshes, sources, no_thread;
static _Thread_local int peer = -1;
static int paired[256];

int test_create(pthread_t *thread, const pthread_attr_t *attr, void *(*run)(void *), void *arg) {
    return no_thread ? EAGAIN : pthread_create(thread, attr, run, arg);
}
int test_bind(int fd, const struct sockaddr *addr, socklen_t len) {
    peer = -1;
    paired[fd] = 0;
    if (!bind(fd, addr, len)) return 0;
    if (errno != EPERM || getenv("CI")) return -1;
    int pair[2];
    assert(!socketpair(AF_UNIX, SOCK_DGRAM, 0, pair));
    assert(dup2(pair[0], fd) == fd);
    close(pair[0]);
    assert(!fcntl(fd, F_SETFD, FD_CLOEXEC) && !fcntl(fd, F_SETFL, O_NONBLOCK));
    peer = pair[1];
    paired[fd] = 1;
    return 0;
}
ssize_t test_sendto(int fd, const void *buf, size_t size, int flags, const struct sockaddr *addr, socklen_t len) {
    return paired[fd] ? send(fd, buf, size, flags) : sendto(fd, buf, size, flags, addr, len);
}

static int spawn_child(void *ctx, const char *path, char *const argv[]) {
    char inherited[16];
    pid_t child;
    int rc;
    (void)ctx;
    assert(!strcmp(path, "tests/host/n57-collect") && !strcmp(argv[4], "--real"));
    snprintf(inherited, sizeof inherited, "%d", peer);
    char *args[] = {"python3", "tests/host/collector.py", argv[1], argv[5], inherited, NULL};
    rc = posix_spawnp(&child, args[0], NULL, NULL, args, environ);
    ++sources;
    if (peer >= 0) close(peer);
    peer = -1;
    return rc ? -1 : (int)child;
}

static void render(void) {
    memset(list, 0, sizeof list);
    count = module->rows(self, list, 31);
}
static void refresh(void *ctx) {
    (void)ctx;
    pthread_mutex_lock(&runtime);
    ++refreshes;
    if (!away) render();
    pthread_mutex_unlock(&runtime);
}
enum { LIST_OPENS = 1, MENU_OPENS };
/* As in runtime.c: only from a press or an answer. */
static int templates(unsigned capability) { return callback && (host.capabilities & capability); }
static int hmi_screen(void *ctx, const CicFwHmiScreenV1 *s) {
    (void)ctx;
    if (!templates(CICFW_HOST_CAP_HMI_SCREEN) || !s) return -1;
    if (s->struct_size < sizeof *s) return -1;
    snprintf(title, sizeof title, "%s", s->title ? s->title : "");
    snprintf(note, sizeof note, "%s", s->label ? s->label : "");
    if (!native) pending = LIST_OPENS;
    native = 1;
    on_page = 0;
    return 0;
}
static void copy_image(uint32_t place, const CicFwHmiImageV1 *i) {
    assert(place < 4 && i->size > 16 && i->size <= CICFW_DASH_IMAGE_MAX && !i->reserved && !memcmp(i->png, "\x89PNG", 4));
    memcpy(image[place], (const char *)i->png + i->size - 16, 16);
    ++images_sent;
}
static int hmi_dashboard(void *ctx, const CicFwHmiDashboardV1 *p) {
    (void)ctx;
    if (refuse_page || !templates(CICFW_HOST_CAP_HMI_DASHBOARD) || !p) return -1;
    assert(p->struct_size == sizeof *p && p->columns == 2);
    snprintf(title, sizeof title, "%s", p->title ? p->title : "");
    snprintf(names, sizeof names, "%s|%s|%s", p->icon[0].name ? p->icon[0].name : "", p->icon[1].name ? p->icon[1].name : "",
             p->icon[2].name ? p->icon[2].name : "");
    for (uint32_t i = 0; i < 3; ++i) if (p->icon[i].name) copy_image(i, &p->icon[i].image);
    if (p->picture.png) copy_image(CICFW_DASH_PICTURE, &p->picture);
    layout = (int)p->layout;
    if (!native || !on_page) pending = LIST_OPENS;
    native = on_page = 1;
    return 0;
}
/* As in runtime.c: also from rows(), with the lock. */
static int hmi_dashboard_image(void *ctx, uint32_t place, const CicFwHmiImageV1 *i) {
    (void)ctx;
    if (!native || !on_page) return -1;
    copy_image(place, i);
    return 0;
}
static int hmi_popup(void *ctx, const CicFwHmiPopupV1 *p) {
    (void)ctx;
    if (!templates(CICFW_HOST_CAP_HMI_POPUP) || !p || p->struct_size < sizeof *p || !p->yes) return -1;
    snprintf(question, sizeof question, "%s|%s|%s|%s", p->title, p->text, p->yes, p->no ? p->no : "");
    asking = 1;
    return 0;
}

/* The status label. CFW empties it on every open, before asking for rows. */
static char label[96];
static void set_message(void *ctx, const char *text) {
    (void)ctx;
    snprintf(label, sizeof label, "%s", text ? text : "");
}

/* BMW's line. CFW keeps one fixed text, and an empty one removes it. */
static char line[96];
static _Atomic int notices, refuse_notice;
static int hmi_notice(void *ctx, const CicFwNoticeV1 *n) {
    (void)ctx;
    assert(n->struct_size == sizeof *n && n->ms == CICFW_NOTICE_FIXED && n->style <= CICFW_NOTICE_STYLE_MAX);
    if (refuse_notice) return -1;
    snprintf(line, sizeof line, "%s", n->text);
    ++notices;
    return 0;
}

static char logged_text[400];
static int log_lines;
static void log_line(void *ctx, const char *text) {
    (void)ctx;
    ++log_lines;
    snprintf(logged_text, sizeof logged_text, "%s", text);
}
static int parcel_size;
static int parcel_bytes(void *ctx, const void *parcel, unsigned char *out, unsigned cap) {
    (void)ctx;
    memcpy(out, parcel, (unsigned)parcel_size < cap ? (unsigned)parcel_size : cap);
    return parcel_size;
}

/* What the CIC has, and what CFW knows of it so far. */
static unsigned offered;
static void reopen(void) {
    label[0] = 0;
    if (native) {
        module->event(self, CICFW_MOD_EV_VISIBILITY, 0, NULL);
        native = asking = 0;
        module->event(self, CICFW_MOD_EV_FOCUS, 1, NULL);
    }
    label[0] = 0;
    render();
}
/* After every open CFW reports its capabilities. */
static void settle(void) {
    if (host.capabilities == offered) return;
    host.capabilities = offered;
    render();
}
static void unlock(void) {
    while (pending) {
        int what = pending;
        pending = 0;
        if (what == LIST_OPENS && on_page && unreported) continue;
        if (what == LIST_OPENS) module->event(self, CICFW_MOD_EV_VISIBILITY, 1, NULL);    /* CFW reports its list screen too */
        else { reopen(); settle(); }
    }
    pthread_mutex_unlock(&runtime);
}
static void open_app(void) { pthread_mutex_lock(&runtime); reopen(); settle(); unlock(); }
static void choose_row(int row) {
    pthread_mutex_lock(&runtime);
    assert(!asking);
    callback = 1; module->select(self, row); callback = 0;
    render();
    unlock();
}
static int row_of(const char *text) {
    for (int i = 0; i < count; ++i) if (!strcmp(list[i], text)) return i;
    return -1;
}
static void choose(const char *text) {
    int row = row_of(text);
    if (row < 0) { fprintf(stderr, "no row \"%s\" in %s\n", text, title); for (int i = 0; i < count; ++i) fprintf(stderr, "  %s\n", list[i]); }
    assert(row >= 0);
    choose_row(row);
}
/* Back on CFW's list screen returns to the app's menu. */
static void back_list(void) { pthread_mutex_lock(&runtime); assert(native && !asking); pending = MENU_OPENS; unlock(); }
/* A button of the popup, or Back, which CFW reports as the second button. */
static void answer(int yes) {
    pthread_mutex_lock(&runtime);
    assert(asking);
    asking = 0;
    callback = 1;
    module->event(self, CICFW_MOD_EV_ACTION, yes ? CICFW_HMI_POPUP_YES : CICFW_HMI_POPUP_NO, NULL);
    callback = 0;
    render();
    unlock();
}
static void visible(int on) { pthread_mutex_lock(&runtime); module->event(self, CICFW_MOD_EV_VISIBILITY, on, NULL); unlock(); }
static void tick(void) {
    struct timespec delay = {0, 10000000};
    nanosleep(&delay, NULL);
}
#define eventually(condition) do { int left = 600, met; while (!(met = !!(condition)) && --left) tick(); assert(met && #condition); } while (0)

static int has_dashboard;      /* this CFW has the page at all */
static void boot(char *data) {
    assert(mkdtemp(data));
    module = cicfw_module_query();
    host = (CicFwHostV1){.abi_major = CICFW_MODULE_ABI_MAJOR, .struct_size = sizeof host, .refresh = refresh,
        .set_message = set_message,
        .log = log_line, .parcel_bytes = parcel_bytes,
        .hmi_screen = hmi_screen, .hmi_popup = hmi_popup, .hmi_notice = hmi_notice,
        .hmi_dashboard = has_dashboard ? hmi_dashboard : NULL, .hmi_dashboard_image = has_dashboard ? hmi_dashboard_image : NULL,
        .dir = "tests/host", .data_dir = data, .spawn_logged = spawn_child};
    assert(module->init(NULL, &self));
    host.data_dir = NULL; assert(module->init(&host, &self)); host.data_dir = data;
    no_thread = 1; assert(module->init(&host, &self)); no_thread = 0;
    host.struct_size = 8; assert(module->init(&host, &self)); host.struct_size = sizeof host;
    assert(!module->init(&host, &self));
}
static void restart_app(void) {
    pthread_mutex_lock(&runtime);
    module->shutdown(self);
    pending = native = asking = 0;
    offered = host.capabilities;
    host.capabilities = 0;
    assert(!module->init(&host, &self));
    pthread_mutex_unlock(&runtime);
}
static void shutdown_app(const char *data) {
    pthread_mutex_lock(&runtime);
    module->shutdown(self);
    pthread_mutex_unlock(&runtime);
    eventually(!rmdir(data));
}
