#ifndef CIC_SOURCE_H
#define CIC_SOURCE_H
#include "core/readings.h"
#include <sys/types.h>

/* What the module and the reader of engine data ask of each other. */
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
#endif
