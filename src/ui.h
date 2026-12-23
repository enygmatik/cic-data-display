/* Navigation, limits and alerts. No drawing, no I/O, no runtime imports.
 * The menu, Alerts and Settings are BMW lists. The service question is a BMW popup. The rest is drawn. */
#ifndef CIC_UI_H
#define CIC_UI_H
#include "readings.h"

/* Limits use the same fixed point as readings, always in degrees C. */
struct Limit {
    int min, max;
    unsigned char has_min, has_max, alert;
};
enum UiScreen { UI_MENU, UI_DASH, UI_PEAKS, UI_ALERTS, UI_EDITOR, UI_SETTINGS };
enum UiPopup { UI_NONE, UI_ALERT, UI_OPTIONS, UI_INVALID, UI_SERVICE, UI_PICKER };
enum UiKey { UI_TURN, UI_PUSH, UI_BACK, UI_RIGHT, UI_LEFT };
enum UiField { UI_MAX_AT, UI_MAX_ON, UI_MIN_AT, UI_MIN_ON, UI_NOTIFY, UI_SAVE, UI_CANCEL, UI_FIELDS };

/* A dashboard page is a row of places: seven on the first page, six on the others.
 * The second place of the first page is the dial. */
enum { MAX_PLACES = 7, DIAL_PLACE = 1 };
/* What a place shows or a picker row offers, besides a sensor. A heading is UI_HEADING minus its page. */
enum { UI_EMPTY = -1, UI_RESET = -2, UI_HEADING = -3 };
enum { UI_PICKER_ROWS = SENSOR_COUNT + MAX_DASHBOARDS + 2, UI_ARRANGEMENT = 1024 };
/* A sensor that reads well on the dial, with the reading at the end of its scale. */
struct Dial {
    int sensor, full;
    const char *numbers[5], *unit;
};

/* Plain data. Also the complete snapshot sent to the renderer. */
struct Ui {
    struct DashboardFrame now, peaks;
    struct Limit limits[SENSOR_COUNT], draft;
    unsigned char acknowledged[SENSOR_COUNT];
    int screen, page, focus, sensor;
    int editing, before;
    int popup, alert_sensor;
    unsigned char places[MAX_DASHBOARDS][MAX_PLACES];   /* 0: the page's own sensor. See ui.c */
    int slot, choice;   /* the picker: the place it fills, and the row it is on */
    struct DashboardFrame held;     /* the readings drawn behind the picker */
    int menu_alert;     /* sensor + 1 behind the first row of a BMW list, or 0 */
    int listed;         /* sensors in the Alerts list as last given to CFW, from focus on */
    int recorded;       /* a log viewed on the computer: show every sensor. Never set in the car */
    enum Link link;
    unsigned capabilities;
    uint32_t reset_at;
    int has_reset;
    int service;        /* service mode: the engine reader must not run */
    int reading;        /* the engine reader is running or still stopping */
};

void ui_new_session(struct Ui *);   /* different controller: drop its history */
int ui_sample(struct Ui *, const struct DashboardFrame *);  /* nonzero if the display changed */
void ui_suspend(struct Ui *);       /* readings are no longer current */
void ui_service(struct Ui *, int on);    /* the saved service mode */
void ui_key(struct Ui *, enum UiKey, int steps, uint32_t now);
int ui_fullscreen(const struct Ui *);        /* a drawn screen is wanted */
int ui_list(const struct Ui *);              /* a BMW list screen is wanted: Alerts or Settings */
const char *ui_title(const struct Ui *);     /* of that list screen */
int ui_rows(struct Ui *, char rows[][CICFW_ROW_MAX], int max);  /* the BMW list in front */
void ui_select(struct Ui *, int row);
void ui_answer(struct Ui *, int off);        /* the service question: turn it off, or keep it on */
unsigned ui_requested(const struct Ui *);

int ui_supported(const struct Ui *, int sensor);
int ui_visible(const struct Ui *, int sensors[SENSOR_COUNT]);       /* every sensor the car has */
/* The places of a page in the order the frame visits them: a sensor or UI_EMPTY. */
int ui_places(const struct Ui *, int page, int shows[MAX_PLACES]);
/* The rows of the open picker, the row it is on, and what its place shows now. */
int ui_picker(const struct Ui *, int rows[UI_PICKER_ROWS], int *cursor, int *shows);
const struct Dial *ui_dial(int sensor);     /* NULL for a sensor the dial cannot show */
/* The arrangement as text, for a file: a line per page and a comma between places. */
int ui_arrangement(const struct Ui *, char text[UI_ARRANGEMENT]);
void ui_arrange(struct Ui *, const char *text);
int ui_level(const struct Ui *, int sensor);    /* -1 below, 1 above, 0 otherwise */
int ui_enabled(const struct Ui *, int field);
int ui_step(int sensor);
#endif
