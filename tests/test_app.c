#include "host/cfw.h"
#include <dirent.h>
#include <sys/stat.h>

#define ORANGE 0xff7a2fu
extern volatile int test_boost, test_vary, test_break, test_running;
extern volatile unsigned test_mask;
#define DASH_LIST (native && !full && !strcmp(title, "Engine") && count == 8 && !strcmp(list[0], "Engine data OK"))
#define PEAKS_PAGE (pixel(140, 120, 0x6877a1) && showing())     /* the line under the first row */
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
static int file_is(const char *path, const char *text) {
    char found[256] = "";
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    size_t n = fread(found, 1, sizeof found - 1, f);
    fclose(f);
    return n == strlen(text) && !memcmp(found, text, n);
}
static void restart_with(const char *path, const char *text) {
    FILE *f = fopen(path, "w");
    assert(f && fputs(text, f) >= 0 && !fclose(f));
    restart_app(); open_app();
}
/* Start again with this limits file, and open Alerts once the engine is known. */
static void reload(const char *path, const char *text) {
    restart_with(path, text);
    choose_row(0); eventually(DASH_LIST);
    back_list(); choose_row(2); assert(native);
    eventually(strcmp(list[0], "No supported sensors"));
}
static void wait_ms(int ms) { for (int i = 0; i < ms / 10; ++i) tick(); }

/* Dashboards is a list of CFW that follows the readings. */
static void live_list(void) {
    choose_row(0); assert(native && !full && !strcmp(title, "Engine") && !*note);
    eventually(DASH_LIST);
    assert(!strcmp(list[1], "Boost: 0.84 bar") && !strcmp(list[3], "Coolant: 92 °C") && !strcmp(list[7], "Oil: 99 °C"));
    eventually(test_mask == 0x129eu); assert(!renderers);
    wait_ms(1200);
    int before = refreshes;
    wait_ms(1500); assert(refreshes == before);                             /* nothing changed */
    test_vary = 1; wait_ms(3000); test_vary = 0;
    assert(refreshes - before >= 2 && refreshes - before <= 4);
    test_boost = 171; eventually(!strcmp(list[1], "Boost: 1.71 bar"));
    test_boost = 84; eventually(!strcmp(list[1], "Boost: 0.84 bar"));
    choose_row(3); assert(DASH_LIST);                                       /* a sensor row does nothing */
    /* The last change still arrives when no reading follows it. */
    test_boost = 85; eventually(!strcmp(list[1], "Boost: 0.85 bar"));
    test_break = 1; eventually(!test_running);
    eventually(!strcmp(list[0], "Stopped. Reopen app") && !strcmp(list[1], "Boost: --"));
    before = refreshes; wait_ms(1300); assert(refreshes == before);
    test_break = 0; test_boost = 84; choose_row(3); eventually(DASH_LIST && !strcmp(list[1], "Boost: 0.84 bar"));
    /* Reading lasts as long as the list is in front, and a minute longer. */
    test_keep_ms = 300;
    wait_ms(800); assert(test_running);
    visible(0); eventually(!test_running); wait_ms(300); assert(!test_running);
    visible(1); eventually(test_running); wait_ms(600); assert(test_running);
    visible(0); eventually(!test_running);
    choose_row(3); eventually(test_running); wait_ms(600); assert(test_running);    /* the event of its return was lost */
    /* With another app open CFW does not ask for the rows. That must not repeat for ever. */
    eventually(DASH_LIST);
    visible(0); away = 1; before = refreshes; eventually(!test_running); wait_ms(2500);
    assert(refreshes - before == 1);
    away = 0; open_app(); assert(MENU_ONLY);
    eventually(!test_running);
    test_keep_ms = 60000;
    test_trial_ms = 200;
    choose_row(0); eventually(test_running); test_vary = 1;
    before = log_lines; eventually(log_lines > before && strstr(logged_text, "Boost "));
    assert(!strncmp(logged_text, "list: ", 6) && strstr(logged_text, ", refreshes ") && strstr(logged_text, ", Oil "));
    test_vary = 0; test_boost = 84; test_trial_ms = 60000;
    back_list(); assert(MENU_ONLY);
}
static void answer_ignored(void) {
    pthread_mutex_lock(&runtime);
    module->event(self, CICFW_MOD_EV_ACTION, CICFW_HMI_POPUP_YES, NULL);
    render();
    unlock();
    assert(MENU_ONLY);
}

int main(int argc, char **argv) {
    char data[] = "out/session-XXXXXX";
    boot(data);
    if (argc > 1 && !strcmp(argv[1], "list")) {     /* slow, and needs nothing of the rest */
        offered = BASIC | CICFW_HOST_CAP_HMI_SCREEN | CICFW_HOST_CAP_HMI_POPUP;
        open_app(); live_list();
        shutdown_app(data);
        puts("Live dashboard list passed");
        return 0;
    }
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
    for (int row = 0; row < 4; ++row) if (row != 1) { choose_row(row); assert(MENU_ROWS && strstr(label, "newer CFW")); }
    offered = BASIC | CICFW_HOST_CAP_HMI_SCREEN | CICFW_HOST_CAP_HMI_POPUP;
    open_app(); assert(MENU_ROWS);
    choose_row(0); eventually(DASH_LIST); assert(!renderers); back_list();
    choose_row(1); assert(full && !*label);
    eventually(PEAKS_PAGE);
    assert(renderers == 1 && logged("full") == 1);
    press_key(CICFW_KEY_UP, 1); assert(full);
    press_key(CICFW_KEY_BACK, 1);
    assert(MENU_ONLY && !strcmp(list[1], "Session peaks"));
    eventually(!showing());
    choose_row(7); assert(!full);
    choose_row(2); assert(!full && native && !strcmp(title, "Alerts") && !*note && !strcmp(list[0], "Boost: Off"));
    assert(count == 6 && !strcmp(list[5], "Oil: Off"));
    for (int i = 0; i < 20; ++i) tick();
    assert(!showing() && !full && native && renderers == 1);
    back_list(); assert(MENU_ONLY);
    choose_row(2); int coolant = row_of("Coolant: Off");
    choose_row(coolant); assert(full && !native); eventually(showing() && LIST_PAGE);
    press_key(CICFW_KEY_PUSH, 1); press_key(CICFW_KEY_CW, 3); press_key(CICFW_KEY_PUSH, 1);
    assert(MENU_ONLY); eventually(!showing());
    choose_row(2); assert(native && row_of("Coolant: max 92 °C") == coolant);
    char limits[64]; snprintf(limits, sizeof limits, "%s/limits", data);
    eventually(file_is(limits, "limits 1\n1 max 92\n"));
    choose_row(coolant); eventually(showing() && LIST_PAGE); press_key(CICFW_KEY_BACK, 1); assert(MENU_ONLY); eventually(!showing());
    choose_row(1); eventually(PEAKS_PAGE); assert(full && !LIST_PAGE);
    press_key(CICFW_KEY_PUSH, 1); eventually(pixel(700, 63, ORANGE));
    visible(0); eventually(!showing());
    visible(1); eventually(showing() && pixel(700, 63, ORANGE));
    visible(0); eventually(!showing());
    open_app(); assert(MENU_ONLY);
    choose_row(1); assert(full); eventually(PEAKS_PAGE);
    press_key(CICFW_KEY_BACK, 1); assert(MENU_ONLY);
    open_app(); assert(MENU_ONLY);
    choose_row(1); assert(full); eventually(PEAKS_PAGE);
    int before = renderers;
    kill(last_renderer, SIGKILL);
    eventually(logged("restore") == 1 && !full);
    assert(renderers == before && MENU_ROWS && strstr(label, "Display failed"));
    choose_row(1); eventually(full && PEAKS_PAGE && renderers == before + 1);
    press_key(CICFW_KEY_BACK, 1); assert(MENU_ONLY);
    choose_row(1); eventually(PEAKS_PAGE);
    no_renderer = 1;
    kill(last_renderer, SIGKILL); eventually(!full && strstr(label, "Display failed"));
    before = renderers;
    choose_row(1); eventually(!full && strstr(label, "Display failed"));
    for (int i = 0; i < 20; ++i) tick();
    assert(!full && renderers == before);
    no_renderer = 0;
    open_app(); assert(MENU_ROWS && strstr(label, "Display failed"));
    choose_row(1); assert(full && !*label); eventually(renderers == before + 1);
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
    choose_row(1); assert(full); eventually(PEAKS_PAGE);     /* it runs before the disk is read-only */
    press_key(CICFW_KEY_BACK, 1); assert(MENU_ONLY);
    assert(!chmod(data, 0500));
    choose_row(3); choose_row(0); back_list();
    eventually(MENU_ROWS && strstr(label, "could not be saved"));
    assert(!chmod(data, 0700));
    choose_row(3); choose_row(0); back_list();
    eventually(MENU_ONLY);
    /* A limit that cannot be saved still works, and the menu says so until a save succeeds. */
    assert(!chmod(data, 0500));
    choose_row(2); choose_row(coolant);
    press_key(CICFW_KEY_PUSH, 1); press_key(CICFW_KEY_CW, 1); press_key(CICFW_KEY_PUSH, 1);
    press_key(CICFW_KEY_CW, 4); press_key(CICFW_KEY_PUSH, 1);
    eventually(MENU_ROWS && !strcmp(label, "Alerts could not be saved"));
    choose_row(2); assert(row_of("Coolant: max 93 °C") == coolant && file_is(limits, "limits 1\n1 max 92\n"));
    assert(!chmod(data, 0700));
    choose_row(coolant);
    press_key(CICFW_KEY_PUSH, 1); press_key(CICFW_KEY_CCW, 1); press_key(CICFW_KEY_PUSH, 1);
    press_key(CICFW_KEY_CW, 4); press_key(CICFW_KEY_PUSH, 1);
    eventually(MENU_ONLY);
    restart_app(); open_app(); for (int i = 0; i < 20; ++i) tick();
    assert(MENU_ONLY); choose_row(0); eventually(DASH_LIST);
    /* The limit is there after a restart, and an alert warns on the menu without being set again. */
    back_list(); choose_row(2); assert(native && row_of("Coolant: max 92 °C") == coolant);
    restart_with(limits, "limits 1\n1 max 80 alert\n");
    eventually(!strncmp(list[0], "! Coolant 92 °C, limit 80 °C", 30));
    /* A sensor this app does not have is left out, and the file is written again without it. */
    reload(limits, "limits 1\n99 max 5\n1 max 92\n");
    assert(row_of("Coolant: max 92 °C") == coolant && row_of("Boost: Off") == 0);
    eventually(file_is(limits, "limits 1\n1 max 92\n"));
    /* So is a sensor that is no longer shown, once the engine is known. */
    reload(limits, "limits 1\n1 max 92\n15 max 300\n");
    assert(row_of("Coolant: max 92 °C") == coolant && row_of("Soot: Off") < 0);
    eventually(file_is(limits, "limits 1\n1 max 92\n"));
    choose_row(coolant);
    press_key(CICFW_KEY_CW, 1); press_key(CICFW_KEY_PUSH, 1); press_key(CICFW_KEY_CW, 2); press_key(CICFW_KEY_PUSH, 1);
    assert(MENU_ONLY); eventually(access(limits, F_OK));
    /* A file of another version, or with a line that cannot be read, counts as no limits. */
    reload(limits, "limits 2\n1 max 92\n");
    assert(row_of("Coolant: Off") == coolant && !*label); eventually(access(limits, F_OK));
    reload(limits, "limits 1\n1 max 92\n1 max\n");
    assert(row_of("Coolant: Off") == coolant && !*label); eventually(access(limits, F_OK));
    back_list(); choose_row(1); assert(full); eventually(PEAKS_PAGE);
    eventually(renderer_folders(data) == 1);
    shutdown_app(data);
    puts("Adapter and renderer lifecycle passed");
    return 0;
}
