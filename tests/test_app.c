/* The app around its data source: adapter, renderer process and a fake overlay. */
#include "host/cfw.h"
#include <sys/stat.h>

#define ORANGE 0xff7a2fu
#define DASH_PAGE (pixel(182, 305, 0xf04a3a) && showing())      /* lit part of the boost dial */
#define LIST_PAGE (pixel(700, 166, ORANGE) || pixel(700, 63, ORANGE) || pixel(700, 114, ORANGE))

#define MENU_ROWS (!full && count == 4 && !strcmp(list[0], "Dash"))
#define MENU_ONLY (MENU_ROWS && !*label)

int main(void) {
    char data[] = "out/session-XXXXXX";
    boot(data);
    /* The unit setting is logged once per value, whatever its size. */
    unsigned char units[40] = {0, 1, 0xab};
    assert(((const CicFwDataModuleV1 *)module)->data_mask == CICFW_DATA_UNITS && module->struct_size == sizeof(CicFwDataModuleV1));
    parcel_size = 3;
    for (int i = 0; i < 2; ++i) module->event(self, CICFW_MOD_EV_DATA_UPDATE, 239, units);
    assert(log_lines == 1 && !strcmp(logged_text, "mmi.units size=3 bytes=0001ab"));
    parcel_size = 40; module->event(self, CICFW_MOD_EV_DATA_UPDATE, 239, units); assert(log_lines == 2);
    parcel_size = -1; module->event(self, CICFW_MOD_EV_DATA_UPDATE, 239, units); assert(log_lines == 2);
    /* Every open shows the BMW menu, whether or not CFW knows the language yet. */
    cic_language = 0;
    for (int i = 0; i < 2; ++i) { open_app(); assert(MENU_ONLY); }
    cic_language = 2;
    for (int i = 0; i < 3; ++i) { open_app(); assert(MENU_ONLY); }
    /* An old CFW without screens: said in the status label, never as a row. */
    choose_row(0); assert(MENU_ROWS && strstr(label, "newer CFW"));
    open_app(); assert(MENU_ROWS && strstr(label, "newer CFW"));
    offered = CICFW_HOST_CAP_KEY | CICFW_HOST_CAP_VISIBILITY;
    open_app(); assert(!full);
    choose_row(0); assert(full && !*label);
    eventually(DASH_PAGE);
    assert(renderers == 1 && logged("full") == 1);
    /* Turning changes the page and Back reaches the BMW menu, where it stays. */
    press_key(CICFW_KEY_CW, 1);
    eventually(!pixel(182, 305, 0xf04a3a));
    press_key(CICFW_KEY_UP, 1); assert(full);
    press_key(CICFW_KEY_BACK, 1);
    assert(MENU_ONLY && !strcmp(list[1], "Session peaks"));
    cic_language = 4; pthread_mutex_lock(&runtime); settle(); unlock(); assert(MENU_ONLY);
    eventually(!showing());
    choose_row(7); assert(!full);
    choose_row(2); assert(full); eventually(showing() && LIST_PAGE); assert(renderers == 1);
    press_key(CICFW_KEY_BACK, 1); eventually(!full && !showing());
    choose_row(1); eventually(showing() && !LIST_PAGE);
    press_key(CICFW_KEY_RIGHT, 1); eventually(pixel(700, 63, ORANGE));
    /* A camera view hides the overlay. It returns to the same place. */
    visible(0); eventually(!showing());
    visible(1); eventually(showing() && pixel(700, 63, ORANGE));
    /* MENU, then the app again: the menu, and every row still works. */
    visible(0); eventually(!showing());
    open_app(); assert(MENU_ONLY);
    choose_row(0); assert(full); eventually(DASH_PAGE);
    press_key(CICFW_KEY_PUSH, 1); assert(MENU_ONLY);
    open_app(); assert(MENU_ONLY);
    choose_row(0); assert(full); eventually(DASH_PAGE);
    /* A killed renderer: the screen is restored and the menu explains it. */
    int before = renderers;
    kill(last_renderer, SIGKILL);
    eventually(logged("restore") == 1 && !full);
    assert(renderers == before && MENU_ROWS && strstr(label, "Display failed"));
    choose_row(0); eventually(full && DASH_PAGE && renderers == before + 1);
    press_key(CICFW_KEY_BACK, 1); assert(MENU_ONLY);
    /* It cannot start at all: one attempt per user action, never a loop. */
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
    /* Service mode survives a restart. Choosing a screen then only asks about it. */
    press_key(CICFW_KEY_BACK, 1); choose_row(3); assert(full);
    press_key(CICFW_KEY_PUSH, 1); press_key(CICFW_KEY_BACK, 1);
    assert(MENU_ROWS && !strcmp(label, "Service mode is on"));
    char flag[64]; snprintf(flag, sizeof flag, "%s/service-mode", data);
    eventually(!access(flag, F_OK));
    restart_app(); open_app();
    eventually(MENU_ROWS && !strcmp(label, "Service mode is on"));
    for (int row = 0; row < 3; ++row) {
        choose_row(row); assert(full); eventually(showing() && pixel(700, 166, ORANGE));
        press_key(row ? CICFW_KEY_BACK : CICFW_KEY_PUSH, 1);        /* Keep on is selected first */
        assert(MENU_ROWS && !strcmp(label, "Service mode is on"));
    }
    choose_row(0); press_key(CICFW_KEY_CW, 1); press_key(CICFW_KEY_PUSH, 1); assert(full);
    eventually(DASH_PAGE); eventually(access(flag, F_OK));
    press_key(CICFW_KEY_BACK, 1); assert(MENU_ONLY);
    /* A disk that cannot be written: service mode still holds, and the label says so. */
    assert(!chmod(data, 0500));
    choose_row(3); press_key(CICFW_KEY_PUSH, 1); press_key(CICFW_KEY_BACK, 1);
    eventually(MENU_ROWS && strstr(label, "could not be saved"));
    assert(!chmod(data, 0700));
    choose_row(3); press_key(CICFW_KEY_PUSH, 1); press_key(CICFW_KEY_BACK, 1);
    eventually(MENU_ONLY);
    restart_app(); open_app(); for (int i = 0; i < 20; ++i) tick();
    assert(MENU_ONLY); choose_row(0); assert(full); eventually(DASH_PAGE);
    /* Shutdown with the overlay open closes it. */
    shutdown_app(data);
    puts("Adapter and renderer lifecycle passed");
    return 0;
}
