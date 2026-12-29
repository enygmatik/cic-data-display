#include "adapters/cfw/dashboard.h"
#include "adapters/cfw/app.h"
#include "adapters/os/os.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>

#ifdef HOST_TEST
extern const char *const test_folders[3];
#define PICTURES(app) "assets"
#define folders test_folders
#else
#define PICTURES(app) (app)->dir
/* BMW's pictures of every model, and where its program keeps the file of this car. */
static const char *const folders[3] = {"/mnt/hbdata/hmi/res", "/mnt/HBpersistence/rw", "/hbp/rw"};
#endif

/* CFW copies a picture when it gets it. */
struct Picture {
    const char *file;
    unsigned char bytes[12288];
    unsigned size;
};
static struct Picture engine[2] = {{.file = "engine-normal.png"}, {.file = "engine-red.png"}}, gauge = {.file = "gauge.png"};
/* A category has an icon by its title in core/groups.def, because an engine can lack one of them. */
static struct { const char *title; struct Picture pictures[2]; } icons[] = {
    {"Engine", {{.file = "icon-engine.png"}, {.file = "icon-engine-red.png"}}},
    {"Air and fuel", {{.file = "icon-air.png"}, {.file = "icon-air-red.png"}}},
    {"Filter", {{.file = "icon-filter.png"}, {.file = "icon-filter-red.png"}}},
};
enum { ICONS = sizeof icons / sizeof *icons };
_Static_assert((int)ICONS == (int)MAX_DASHBOARDS && (int)ICONS == (int)CICFW_DASH_ICONS,
               "the page has as many icons as Monitoring has categories");
_Static_assert((int)PICTURE_PLACES == (int)CICFW_DASH_PICTURE + 1, "app.h has a place for each picture of the page");

static void note(struct App *app, const char *text) {
    if (app->host->log) app->host->log(app->ctx, text);
}

/* Session peaks has a gauge and no icons. On Monitoring, red while a reading is above its maximum: the engine for
 * any of them, an icon for those of its category. */
static void choose(const struct App *app, const struct Picture *out[PICTURE_PLACES]) {
    int any = 0;
    if (app->ui.screen == UI_PEAKS) {
        for (int i = 0; i < ICONS; ++i) out[i] = NULL;
        out[CICFW_DASH_PICTURE] = gauge.size ? &gauge : NULL;
        return;
    }
    for (int i = 0; i < SENSOR_COUNT; ++i) any |= ui_level(&app->ui, i) > 0;
    out[CICFW_DASH_PICTURE] = engine[any].size ? &engine[any] : NULL;
    for (int page = 0; page < ICONS; ++page) {
        int list[MAX_PLACES], red = 0;
        for (int n = ui_places(&app->ui, page, list); n--;) red |= ui_level(&app->ui, list[n]) > 0;
        out[page] = NULL;
        for (int i = 0; i < ICONS; ++i)
            if (icons[i].pictures[red].size && !strcmp(icons[i].title, ui_page_title(&app->ui, page)))
                out[page] = &icons[i].pictures[red];
    }
}

static CicFwHmiImageV1 image(const struct Picture *p) {
    return p ? (CicFwHmiImageV1){p->bytes, p->size, 0} : (CicFwHmiImageV1){0};
}

int dashboard_open(struct App *app, const char *title) {
    const CicFwHostV1 *h = app->host;
    const struct Picture *now[PICTURE_PLACES];
    CicFwHmiDashboardV1 page = {.struct_size = sizeof page, .title = title, .columns = 2};
    if (!(h->capabilities & CICFW_HOST_CAP_HMI_DASHBOARD) || !OFFERS(h, hmi_dashboard_image) || !h->hmi_dashboard) return 0;
    choose(app, now);
    for (int i = 0; app->ui.screen == UI_DASH && i < ui_pages(&app->ui); ++i) {
        if (!now[i]) {
            note(app, "dashboard: the picture of an icon is missing, Monitoring stays a plain list");
            return 0;
        }
        page.icon[i] = (CicFwHmiIconV1){ui_page_title(&app->ui, i), image(now[i])};
    }
    page.picture = image(now[CICFW_DASH_PICTURE]);
    page.layout = now[CICFW_DASH_PICTURE] ? CICFW_DASH_PICTURE_LEFT : CICFW_DASH_LIST;
    if (h->hmi_dashboard(app->ctx, &page)) {
        note(app, "dashboard: refused by CFW, this screen stays a plain list");
        return 0;
    }
    if (!app->pictures_noted)
        for (int i = 0; i < 3; ++i) if (*app->pictures[i]) note(app, app->pictures[i]);
    app->pictures_noted = 1;
    memcpy(app->shown, now, sizeof app->shown);
    return 1;
}

static int due(const struct App *app, const struct Picture *now, int place) {
    return now && app->shown[place] && now != app->shown[place];
}

void dashboard_draw(struct App *app) {
    const struct Picture *now[PICTURE_PLACES];
    if (!app->ui.table) return;
    choose(app, now);
    for (int i = 0; i < PICTURE_PLACES; ++i) {
        CicFwHmiImageV1 next = image(now[i]);
        if (!due(app, now[i], i)) continue;
        app->shown[i] = now[i];
        app->host->hmi_dashboard_image(app->ctx, (uint32_t)i, &next);
    }
}

/* A reading can go above its maximum or back without a change in the rows of the open category. */
int dashboard_outdated(const struct App *app) {
    const struct Picture *now[PICTURE_PLACES];
    if (!app->watched || !app->ui.table) return 0;
    choose(app, now);
    for (int i = 0; i < PICTURE_PLACES; ++i) if (due(app, now[i], i)) return 1;
    return 0;
}

int dashboard_category(struct App *app, uint32_t action) {
    if (!app->ui.table || app->ui.screen != UI_DASH || action < CICFW_HMI_TOOL1 || action > CICFW_HMI_TOOL3) return 0;
    ui_category(&app->ui, (int)(action - CICFW_HMI_TOOL1));
    app->trial = (struct Trial){.since = now_ms()};
    return 1;
}

static void load(struct App *app, struct Picture *p) {
    char path[sizeof app->dir + 32];
    if (p->size) return;
    snprintf(path, sizeof path, "%s/%s", PICTURES(app), p->file);
    FILE *f = fopen(path, "rb");
    if (!f) return;
    size_t size = fread(p->bytes, 1, sizeof p->bytes, f);
    int whole = !ferror(f) && fgetc(f) == EOF;
    fclose(f);
    pthread_mutex_lock(&app->lock);
    p->size = whole ? (unsigned)size : 0;
    pthread_mutex_unlock(&app->lock);
}

/* Our own pictures. For the test in the car, also which files of BMW's models are there, without
 * "ResDB.vehicle-" and "argb8888-": only their names, for the log. */
void dashboard_load(struct App *app) {
    static const char start[] = "ResDB.vehicle-", format[] = "argb8888-";
    load(app, &gauge);
    for (int red = 0; red < 2; ++red) {
        load(app, &engine[red]);
        for (int i = 0; i < ICONS; ++i) load(app, &icons[i].pictures[red]);
    }
    for (int i = 0; i < 3; ++i) {
        char text[sizeof app->pictures[i]];
        size_t used = (size_t)snprintf(text, sizeof text, "pictures: %s", folders[i]);
        DIR *d = opendir(folders[i]);
        if (!d) used += (size_t)snprintf(text + used, sizeof text - used, " cannot be opened");
        for (struct dirent *e; d && (e = readdir(d));) {
            const char *name = e->d_name;
            if (strncmp(name, start, sizeof start - 1)) continue;
            name += sizeof start - 1;
            if (!strncmp(name, format, sizeof format - 1)) name += sizeof format - 1;
            if (used + strlen(name) + 2 > sizeof text) break;
            used += (size_t)snprintf(text + used, sizeof text - used, " %s", name);
        }
        if (d) closedir(d);
        pthread_mutex_lock(&app->lock);
        memcpy(app->pictures[i], text, sizeof text);
        pthread_mutex_unlock(&app->lock);
    }
}
