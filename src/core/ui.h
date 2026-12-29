#ifndef CIC_UI_H
#define CIC_UI_H
#include "core/readings.h"

/* A reading above its maximum warns. One below its minimum is only marked. */
struct Limit {
    int min, max;
    unsigned char has_min, has_max;
};
enum UiScreen { UI_MENU, UI_DASH, UI_PEAKS, UI_ALERTS, UI_SENSOR, UI_VALUES, UI_SETTINGS };

enum Engine { ENGINE_UNKNOWN, ENGINE_DIESEL, ENGINE_TURBO, ENGINE_ASPIRATED };
enum { MAX_PLACES = 7, MENU_ROWS = 4, LEAST_ROWS = 10 };   /* Session peaks can take 10 */

/* How many pages of core/groups.def the app shows when CFW has no page with icons for them. The sensors
 * of the pages behind it are neither shown nor read. With more than one, the last row opens the next page. */
#ifndef PAGES_SHOWN
#define PAGES_SHOWN 1
#endif

/* Plain data. Every screen is a BMW list: a title and rows of text. */
struct Ui {
    struct DashboardFrame now, peaks;
    struct Limit limits[SENSOR_COUNT];
    unsigned char acknowledged[SENSOR_COUNT];
    int screen, page;
    int first;          /* the first sensor in Alerts, or the first value in a list of values */
    int sensor;         /* whose limits are being set */
    int minimum;        /* the list of values is for the minimum, not the maximum */
    int asking;         /* whether to turn service mode off */
    int engine;
    int menu_alert;     /* sensor + 1 behind the warning in the first row, or 0 */
    int listed, room;   /* the sensors or values in the last list, and the rows it could have */
    enum Link link;
    unsigned capabilities;
    uint32_t reset_at;
    int has_reset;
    int service;
    int reading;
    int categories;     /* this CFW has a page with icons, so Monitoring has all pages of the engine */
    int table;          /* Monitoring or Session peaks is open on that page: a tab in a row starts the second column */
};

void ui_new_session(struct Ui *);
void ui_sample(struct Ui *, const struct DashboardFrame *);
void ui_suspend(struct Ui *);
int ui_restore(struct Ui *, int id, struct Limit);
void ui_home(struct Ui *);
int ui_list(const struct Ui *);         /* a list of its own is open, not the menu */
void ui_title(const struct Ui *, char title[ROW_MAX]);
int ui_rows(struct Ui *, char rows[][ROW_MAX], int max);
void ui_select(struct Ui *, int row, uint32_t now);
void ui_category(struct Ui *, int page);     /* the page behind an icon of Monitoring */
void ui_answer(struct Ui *, int off);
unsigned ui_requested(const struct Ui *);

void ui_identify(struct Ui *, const char *identity, unsigned capabilities);
const char *ui_page_title(const struct Ui *, int page);
int ui_pages(const struct Ui *);
int ui_places(const struct Ui *, int page, int shows[MAX_PLACES]);
int ui_visible(const struct Ui *, int sensors[SENSOR_COUNT]);
int ui_level(const struct Ui *, int sensor);
int ui_step(int sensor);
#endif
