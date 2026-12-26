#ifndef CIC_APP_H
#define CIC_APP_H
#include "core/ui.h"
#include "ports/source.h"
#include <cicfw/module.h>
#include <pthread.h>
#include <stdint.h>

enum Front { MENU, SHOWN, INTERRUPTED };

/* For the test in the car: how fresh the readings are, and what a refresh costs. */
struct Trial {
    uint32_t since;
    unsigned refreshes, longest;
    struct { uint32_t stamp; unsigned count, gap; } sensors[SENSOR_COUNT];
};

struct App {
    pthread_mutex_t lock;
    pthread_cond_t wake;
    const CicFwHostV1 *host;    /* only inside CFW callbacks, except for the copies below */
    void *ctx;
    void (*refresh)(void *);
    void (*request_leave)(void *);
    int (*spawn)(void *, const char *, char *const []);
    char dir[384], data[384], gfx[256];
    struct Ui ui;
    unsigned revision;
    unsigned generation;
    uint32_t keep_from;
    int watched;                            /* a BMW list of ours is open and in front */
    enum Front front;
    int leaving, failed, closed, threads;
    pthread_t reader;
    int loaded;
    int unsaved;
    struct Limit tried[SENSOR_COUNT];       /* the limits of the last save, whether it worked or not */
    int rewrite;                            /* the file had more in it than was loaded */
    int limits_unsaved;
    int refused;
    int enter_pending;
    int labelled;
    char identity[192];
    char sent[CICFW_ROWS_MAX][CICFW_ROW_MAX];       /* the rows CFW has, when it got them and how many it takes */
    int sent_count, room;
    uint32_t sent_at;
    struct Trial trial;
    char units[64];
};

int app_recent(const struct App *);
void app_release(struct App *);
void *app_source_thread(void *);
void *app_screen_thread(void *);
#endif
