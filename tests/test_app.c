/* The app around its data source: adapter, renderer process and a fake overlay. */
#include "host/cfw.h"
#include <dirent.h>
#include <sys/stat.h>

#define ORANGE 0xff7a2fu
#define DASH_PAGE (pixel(182, 305, 0xf04a3a) && showing())      /* lit part of the boost dial */
#define BOOST_DIAL pixel(243, 150, 0xf04a3a)     /* lit at 0.84 bar, dark at 2450 RPM */
#define LIST_PAGE (pixel(700, 166, ORANGE) || pixel(700, 63, ORANGE) || pixel(700, 114, ORANGE))

#define MENU_ROWS (!full && !native && count == 4 && !strcmp(list[0], "Dashboards"))
#define BASIC (CICFW_HOST_CAP_KEY | CICFW_HOST_CAP_VISIBILITY)
#define SERVICE_ON "Service mode: On. Engine reading is stopped"
#define MENU_ONLY (MENU_ROWS && !*label)

/* The row with this text, or -1. */
static int row_of(const char *text) {
    for (int i = 0; i < count; ++i) if (!strcmp(list[i], text)) return i;
    return -1;
}

static char places[64];     /* the file with the arrangement */
static void write_places(const char *text) {
    FILE *f = fopen(places, "w");
    assert(f && fputs(text, f) >= 0 && !fclose(f));
}
static int saved(const char *text) {
    char found[64] = "";
    FILE *f = fopen(places, "r");
    size_t n = f ? fread(found, 1, sizeof found - 1, f) : 0;
    if (f) fclose(f);
    found[n] = 0;
    return f && !strcmp(found, text);
}
/* Renderer folders in the data folder. An app that was shut down removes its own a moment later. */
static int channels(const char *data) {
    DIR *d = opendir(data);
    int n = 0;
    for (struct dirent *e; d && (e = readdir(d));) n += !strncmp(e->d_name, "v-", 2);
    if (d) closedir(d);
    return n;
}
/* Puts Engine on the dial, from the first place of the first page. */
static void engine_on_dial(void) {
    press_key(CICFW_KEY_CW, 1); press_key(CICFW_KEY_PUSH, 1); eventually(pixel(700, 63, ORANGE));
    press_key(CICFW_KEY_CW, 1); press_key(CICFW_KEY_PUSH, 1); eventually(DASH_PAGE && !BOOST_DIAL);
}
/* Reset this page is one click back from the first sensor. */
static void reset_page(void) {
    press_key(CICFW_KEY_PUSH, 1); eventually(pixel(700, 114, ORANGE));
    press_key(CICFW_KEY_CCW, 1); press_key(CICFW_KEY_PUSH, 1); eventually(DASH_PAGE && BOOST_DIAL);
}

/* An answer without a question changes nothing. */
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
    /* A CFW before 0.9.1 draws our screens, but has no list screen and no popup. */
    offered = BASIC;
    open_app(); assert(!full);
    for (int row = 2; row < 4; ++row) { choose_row(row); assert(MENU_ROWS && strstr(label, "newer CFW")); }
    offered = BASIC | CICFW_HOST_CAP_HMI_SCREEN | CICFW_HOST_CAP_HMI_POPUP;
    open_app(); assert(MENU_ROWS);
    choose_row(0); assert(full && !*label);
    eventually(DASH_PAGE);
    assert(renderers == 1 && logged("full") == 1);
    /* Tilting changes the page, both ways, and Back reaches the BMW menu, where it stays. */
    press_key(CICFW_KEY_RIGHT, 1); eventually(!pixel(182, 305, 0xf04a3a));
    press_key(CICFW_KEY_LEFT, 1); eventually(DASH_PAGE);
    press_key(CICFW_KEY_LEFT, 1); eventually(!pixel(182, 305, 0xf04a3a));
    press_key(CICFW_KEY_UP, 1); assert(full);
    press_key(CICFW_KEY_BACK, 1);
    assert(MENU_ONLY && !strcmp(list[1], "Session peaks"));
    cic_language = 4; pthread_mutex_lock(&runtime); settle(); unlock(); assert(MENU_ONLY);
    eventually(!showing());
    choose_row(7); assert(!full);
    /* Alerts is CFW's list screen. Nothing is drawn over it, and Back returns to the menu. */
    choose_row(2); assert(!full && native && !strcmp(title, "Alerts") && !*note && !strcmp(list[0], "Exhaust: Off"));
    assert(count == 31 && !strcmp(list[30], "More sensors"));
    for (int i = 0; i < 20; ++i) tick();
    assert(!showing() && !full && native && renderers == 1);
    choose_row(30); assert(native && !strcmp(list[count - 1], "First sensors"));
    back_list(); assert(MENU_ONLY);
    /* A sensor closes the list first, then the drawn setup opens. Leaving it ends on the menu. */
    choose_row(2); int coolant = row_of("Coolant: Off");
    choose_row(coolant); assert(full && !native); eventually(showing() && LIST_PAGE);
    press_key(CICFW_KEY_PUSH, 1); press_key(CICFW_KEY_CW, 3); press_key(CICFW_KEY_PUSH, 1);
    assert(MENU_ONLY); eventually(!showing());
    choose_row(2); assert(native && row_of("Coolant: max 92 °C") == coolant);
    choose_row(coolant); eventually(showing() && LIST_PAGE); press_key(CICFW_KEY_BACK, 1); assert(MENU_ONLY); eventually(!showing());
    choose_row(1); eventually(showing() && !LIST_PAGE);
    /* On Session peaks tilting changes the page too, and Push opens Options. */
    press_key(CICFW_KEY_RIGHT, 1); for (int i = 0; i < 20; ++i) tick();
    assert(full && !LIST_PAGE);
    press_key(CICFW_KEY_PUSH, 1); eventually(pixel(700, 63, ORANGE));
    /* A camera view hides the overlay. It returns to the same place. */
    visible(0); eventually(!showing());
    visible(1); eventually(showing() && pixel(700, 63, ORANGE));
    /* MENU, then the app again: the menu, and every row still works. */
    visible(0); eventually(!showing());
    open_app(); assert(MENU_ONLY);
    choose_row(0); assert(full); eventually(DASH_PAGE);
    press_key(CICFW_KEY_BACK, 1); assert(MENU_ONLY);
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
    press_key(CICFW_KEY_BACK, 1); choose_row(3);
    assert(!full && native && !strcmp(title, "Settings") && !*note && !strcmp(list[0], "Service mode: Off"));
    choose_row(0); assert(native && count == 1 && !strncmp(list[0], "Service mode: On", 16));
    eventually(!strcmp(list[0], SERVICE_ON));       /* redrawn when the reader has stopped */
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
    /* A disk that cannot be written: service mode still holds, and the label says so. */
    assert(!chmod(data, 0500));
    choose_row(3); choose_row(0); back_list();
    eventually(MENU_ROWS && strstr(label, "could not be saved"));
    assert(!chmod(data, 0700));
    choose_row(3); choose_row(0); back_list();
    eventually(MENU_ONLY);
    restart_app(); open_app(); for (int i = 0; i < 20; ++i) tick();
    assert(MENU_ONLY); choose_row(0); assert(full); eventually(DASH_PAGE);
    /* A sensor put in a place is on the disk at once, and a restart shows it again. */
    snprintf(places, sizeof places, "%s/dashboards", data);
    assert(BOOST_DIAL && access(places, F_OK));
    engine_on_dial(); assert(full);
    eventually(saved(",Engine\n\n\n"));
    restart_app(); open_app(); choose_row(0); eventually(DASH_PAGE && !BOOST_DIAL);
    /* A name this version does not know leaves its place as delivered. The others apply. */
    write_places("Nonsense,Engine\n");
    restart_app(); open_app(); choose_row(0); eventually(DASH_PAGE && !BOOST_DIAL);
    reset_page(); eventually(saved("\n\n\n"));
    restart_app(); open_app(); choose_row(0); eventually(DASH_PAGE && BOOST_DIAL);
    write_places("");
    restart_app(); open_app(); choose_row(0); eventually(DASH_PAGE && BOOST_DIAL);
    /* A disk that cannot be written: the place still changes, and the menu says so. The next change tries again. */
    eventually(channels(data) == 1);
    assert(!chmod(data, 0500));
    engine_on_dial(); for (int i = 0; i < 10; ++i) tick();
    press_key(CICFW_KEY_BACK, 1); assert(MENU_ROWS && !strcmp(label, "Dashboards could not be saved"));
    assert(!chmod(data, 0700));
    choose_row(0); assert(full); eventually(DASH_PAGE && !BOOST_DIAL);
    reset_page(); eventually(saved("\n\n\n"));
    press_key(CICFW_KEY_BACK, 1); assert(MENU_ONLY);
    choose_row(0); assert(full); eventually(DASH_PAGE);
    assert(!unlink(places));
    /* Shutdown with the overlay open closes it. */
    shutdown_app(data);
    puts("Adapter and renderer lifecycle passed");
    return 0;
}
