#ifndef CIC_OS_H
#define CIC_OS_H
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

uint32_t now_ms(void);
void pause_ms(unsigned ms);
/* A condition whose timed waits follow the clock of now_ms: the CIC changes its date. */
int os_cond_init(pthread_cond_t *);
void os_cond_wait_ms(pthread_cond_t *, pthread_mutex_t *, uint32_t ms);
void stop_child(pid_t);
int os_data_folder(const char *path);
/* A datagram socket bound to name, in a new folder under data. room is the size of its send buffer. */
int open_channel(const char *data, const char *prefix, const char *name, char *folder, size_t size, int room);
void close_channel(int fd, const char *folder, const char *const *names);
#endif
