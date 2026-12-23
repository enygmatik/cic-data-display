/* Shared by the module adapter (app.c) and its data source (live.c). */
#ifndef CIC_APP_H
#define CIC_APP_H
#include "ui.h"
#include <sys/types.h>

struct App;
struct Need {
    int run, cadence;       /* run is 0 when the source must stop */
    unsigned mask;
};

/* The source. Called on its own thread whenever readings are needed, and returns
 * when they are not. Nonzero means failure: no retry until the user acts. */
int source_session(struct App *);

struct Need app_need(struct App *);
/* identity names the controller, or NULL when unknown or not applicable. */
void app_publish(struct App *, const struct DashboardFrame *, unsigned capabilities, const char *identity);

void app_link(struct App *, enum Link);

const char *app_dir(const struct App *);
const char *app_data(const struct App *);
pid_t app_spawn(struct App *, const char *path, char *const argv[]);
void stop_child(pid_t);
uint32_t now_ms(void);
void pause_ms(unsigned ms);
/* Creates data/<prefix>-<pid>-<n>/ and binds <folder>/<name>. Returns a nonblocking socket or -1. */
int open_channel(const char *data, const char *prefix, const char *name, char *folder, size_t size);
void close_channel(int fd, const char *folder, const char *const *names);
#endif
