#ifndef CIC_APP_H
#define CIC_APP_H
#include "core/ui.h"
#include <stdint.h>
#include <sys/types.h>

struct App;
struct Need {
    int run, page;
    unsigned mask;
};

int source_session(struct App *);

struct Need app_need(struct App *);
void app_publish(struct App *, const struct DashboardFrame *, unsigned capabilities, const char *identity);

void app_link(struct App *, enum Link);

const char *app_dir(const struct App *);
const char *app_data(const struct App *);
pid_t app_spawn(struct App *, const char *path, char *const argv[]);
void stop_child(pid_t);
uint32_t now_ms(void);
void pause_ms(unsigned ms);
int open_channel(const char *data, const char *prefix, const char *name, char *folder, size_t size);
void close_channel(int fd, const char *folder, const char *const *names);
#endif
