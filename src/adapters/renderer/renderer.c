#include "drawing/canvas.h"
#include "drawing/draw.h"
#include "ports/transport.h"
#include <cicfw/gfx.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t stopped;
static void on_signal(int signal) { (void)signal; stopped = 1; }

static const CicFwGfxV1 *provider(const char *path) {
    void *library = dlopen(path, RTLD_NOW);
    if (!library) {
        fprintf(stderr, "Graphics library: %s\n", dlerror());
        return NULL;
    }
    CicFwGfxQueryFn query;
    *(void **)&query = dlsym(library, CICFW_GFX_QUERY_SYMBOL);
    const CicFwGfxV1 *gfx = query ? query() : NULL;
    if (gfx && gfx->abi_major == CICFW_GFX_ABI_MAJOR && gfx->struct_size >= CICFW_GFX_BASE_SIZE &&
        gfx->open && gfx->present && gfx->close && gfx->restore) return gfx;
    fprintf(stderr, "Unsupported graphics library\n");
    return NULL;
}

static struct {
    const CicFwGfxV1 *gfx;
    void *overlay;
    unsigned char *pixels, *shown;
    int width, height, full;
} view;

static int show(void) {
    int width = WIDTH, height = HEIGHT;
    if (view.gfx->open(&view.overlay, &width, &height) || !view.overlay) return -1;
    if (width <= 0 || width > 4096 || height <= 0 || height > 2160) return -1;
    if (width != view.width || height != view.height) {
        free(view.pixels);
        free(view.shown);
        view.pixels = malloc((size_t)width * (size_t)height * 4);
        view.shown = malloc((size_t)width * (size_t)height * 4);
        view.width = width;
        view.height = height;
        if (!view.pixels || !view.shown) return -1;
    }
    view.full = 1;
    fprintf(stderr, "screen: overlay %dx%d\n", width, height);
    return 0;
}

static int hide(void) {
    void *overlay = view.overlay;
    view.overlay = NULL;
    return overlay ? view.gfx->close(overlay) : 0;
}

static struct { unsigned frames, draw, send, slowest; unsigned long pixels; uint32_t since; } speed;

static uint32_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)ts.tv_sec * 1000u + (uint32_t)ts.tv_nsec / 1000000u;
}

static void report(uint32_t now) {
    if (now - speed.since < 5000) return;
    if (speed.frames)
        fprintf(stderr, "screen: frames=%u in %u ms, draw=%u send=%u slowest=%u ms, pixels=%lu per frame\n",
                speed.frames, (unsigned)(now - speed.since), speed.draw / speed.frames, speed.send / speed.frames,
                speed.slowest, speed.pixels / speed.frames);
    memset(&speed, 0, sizeof speed);
    speed.since = now;
}

/* A full frame takes about a second on a CIC, so only the changed areas are sent. */
static int present(const struct Ui *ui, const char *clock) {
    size_t stride = (size_t)view.width * 4;
    uint32_t start = now_ms();
    if (!speed.frames) speed.since = start;
    struct Area areas[MAX_AREAS];
    int result = 0, n = 0;
    draw_ui(ui, clock, view.pixels, view.width, view.height);
    int partial = !view.full && view.gfx->struct_size >= CICFW_GFX_RECT_SIZE && view.gfx->present_rect;
    if (!view.full && !(n = changed_areas(view.shown, view.pixels, view.width, view.height, areas))) return 0;
    uint32_t drawn = now_ms();
    if (partial) {
        for (int i = 0; i < n && !result; ++i) {
            const struct Area *a = &areas[i];
            result = view.gfx->present_rect(view.overlay, view.pixels + (size_t)a->y * stride + (size_t)a->x * 4,
                                            (unsigned)stride, a->x, a->y, a->width, a->height);
            speed.pixels += (unsigned long)a->width * (unsigned long)a->height;
        }
    } else {
        result = view.gfx->present(view.overlay, view.pixels, (unsigned)stride);
        speed.pixels += (unsigned long)view.width * (unsigned long)view.height;
    }
    uint32_t sent = now_ms();
    ++speed.frames;
    speed.draw += drawn - start;
    speed.send += sent - drawn;
    if (sent - start > speed.slowest) speed.slowest = sent - start;
    unsigned char *swap = view.shown;
    view.shown = view.pixels;
    view.pixels = swap;
    view.full = 0;
    return result;
}

static const char *clock_text(char text[6]) {
    time_t now = time(NULL);
    struct tm *local = localtime(&now);
    /* The head unit starts in the past until its clock is set. */
    if (!local || local->tm_year < 124) return NULL;
    strftime(text, 6, "%H:%M", local);
    return text;
}

int main(int argc, char **argv) {
    static struct ScreenMessage message, latest;
    static struct Ui inputs, drawn;
    struct sockaddr_un address;
    if (argc == 3 && !strcmp(argv[1], SCREEN_RESTORE)) {
        const CicFwGfxV1 *gfx = provider(argv[2]);
        return !gfx || gfx->restore() ? 4 : 0;
    }
    if (argc < 4) return 2;
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    signal(SIGPIPE, SIG_IGN);
    pid_t parent = (pid_t)strtol(argv[3], NULL, 10);
    if (!(view.gfx = provider(argv[2]))) return 3;
    int fd;
    memset(&address, 0, sizeof address);
    address.sun_family = AF_UNIX;
#ifdef HOST_TEST
    if (argc > 4) fd = atoi(argv[4]);
    else
#endif
    {
        int room = SCREEN_ROOM;
        fd = socket(AF_UNIX, SOCK_DGRAM, 0);
        setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &room, sizeof room);
        snprintf(address.sun_path, sizeof address.sun_path, "%s/" SCREEN_VIEW, argv[1]);
        if (fd < 0 || bind(fd, (struct sockaddr *)&address, sizeof address)) return 5;
        snprintf(address.sun_path, sizeof address.sun_path, "%s/" SCREEN_APP, argv[1]);
        if (connect(fd, (struct sockaddr *)&address, sizeof address)) return 5;
    }
    fcntl(fd, F_SETFL, O_NONBLOCK);

    int heard = 0, failed = 0;
    char shown_clock[6] = "", clock[6] = "";
    while (!stopped && !failed && getppid() == parent) {
        unsigned char ready = REPLY_READY;
        if (!heard) send(fd, &ready, 1, 0);
        fd_set readers;
        FD_ZERO(&readers);
        FD_SET(fd, &readers);
        struct timeval wait = {0, 100000};
        select(fd + 1, &readers, NULL, NULL, &wait);
        int fresh = 0, hidden_in_batch = 0;
        ssize_t n;
        while ((n = recv(fd, &message, sizeof message, 0)) > 0) {
            if (n != (ssize_t)sizeof message || message.version != SCREEN_VERSION || message.size != sizeof message) {
                failed = 6;
                break;
            }
            heard = fresh = 1;
            if (!message.visible) hidden_in_batch = 1;
            latest = message;
        }
        if (failed) break;
        if (hidden_in_batch && hide()) failed = 4;
        if (!failed && latest.visible && !view.overlay && show()) failed = 4;
        if (failed || !view.overlay) continue;
        const char *text = clock_text(clock);
        if (!fresh && !strcmp(text ? text : "", shown_clock)) continue;
        draw_inputs(&latest.ui, &inputs);
        if (!view.full && !strcmp(text ? text : "", shown_clock) && !memcmp(&inputs, &drawn, sizeof inputs)) {
            report(now_ms());
            continue;
        }
        memcpy(&drawn, &inputs, sizeof drawn);
        strcpy(shown_clock, text ? text : "");
        uint32_t start = now_ms();
        if (present(&latest.ui, text)) failed = 4;
        uint32_t end = now_ms(), rest = end - start;
        report(end);
        /* Leave half of the CPU to the CIC. Its diagnosis service stops answering otherwise. */
        if (rest > 500) rest = 500;
        struct timespec pause = {0, (long)rest * 1000000L};
        nanosleep(&pause, NULL);
    }
    if (hide()) failed = 4;
    free(view.pixels);
    free(view.shown);
    return failed;
}
