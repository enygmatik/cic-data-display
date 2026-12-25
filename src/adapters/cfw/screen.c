#include "adapters/cfw/app.h"
#include "adapters/os/os.h"
#include "ports/transport.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef HOST_TEST
extern ssize_t test_sendto(int, const void *, size_t, int, const struct sockaddr *, socklen_t);
#define sendto test_sendto
#endif

struct Renderer {
    pid_t pid;
    int fd, ready, visible;
    unsigned sent;
    char folder[128];
    struct ScreenMessage message;
};

static void close_renderer(struct Renderer *r) {
    static const char *const names[] = {SCREEN_APP, SCREEN_VIEW, NULL};
    close_channel(r->fd, r->folder, names);
    memset(r, 0, sizeof *r);
    r->fd = r->pid = -1;
}

static void renderer_path(const struct App *app, char *path, size_t size) { snprintf(path, size, "%s/renderer", app->dir); }

static int open_renderer(struct App *app, struct Renderer *r) {
    char path[400], parent[24];
    renderer_path(app, path, sizeof path);
    snprintf(parent, sizeof parent, "%lu", (unsigned long)getpid());
    r->fd = open_channel(app->data, "v", SCREEN_APP, r->folder, sizeof r->folder, SCREEN_ROOM);
    if (r->fd < 0) return -1;
    char *argv[] = {path, r->folder, app->gfx, parent, NULL};
    r->pid = app_spawn(app, path, argv);
    return r->pid > 0 ? 0 : -1;
}

static void restore_screen(struct App *app) {
    char path[400];
    renderer_path(app, path, sizeof path);
    char *argv[] = {path, SCREEN_RESTORE, app->gfx, NULL};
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

static unsigned failure(struct App *app) {
    pthread_mutex_lock(&app->lock);
    unsigned generation = app->generation;
    app->failed = 1;
    ui_home(&app->ui);
    if (app->front == SHOWN && !app->closed) leave(app);
    pthread_mutex_unlock(&app->lock);
    return generation;
}

static void show(struct App *app, struct Renderer *r) {
    struct sockaddr_un address;
    pthread_mutex_lock(&app->lock);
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
    snprintf(address.sun_path, sizeof address.sun_path, "%.90s/" SCREEN_VIEW, r->folder);
    if (sendto(r->fd, &r->message, sizeof r->message, 0, (struct sockaddr *)&address, sizeof address) !=
        (ssize_t)sizeof r->message) return;
    r->visible = visible;
    r->sent = revision;
}

void *app_screen_thread(void *arg) {
    struct App *app = arg;
    struct Renderer r = {0};
    unsigned tried = 0;
    r.fd = r.pid = -1;
    for (;;) {
        pthread_mutex_lock(&app->lock);
        while (!app->closed && r.pid <= 0 && (app->front != SHOWN || app->generation == tried))
            pthread_cond_wait(&app->wake, &app->lock);
        int closed = app->closed, idle = app->front != SHOWN && !app_recent(app);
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
        pause_ms(10);
    }
    stop_child(r.pid);
    close_renderer(&r);
    app_release(app);
    return NULL;
}
