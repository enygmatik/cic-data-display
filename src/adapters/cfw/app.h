#ifndef CIC_APP_H
#define CIC_APP_H
#include "core/ui.h"
#include "ports/source.h"
#include <cicfw/module.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

/* For the test in the car: how fresh the readings are, and what a refresh costs. */
struct Trial {
    uint32_t since;
    unsigned refreshes, longest;
    struct { uint32_t stamp; unsigned count, gap; } sensors[SENSOR_COUNT];
};

enum { PICTURE_PLACES = MAX_DASHBOARDS + 1 };     /* an icon for each category, and the engine */

struct App {
    pthread_mutex_t lock;
    pthread_cond_t wake;
    const CicFwHostV1 *host;    /* only inside CFW callbacks, except for the copies below */
    void *ctx;
    void (*refresh)(void *);
    int (*spawn)(void *, const char *, char *const []);
    int (*notice)(void *, const CicFwNoticeV1 *);
    void (*log)(void *, const char *);
    char dir[384], data[384];
    struct Ui ui;
    int opened;                             /* since the start, and when it was last opened or left */
    uint32_t keep_from;
    uint32_t heard_at;                      /* the newest engine data, or the start of this session */
    int stopped;                            /* reading ended without data or by an error, and when */
    uint32_t stopped_at;
    int checking;                           /* this session only looks whether the engine answers again */
    unsigned checks;                        /* since the engine last answered, and when that was */
    uint32_t quiet_from;
    char warning[ROW_MAX];                  /* the text BMW's line has from us */
    int watched;                            /* a BMW list of ours is open and in front */
    int closed;
    pthread_t reader;
    int loaded;
    int unsaved;
    struct Limit tried[SENSOR_COUNT];       /* the limits of the last save, whether it worked or not */
    int rewrite;                            /* the file had more in it than is kept */
    int limits_unsaved;
    int refused;
    int labelled;
    char identity[192];
    char sent[CICFW_ROWS_MAX][CICFW_ROW_MAX];       /* the rows CFW has, when it got them and how many it takes */
    int sent_count, sent_screen, room;
    uint32_t sent_at;
    int moved;                              /* a row came or went while the driver looked, and when */
    uint32_t moved_at;
    struct Trial trial;
    char units[64];
    int reported;                           /* CFW said that the open list is in front, so it also says when it is not */
    uint32_t used_at;                       /* the last push */
    const void *shown[PICTURE_PLACES];      /* the pictures on the open page of Live Data */
    char pictures[3][240];
    int pictures_noted;
};

#define OFFERS(h, call) ((h)->struct_size >= offsetof(CicFwHostV1, call) + sizeof (h)->call && (h)->call)

int app_sent(struct App *, char rows[][CICFW_ROW_MAX], int count);
void app_used(struct App *);
void app_warn(struct App *);
void *app_source_thread(void *);
#endif
