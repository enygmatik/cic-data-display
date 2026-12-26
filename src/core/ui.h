#ifndef CIC_UI_H
#define CIC_UI_H
#include "core/readings.h"

struct Limit {
    int min, max;
    unsigned char has_min, has_max, alert;
};
enum UiScreen { UI_MENU, UI_DASH, UI_PEAKS, UI_ALERTS, UI_EDITOR, UI_SETTINGS };
enum UiPopup { UI_NONE, UI_ALERT, UI_OPTIONS, UI_INVALID, UI_SERVICE };
enum UiKey { UI_TURN, UI_PUSH, UI_BACK, UI_RIGHT, UI_LEFT };
enum UiField { UI_MAX_AT, UI_MAX_ON, UI_MIN_AT, UI_MIN_ON, UI_NOTIFY, UI_SAVE, UI_CANCEL, UI_FIELDS };

enum Engine { ENGINE_UNKNOWN, ENGINE_DIESEL, ENGINE_TURBO, ENGINE_ASPIRATED };
enum { MAX_PLACES = 7, MENU_ROWS = 4 };

/* How many pages of core/groups.def the app shows. The sensors of the pages behind it are neither
 * shown nor read. With more than one, the last row of the dashboard opens the next page. */
#ifndef PAGES_SHOWN
#define PAGES_SHOWN 1
#endif

/* Plain data. Also the complete snapshot sent to the renderer. */
struct Ui {
    struct DashboardFrame now, peaks;
    struct Limit limits[SENSOR_COUNT], draft;
    unsigned char acknowledged[SENSOR_COUNT];
    int screen, page, focus, sensor;
    int editing, before;
    int popup, alert_sensor;
    int engine;
    int menu_alert;     /* sensor + 1 behind the first row of a BMW list, or 0 */
    int listed;
    enum Link link;
    unsigned capabilities;
    uint32_t reset_at;
    int has_reset;
    int service;
    int reading;
};

void ui_new_session(struct Ui *);
int ui_sample(struct Ui *, const struct DashboardFrame *);
void ui_suspend(struct Ui *);
void ui_service(struct Ui *, int on);
int ui_restore(struct Ui *, int id, struct Limit);
void ui_home(struct Ui *);
void ui_key(struct Ui *, enum UiKey, int steps, uint32_t now);
int ui_fullscreen(const struct Ui *);
int ui_list(const struct Ui *);
const char *ui_title(const struct Ui *);
const char *ui_link_text(const struct Ui *);     /* why there is no engine data, or "" */
int ui_rows(struct Ui *, char rows[][ROW_MAX], int max);
void ui_select(struct Ui *, int row);
void ui_answer(struct Ui *, int off);
unsigned ui_requested(const struct Ui *);

int ui_identify(struct Ui *, const char *identity, unsigned capabilities);
const char *ui_page_title(const struct Ui *, int page);
int ui_pages(const struct Ui *);
int ui_places(const struct Ui *, int page, int shows[MAX_PLACES]);
int ui_visible(const struct Ui *, int sensors[SENSOR_COUNT]);
int ui_level(const struct Ui *, int sensor);
int ui_enabled(const struct Ui *, int field);
int ui_step(int sensor);
#endif
