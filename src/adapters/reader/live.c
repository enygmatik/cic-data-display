#include "adapters/os/os.h"
#include "adapters/reader/telemetry.h"
#include "ports/source.h"
#include <n57/core.h>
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

/* Asked of the reader until it names the controller. After that the pages and limits decide.
 * The app has no RPM reading. It stays here because this request is kept as it was first sent. */
enum { FIRST_REQUEST = 1u << N57_RPM | 1u << N57_COOLANT | 1u << N57_OIL | 1u << N57_MAP | 1u << N57_BARO |
                       1u << N57_IAT | 1u << N57_EGT };

enum { SOCKET_ROOM = 4096 };

static void publish(struct App *app, const struct Telemetry *t) {
    struct DashboardFrame frame;
    app_link(app, t->link);
    telemetry_frame(t, now_ms(), &frame);
    app_publish(app, &frame, t->capabilities, t->identified ? t->identity : NULL);
}

int source_session(struct App *app) {
    static const char *const names[] = {"ui", "ctl", NULL};
    char run[96], path[400], parent[24], request[48] = "";
    struct sockaddr_un control;
    struct Telemetry samples;
    memset(&samples, 0, sizeof samples);
    samples.link = LINK_SEARCHING;
    app_link(app, samples.link);
    int fd = open_channel(app_data(app), "r", "ui", run, sizeof run, SOCKET_ROOM);
    pid_t pid = -1;
    int broken = 1;
    if (fd < 0) goto done;
    memset(&control, 0, sizeof control);
    control.sun_family = AF_UNIX;
    snprintf(control.sun_path, sizeof control.sun_path, "%s/ctl", run);
    snprintf(parent, sizeof parent, "%lu", (unsigned long)getpid());
    snprintf(path, sizeof path, "%s/n57-collect", app_dir(app));
    char *args[] = {path, run, (char *)app_data(app), (char *)app_dir(app), "--real", parent, NULL};
    if ((pid = app_spawn(app, path, args)) <= 0) goto done;

    uint32_t last_sent = now_ms() - 1000;
    for (;;) {
        struct Need need = app_need(app);
        if (!need.run) {
            broken = 0;
            break;
        }
        pid_t result = waitpid(pid, NULL, WNOHANG);
        if (result == pid || (result < 0 && errno == ECHILD)) {
            pid = -1;
            break;
        }
        uint32_t now = now_ms();
        char next[sizeof request];
        snprintf(next, sizeof next, "N57/1 PAGE %d %x 0", need.page ? N57_ENGINE : 0,
                 samples.identified ? need.mask : FIRST_REQUEST);
        if (strcmp(request, next)) {
            strcpy(request, next);
            last_sent = now - 1000;
        }
        if (now - last_sent >= 1000 &&
            sendto(fd, request, strlen(request), 0, (struct sockaddr *)&control, sizeof control) >= 0)
            last_sent = now;
        for (int i = 0; i < 128; ++i) {
            char packet[192];
            ssize_t n = recv(fd, packet, sizeof packet, 0);
            if (n < 0) break;
            /* Every accepted packet counts for the peaks. */
            if (telemetry_receive(&samples, packet, (size_t)n, now_ms())) publish(app, &samples);
        }
        publish(app, &samples);
        pause_ms(50);
    }
done:
    stop_child(pid);
    close_channel(fd, run, names);
    if (broken) app_link(app, LINK_STOPPED);
    return broken;
}
