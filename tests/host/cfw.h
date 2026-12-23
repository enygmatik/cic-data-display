/* A CFW runtime double with the ordering and locking of runtime.c: refresh() calls
 * rows() on the calling thread, and screen changes wait until callbacks return. */
#undef NDEBUG
#include "readings.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

extern char **environ;
unsigned test_keep_ms = 60000;
extern const CicFwModuleV1 *cicfw_module_query(void);
static const CicFwModuleV1 *module;
static void *self;
static CicFwHostV1 host;
static pthread_mutex_t runtime = PTHREAD_MUTEX_INITIALIZER;
static char list[32][CICFW_ROW_MAX];
static int count, full, pending;
static int native, asking, callback;     /* CFW's list screen is open, its popup is open, inside a press or answer */
static char title[96], note[96], question[96];
static _Atomic int leave_requested, last_renderer, no_renderer, refreshes, renderers, sources;
static char log_path[256];
static _Thread_local int peer = -1;
static int paired[256];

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
    if (!strcmp(path, "tests/host/renderer")) {
        if (argv[3] && no_renderer) { errno = ENOENT; return -1; }
        char *args[] = {"out/host-renderer", argv[1], argv[2], argv[3], NULL, NULL};
        if (peer >= 0 && argv[3]) {
            snprintf(inherited, sizeof inherited, "%d", peer);
            args[4] = inherited;
        }
        rc = posix_spawn(&child, args[0], NULL, NULL, args, environ);
        if (argv[3]) { ++renderers; last_renderer = rc ? 0 : child; }
    } else {
        assert(!strcmp(path, "tests/host/n57-collect") && !strcmp(argv[4], "--real"));
        snprintf(inherited, sizeof inherited, "%d", peer);
        char *args[] = {"python3", "tests/host/collector.py", argv[1], argv[5], inherited, NULL};
        rc = posix_spawnp(&child, args[0], NULL, NULL, args, environ);
        ++sources;
    }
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
    render();
    pthread_mutex_unlock(&runtime);
}
static void enter(void *ctx) { (void)ctx; if (native) return; full = 1; pending = 1; }
static void leave(void *ctx) { (void)ctx; if (full || native) pending = 2; }
/* As in runtime.c: only from a press or an answer, never over a drawn screen, and one screen at a time. */
static int templates(unsigned capability) { return callback && (host.capabilities & capability) && !full; }
static int hmi_screen(void *ctx, const CicFwHmiScreenV1 *s) {
    (void)ctx;
    if (!templates(CICFW_HOST_CAP_HMI_SCREEN)) return -1;
    if (!s) {
        if (!native) return -1;
        pending = 2;
        return 0;
    }
    if (s->struct_size < sizeof *s) return -1;
    snprintf(title, sizeof title, "%s", s->title ? s->title : "");
    snprintf(note, sizeof note, "%s", s->label ? s->label : "");
    if (!native) pending = 3;
    native = 1;
    return 0;
}
static int hmi_popup(void *ctx, const CicFwHmiPopupV1 *p) {
    (void)ctx;
    if (!templates(CICFW_HOST_CAP_HMI_POPUP) || !p || p->struct_size < sizeof *p || !p->yes) return -1;
    snprintf(question, sizeof question, "%s|%s|%s|%s", p->title, p->text, p->yes, p->no ? p->no : "");
    asking = 1;
    return 0;
}
static void request(void *ctx) { (void)ctx; leave_requested = 1; }

/* The status label. CFW empties it on every open, before asking for rows. */
static char label[96];
static void set_message(void *ctx, const char *text) {
    (void)ctx;
    snprintf(label, sizeof label, "%s", text ? text : "");
}

static char logged_text[64];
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
static unsigned char cic_language = 2, language;
static void send_language(void) {
    unsigned char bytes[6] = {0, 1, 0, 0, 0, language};
    int size = parcel_size;
    parcel_size = sizeof bytes;
    module->event(self, CICFW_MOD_EV_DATA_UPDATE, 238, bytes);
    parcel_size = size;
}
static void reopen(void) {
    label[0] = 0;
    if (full || native) {
        module->event(self, CICFW_MOD_EV_VISIBILITY, 0, NULL);
        full = native = asking = 0;
        module->event(self, CICFW_MOD_EV_FOCUS, 1, NULL);
    }
    label[0] = 0;
    if (language) send_language();
    render();
}
/* After every open CFW reports its capabilities, then asks the CIC for the language again. */
static void settle(void) {
    if (host.capabilities != offered) {
        host.capabilities = offered;
        if (!full) render();
    }
    if (!cic_language) return;
    language = cic_language;
    send_language();
    render();
}
static void unlock(void) {
    while (pending) {
        int what = pending;
        pending = 0;
        if (what != 2) module->event(self, CICFW_MOD_EV_VISIBILITY, 1, NULL);    /* CFW reports its list screen too */
        else { reopen(); settle(); }
    }
    pthread_mutex_unlock(&runtime);
}
static void open_app(void) { pthread_mutex_lock(&runtime); reopen(); settle(); unlock(); }
static void choose_row(int row) {
    pthread_mutex_lock(&runtime);
    assert(!full && !asking);
    callback = 1; module->select(self, row); callback = 0;
    render();
    unlock();
}
/* Back on CFW's list screen returns to the app's menu. */
static void back_list(void) { pthread_mutex_lock(&runtime); assert(native && !asking); pending = 2; unlock(); }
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
static void press_key(unsigned key, unsigned steps) {
    CicFwKeyEventV1 k = {sizeof k, key, steps, 1};
    pthread_mutex_lock(&runtime);
    assert(full);
    module->event(self, CICFW_MOD_EV_KEY, key, &k);
    k.pressed = 0;
    if (full) module->event(self, CICFW_MOD_EV_KEY, key, &k);
    unlock();
}
static void tick(void) {
    struct timespec delay = {0, 10000000};
    nanosleep(&delay, NULL);
    if (!leave_requested) return;
    pthread_mutex_lock(&runtime);
    leave_requested = 0;
    leave(NULL);
    unlock();
}
#define eventually(condition) do { int left = 600, met; while (!(met = !!(condition)) && --left) tick(); assert(met && #condition); } while (0)

static int logged(const char *word) {
    char line[32];
    int n = 0;
    FILE *f = fopen(log_path, "r");
    while (f && fgets(line, sizeof line, f)) n += !strncmp(line, word, strlen(word));
    if (f) fclose(f);
    return n;
}
static int pixel(int x, int y, unsigned rgb) {
    char path[300];
    unsigned char p[4];
    snprintf(path, sizeof path, "%s.bgra", log_path);
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    int ok = !fseek(f, (y * 1280L + x) * 4, SEEK_SET) && fread(p, 1, 4, f) == 4;
    fclose(f);
    return ok && abs(p[2] - (int)(rgb >> 16)) + abs(p[1] - (int)(rgb >> 8 & 255)) + abs(p[0] - (int)(rgb & 255)) < 40;
}
/* Open, and drawn since: until then the file still holds the picture from before. */
static int showing(void) {
    char line[32] = "";
    if (logged("open") != logged("close") + logged("restore") + 1) return 0;
    FILE *f = fopen(log_path, "r");
    while (f && fgets(line, sizeof line, f)) {}
    if (f) fclose(f);
    return strncmp(line, "open", 4) != 0;
}

static void boot(char *data) {
    assert(mkdtemp(data));
    snprintf(log_path, sizeof log_path, "%s.log", data);
    setenv("FAKE_GFX", log_path, 1);
    module = cicfw_module_query();
    host = (CicFwHostV1){.abi_major = CICFW_MODULE_ABI_MAJOR, .struct_size = sizeof host, .refresh = refresh,
        .set_message = set_message,
        .log = log_line, .parcel_bytes = parcel_bytes,
        .enter_fullscreen = enter, .leave_fullscreen = leave, .request_leave_fullscreen = request,
        .hmi_screen = hmi_screen, .hmi_popup = hmi_popup,
        .dir = "tests/host", .data_dir = data, .gfx_library = "out/host-gfx.so", .spawn_logged = spawn_child};
    assert(module->init(NULL, &self));
    host.gfx_library = NULL; assert(module->init(&host, &self)); host.gfx_library = "out/host-gfx.so";
    host.struct_size = 8; assert(module->init(&host, &self)); host.struct_size = sizeof host;
    assert(!module->init(&host, &self));
}
/* The CIC restarts. Only files survive. */
static void restart_app(void) {
    pthread_mutex_lock(&runtime);
    module->shutdown(self);
    full = pending = native = asking = 0;
    language = 0;
    offered = host.capabilities;
    host.capabilities = 0;
    assert(!module->init(&host, &self));
    pthread_mutex_unlock(&runtime);
}
static void shutdown_app(const char *data) {
    char path[300];
    pthread_mutex_lock(&runtime);
    module->shutdown(self);
    pthread_mutex_unlock(&runtime);
    eventually(!rmdir(data));       /* both workers removed their folders */
    assert(logged("open") == logged("close") + logged("restore"));
    unlink(log_path);
    snprintf(path, sizeof path, "%s.bgra", log_path);
    unlink(path);
}
