#include "host/cfw.h"
#include <dirent.h>
#include <sys/stat.h>

#define ORANGE 0xff7a2fu
extern volatile int test_boost;
#define DASH_PAGE (pixel(182, 305, 0xf04a3a) && showing())      /* lit part of the boost dial */
#define SECOND_PAGE pixel(98, 436, ORANGE)      /* the 2 of "2/3" in the page hint */
#define LIST_PAGE (pixel(700, 166, ORANGE) || pixel(700, 63, ORANGE) || pixel(700, 114, ORANGE))

#define MENU_ROWS (!full && !native && count == 4 && !strcmp(list[0], "Dashboards"))
#define BASIC (CICFW_HOST_CAP_KEY | CICFW_HOST_CAP_VISIBILITY)
#define SERVICE_ON "Service mode: On. Engine reading is stopped"
#define MENU_ONLY (MENU_ROWS && !*label)

static int row_of(const char *text) {
    for (int i = 0; i < count; ++i) if (!strcmp(list[i], text)) return i;
    return -1;
}

static int renderer_folders(const char *data) {
    DIR *d = opendir(data);
    int n = 0;
    for (struct dirent *e; d && (e = readdir(d));) n += !strncmp(e->d_name, "v-", 2);
    if (d) closedir(d);
    return n;
}
static void answer_ignored(void) {
    pthread_mutex_lock(&runtime);
    module->event(self, CICFW_MOD_EV_ACTION, CICFW_HMI_POPUP_YES, NULL);
    render();
    unlock();
    assert(MENU_ONLY);
}

int main(void) {
    char data[] = "out/session-XXXXXX";
    boot(data);
    unsigned char units[40] = {0, 1, 0xab};
    assert(((const CicFwDataModuleV1 *)module)->data_mask == CICFW_DATA_UNITS && module->struct_size == sizeof(CicFwDataModuleV1));
    parcel_size = 3;
    for (int i = 0; i < 2; ++i) module->event(self, CICFW_MOD_EV_DATA_UPDATE, 239, units);
    assert(log_lines == 1 && !strcmp(logged_text, "mmi.units size=3 bytes=0001ab"));
    parcel_size = 40; module->event(self, CICFW_MOD_EV_DATA_UPDATE, 239, units); assert(log_lines == 2);
    parcel_size = -1; module->event(self, CICFW_MOD_EV_DATA_UPDATE, 239, units); assert(log_lines == 2);
    parcel_size = 3; assert(!module->event(self, CICFW_MOD_EV_DATA_UPDATE, 238, units) && log_lines == 2);
    for (int i = 0; i < 3; ++i) { open_app(); assert(MENU_ONLY); }
    choose_row(0); assert(MENU_ROWS && strstr(label, "newer CFW"));
    open_app(); assert(MENU_ROWS && strstr(label, "newer CFW"));
    offered = BASIC;
    open_app(); assert(!full);
    for (int row = 2; row < 4; ++row) { choose_row(row); assert(MENU_ROWS && strstr(label, "newer CFW")); }
    offered = BASIC | CICFW_HOST_CAP_HMI_SCREEN | CICFW_HOST_CAP_HMI_POPUP;
    open_app(); assert(MENU_ROWS);
    choose_row(0); assert(full && !*label);
    eventually(DASH_PAGE);
    assert(renderers == 1 && logged("full") == 1);
    /* A reading that changes while nothing else does still reaches the screen. */
    test_boost = 0; eventually(!pixel(182, 305, 0xf04a3a));
    test_boost = 84; eventually(DASH_PAGE);
    press_key(CICFW_KEY_RIGHT, 1); eventually(!pixel(182, 305, 0xf04a3a));
    press_key(CICFW_KEY_LEFT, 1); eventually(DASH_PAGE);
    press_key(CICFW_KEY_LEFT, 1); eventually(!pixel(182, 305, 0xf04a3a));
    press_key(CICFW_KEY_UP, 1); assert(full);
    press_key(CICFW_KEY_BACK, 1);
    assert(MENU_ONLY && !strcmp(list[1], "Session peaks"));
    eventually(!showing());
    choose_row(7); assert(!full);
    choose_row(2); assert(!full && native && !strcmp(title, "Alerts") && !*note && !strcmp(list[0], "Boost: Off"));
    assert(count == 17 && !strcmp(list[16], "Since regen: Off"));
    for (int i = 0; i < 20; ++i) tick();
    assert(!showing() && !full && native && renderers == 1);
    back_list(); assert(MENU_ONLY);
    choose_row(2); int coolant = row_of("Coolant: Off");
    choose_row(coolant); assert(full && !native); eventually(showing() && LIST_PAGE);
    press_key(CICFW_KEY_PUSH, 1); press_key(CICFW_KEY_CW, 3); press_key(CICFW_KEY_PUSH, 1);
    assert(MENU_ONLY); eventually(!showing());
    choose_row(2); assert(native && row_of("Coolant: max 92 °C") == coolant);
    choose_row(coolant); eventually(showing() && LIST_PAGE); press_key(CICFW_KEY_BACK, 1); assert(MENU_ONLY); eventually(!showing());
    choose_row(1); eventually(showing() && !LIST_PAGE); assert(!SECOND_PAGE);
    press_key(CICFW_KEY_RIGHT, 1); eventually(SECOND_PAGE);
    assert(full && !LIST_PAGE);
    press_key(CICFW_KEY_PUSH, 1); eventually(pixel(700, 63, ORANGE));
    visible(0); eventually(!showing());
    visible(1); eventually(showing() && pixel(700, 63, ORANGE));
    visible(0); eventually(!showing());
    open_app(); assert(MENU_ONLY);
    choose_row(0); assert(full); eventually(DASH_PAGE);
    press_key(CICFW_KEY_BACK, 1); assert(MENU_ONLY);
    open_app(); assert(MENU_ONLY);
    choose_row(0); assert(full); eventually(DASH_PAGE);
    int before = renderers;
    kill(last_renderer, SIGKILL);
    eventually(logged("restore") == 1 && !full);
    assert(renderers == before && MENU_ROWS && strstr(label, "Display failed"));
    choose_row(0); eventually(full && DASH_PAGE && renderers == before + 1);
    press_key(CICFW_KEY_BACK, 1); assert(MENU_ONLY);
    choose_row(0); eventually(DASH_PAGE);
    no_renderer = 1;
    kill(last_renderer, SIGKILL); eventually(!full && strstr(label, "Display failed"));
    before = renderers;
    choose_row(0); eventually(!full && strstr(label, "Display failed"));
    for (int i = 0; i < 20; ++i) tick();
    assert(!full && renderers == before);
    no_renderer = 0;
    open_app(); assert(MENU_ROWS && strstr(label, "Display failed"));
    choose_row(0); assert(full && !*label); eventually(renderers == before + 1);
    for (int i = 0; i < 30; ++i) tick();
    press_key(CICFW_KEY_BACK, 1); choose_row(3);
    assert(!full && native && !strcmp(title, "Settings") && !*note && !strcmp(list[0], "Service mode: Off"));
    choose_row(0); assert(native && count == 1 && !strncmp(list[0], "Service mode: On", 16));
    eventually(!strcmp(list[0], SERVICE_ON));
    back_list();
    assert(MENU_ROWS && !strcmp(label, "Service mode is on"));
    char flag[64]; snprintf(flag, sizeof flag, "%s/service-mode", data);
    eventually(!access(flag, F_OK));
    restart_app(); open_app();
    eventually(MENU_ROWS && !strcmp(label, "Service mode is on"));
    for (int row = 0; row < 3; ++row) {
        choose_row(row); assert(asking && !full && !native);
        assert(!strcmp(question, "Service mode|Service mode is on. Turn it off?|Turn off|Keep on"));
        answer(0);
        assert(MENU_ROWS && !strcmp(label, "Service mode is on"));
    }
    choose_row(1); answer(1); assert(MENU_ONLY); eventually(access(flag, F_OK));
    answer_ignored();
    choose_row(0); assert(full); eventually(DASH_PAGE);
    press_key(CICFW_KEY_BACK, 1); assert(MENU_ONLY);
    assert(!chmod(data, 0500));
    choose_row(3); choose_row(0); back_list();
    eventually(MENU_ROWS && strstr(label, "could not be saved"));
    assert(!chmod(data, 0700));
    choose_row(3); choose_row(0); back_list();
    eventually(MENU_ONLY);
    restart_app(); open_app(); for (int i = 0; i < 20; ++i) tick();
    assert(MENU_ONLY); choose_row(0); assert(full); eventually(DASH_PAGE);
    eventually(renderer_folders(data) == 1);
    shutdown_app(data);
    puts("Adapter and renderer lifecycle passed");
    return 0;
}
