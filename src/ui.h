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
enum UiPopup { UI_NONE, UI_ALERT, UI_OPTIONS, UI_INVALID, UI_SERVICE };
enum UiKey { UI_TURN, UI_PUSH, UI_BACK, UI_RIGHT };
enum UiField { UI_MAX_AT, UI_MAX_ON, UI_MIN_AT, UI_MIN_ON, UI_NOTIFY, UI_SAVE, UI_CANCEL, UI_FIELDS };

/* Plain data. Also the complete snapshot sent to the renderer. */
struct Ui {
    struct DashboardFrame now, peaks;
    struct Limit limits[SENSOR_COUNT], draft;
    unsigned char acknowledged[SENSOR_COUNT];
    int screen, page, focus, sensor;
    int editing, before;
    int popup, alert_sensor;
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
int ui_visible(const struct Ui *, int page, int sensors[SENSOR_COUNT]);
int ui_level(const struct Ui *, int sensor);    /* -1 below, 1 above, 0 otherwise */
int ui_enabled(const struct Ui *, int field);
int ui_step(int sensor);
#endif
