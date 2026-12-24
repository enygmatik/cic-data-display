#include "adapters/os/os.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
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
#define bind test_bind
#endif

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

int os_data_folder(const char *path) { return !mkdir(path, 0700) || errno == EEXIST; }

int open_channel(const char *data, const char *prefix, const char *name, char *folder, size_t size, int room) {
    static unsigned count;
    static pthread_mutex_t counting = PTHREAD_MUTEX_INITIALIZER;
    struct sockaddr_un address;
    *folder = 0;
    if (!os_data_folder(data)) return -1;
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
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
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
