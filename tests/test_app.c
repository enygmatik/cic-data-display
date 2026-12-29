#include "host/cfw.h"
#include <dirent.h>
#include <sys/stat.h>
#ifdef __APPLE__
#include <mach/mach.h>
#endif

extern volatile int test_boost, test_vary, test_break, test_running;
extern volatile unsigned test_mask;
#define DASH_LIST (native && !strcmp(title, "Engine") && count == 8 && !strcmp(list[0], "Engine data OK"))
#define PEAKS_LIST (native && !strcmp(title, "Session peaks") && count == 8 && !strcmp(list[7], "Reset peaks"))

#define MENU_ROWS (!native && count == 4 && !strcmp(list[0], "Monitoring"))
#define BASIC (CICFW_HOST_CAP_KEY | CICFW_HOST_CAP_VISIBILITY)
#define COMPLETE (BASIC | CICFW_HOST_CAP_HMI_SCREEN | CICFW_HOST_CAP_HMI_POPUP)
#define SERVICE_ON "Service mode: On. Engine reading is stopped"
#define MENU_ONLY (MENU_ROWS && !*label)

static int row_of(const char *text) {
    for (int i = 0; i < count; ++i) if (!strcmp(list[i], text)) return i;
    return -1;
}

static void choose(const char *text) {
    int row = row_of(text);
    if (row < 0) { fprintf(stderr, "no row \"%s\" in %s\n", text, title); for (int i = 0; i < count; ++i) fprintf(stderr, "  %s\n", list[i]); }
    assert(row >= 0);
    choose_row(row);
}
#define WARNS (list[0][0] == '!')
static int threads(void) {
#ifdef __APPLE__
    thread_act_array_t all;
    mach_msg_type_number_t n = 0;
    assert(!task_threads(mach_task_self(), &all, &n));
    for (unsigned i = 0; i < n; ++i) mach_port_deallocate(mach_task_self(), all[i]);
    vm_deallocate(mach_task_self(), (vm_address_t)all, n * sizeof *all);
    return (int)n;
#else
    int n = 0;
    DIR *d = opendir("/proc/self/task");
    for (struct dirent *e; d && (e = readdir(d));) n += e->d_name[0] != '.';
    if (d) closedir(d);
    return n;
#endif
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

/* Monitoring is a list of CFW that follows the readings. */
static void live_list(void) {
    choose_row(0); assert(native && !strcmp(title, "Engine") && !*note);
    eventually(DASH_LIST);
    assert(!strcmp(list[5], "Boost: 0.84 bar") && !strcmp(list[1], "Coolant: 92 °C") && !strcmp(list[2], "Oil: 99 °C"));
    eventually(test_mask == 0x129eu);
    wait_ms(1200);
    int before = refreshes;
    wait_ms(1500); assert(refreshes == before);                             /* nothing changed */
    test_vary = 1; wait_ms(3000); test_vary = 0;
    assert(refreshes - before >= 2 && refreshes - before <= 4);
    test_boost = 171; eventually(!strcmp(list[5], "Boost: 1.71 bar"));
    test_boost = 84; eventually(!strcmp(list[5], "Boost: 0.84 bar"));
    choose_row(3); assert(DASH_LIST);                                       /* a sensor row does nothing */
    /* The last change still arrives when no reading follows it. */
    test_boost = 85; eventually(!strcmp(list[5], "Boost: 0.85 bar"));
    test_break = 1; eventually(!test_running);
    eventually(!strcmp(list[0], "Stopped. Reopen app") && !strcmp(list[5], "Boost: --"));
    before = refreshes; wait_ms(1300); assert(refreshes == before);
    test_break = 0; test_boost = 84; choose_row(3); eventually(DASH_LIST && !strcmp(list[5], "Boost: 0.84 bar"));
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
/* A warning moves the rows below it. A push right after that could hit another row than the driver
 * saw, so it does not count. Rows that the driver's own push moved are no surprise. */
static void settling(void) {
    choose_row(0); eventually(DASH_LIST); back_list();
    choose_row(2); choose("Boost: Off"); assert(!strcmp(title, "Boost"));
    choose_row(0); assert(!strcmp(title, "Boost maximum")); choose("1.00 bar");
    assert(!strcmp(list[0], "Maximum: 1.00 bar"));
    back_list(); choose_row(1); eventually(PEAKS_LIST);
    test_boost = 171; eventually(WARNS); assert(count == 9);
    wait_ms(400); choose_row(0); assert(WARNS); choose_row(8); assert(strcmp(list[1], "Coolant: --"));
    wait_ms(700); choose_row(0); assert(PEAKS_LIST);                        /* confirmed */
    choose_row(7); assert(PEAKS_LIST && !strcmp(list[0], "Coolant: --"));   /* at once */
    eventually(!strcmp(list[4], "Boost: 1.71 bar"));
    test_boost = 180; eventually(!strcmp(list[4], "Boost: 1.80 bar"));      /* a peak follows while the list is open */
    test_boost = 84; wait_ms(1200); assert(!strcmp(list[4], "Boost: 1.80 bar"));
    /* The same when a warning goes away. */
    test_boost = 171; eventually(WARNS); test_boost = 84; eventually(!WARNS);
    choose_row(7); assert(strcmp(list[0], "Coolant: --"));
    wait_ms(1100); choose_row(7); assert(!strcmp(list[0], "Coolant: --"));
    /* No limit changes by accident. */
    back_list(); choose_row(2); choose("Coolant: Off"); choose_row(0); eventually(!strcmp(title, "Coolant maximum") && !WARNS);
    test_boost = 171; eventually(WARNS); wait_ms(400); choose_row(5); assert(!strcmp(title, "Coolant maximum"));
    wait_ms(700); choose_row(5); assert(!strcmp(title, "Coolant") && WARNS && strcmp(list[1], "Maximum: Off"));
    choose_row(1); choose("Off"); assert(!strcmp(list[1], "Maximum: Off"));
    /* The menu moves too. Monitoring does not: its first row is always there. */
    test_boost = 84; back_list(); eventually(MENU_ROWS); wait_ms(1100);
    test_boost = 171; eventually(WARNS); choose_row(2); assert(!native); wait_ms(1100);
    choose_row(1); eventually(native && WARNS && count == 8); test_boost = 84; eventually(DASH_LIST);
    test_boost = 171; eventually(WARNS); choose_row(0); assert(DASH_LIST && !strcmp(list[5], "Boost: 1.71 bar HIGH"));
    test_boost = 84; eventually(!strcmp(list[5], "Boost: 0.84 bar"));
    back_list(); choose_row(2); choose("Boost: max 1.00 bar"); choose_row(0); choose("Off"); back_list(); assert(MENU_ONLY);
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
    if (argc > 1) {     /* slow, and needs nothing of the rest */
        offered = COMPLETE;
        open_app(); if (!strcmp(argv[1], "list")) live_list(); else settling();
        shutdown_app(data);
        puts("Live lists passed");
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
    /* Every screen needs CFW's lists and questions, from a CFW that says when they are visible. */
    static const unsigned older[] = {BASIC, BASIC | CICFW_HOST_CAP_HMI_SCREEN, BASIC | CICFW_HOST_CAP_HMI_POPUP,
                                     COMPLETE & ~CICFW_HOST_CAP_VISIBILITY};
    for (int k = 0; k < 4; ++k) {
        offered = older[k]; open_app();
        for (int row = 0; row < 4; ++row) { choose_row(row); assert(MENU_ROWS && strstr(label, "newer CFW")); }
    }
    offered = COMPLETE & ~CICFW_HOST_CAP_KEY;       /* the app takes no keys */
    open_app(); assert(MENU_ROWS);
    choose_row(0); eventually(DASH_LIST); back_list();
    offered = COMPLETE; open_app();
    choose_row(1); assert(native && !*label); eventually(PEAKS_LIST);
    assert(!strcmp(list[4], "Boost: 0.84 bar") && !strcmp(list[1], "Oil: 99 °C") && !*note);
    back_list(); assert(MENU_ONLY && !strcmp(list[1], "Session peaks"));
    choose_row(7); assert(MENU_ONLY);
    choose_row(2); assert(native && !strcmp(title, "Alerts") && !*note && !strcmp(list[0], "Coolant: Off"));
    assert(count == 6 && !strcmp(list[5], "Rail: Off"));
    /* Two levels of lists, without leaving CFW's list screen. */
    int coolant = row_of("Coolant: Off");
    choose_row(coolant); assert(native && !strcmp(title, "Coolant") && count == 3 && !strcmp(list[0], "Maximum: Off"));
    choose_row(2); assert(native && !strcmp(title, "Alerts"));
    choose_row(coolant); choose_row(0); assert(native && !strcmp(title, "Coolant maximum") && count <= 31);
    back_list(); assert(MENU_ONLY);
    choose_row(2); choose_row(coolant); choose_row(1); assert(!strcmp(title, "Coolant minimum"));
    choose("Back to Alerts"); assert(native && !strcmp(title, "Alerts"));
    char limits[64]; snprintf(limits, sizeof limits, "%s/limits", data);
    assert(access(limits, F_OK));
    choose_row(coolant); choose_row(0); choose("92 °C"); assert(!strcmp(title, "Coolant") && !strcmp(list[0], "Maximum: 92 °C"));
    int waited = 0;
    while (!file_is(limits, "limits 1\n1 max 92\n") && ++waited < 150) tick();
    assert(waited < 150);
    choose("Back to Alerts"); assert(row_of("Coolant: max 92 °C") == coolant);
    visible(0); visible(1); assert(native && row_of("Coolant: max 92 °C") == coolant);
    back_list(); assert(MENU_ONLY);
    choose_row(3); assert(native && !strcmp(title, "Settings") && !*note && !strcmp(list[0], "Service mode: Off"));
    choose_row(0); assert(native && count == 1 && !strncmp(list[0], "Service mode: On", 16));
    eventually(!strcmp(list[0], SERVICE_ON));
    back_list();
    assert(MENU_ROWS && !strcmp(label, "Service mode is on"));
    char flag[64]; snprintf(flag, sizeof flag, "%s/service-mode", data);
    eventually(!access(flag, F_OK));
    restart_app(); open_app();
    eventually(MENU_ROWS && !strcmp(label, "Service mode is on"));
    for (int row = 0; row < 3; ++row) {
        choose_row(row); assert(asking && !native);
        assert(!strcmp(question, "Service mode|Service mode is on. Turn it off?|Turn off|Keep on"));
        answer(0);
        assert(MENU_ROWS && !strcmp(label, "Service mode is on"));
    }
    choose_row(1); answer(1); assert(MENU_ONLY); eventually(access(flag, F_OK));
    answer_ignored();
    assert(!chmod(data, 0500));
    choose_row(3); choose_row(0); back_list();
    eventually(MENU_ROWS && strstr(label, "could not be saved"));
    assert(!chmod(data, 0700));
    choose_row(3); choose_row(0); back_list();
    eventually(MENU_ONLY);
    /* A limit that cannot be saved still works, and the menu says so until a save succeeds. */
    assert(!chmod(data, 0500));
    choose_row(2); choose_row(coolant); choose_row(0); choose("93 °C"); back_list();
    eventually(MENU_ROWS && !strcmp(label, "Alerts could not be saved"));
    choose_row(2); assert(row_of("Coolant: max 93 °C") == coolant && file_is(limits, "limits 1\n1 max 92\n"));
    assert(!chmod(data, 0700));
    choose_row(coolant); choose_row(0); choose("92 °C"); back_list();
    eventually(MENU_ONLY);
    restart_app(); open_app(); for (int i = 0; i < 20; ++i) tick();
    assert(MENU_ONLY); choose_row(0); eventually(DASH_LIST);
    /* The limit is there after a restart, and warns on the menu without being set again. */
    back_list(); choose_row(2); assert(native && row_of("Coolant: max 92 °C") == coolant);
    restart_with(limits, "limits 1\n1 max 80\n");
    eventually(!strncmp(list[0], "! Coolant 92 °C, limit 80 °C", 30));
    /* Earlier versions wrote whether a maximum warns. Now it always does. */
    restart_with(limits, "limits 1\n1 min 20 max 80 alert\n");
    eventually(!strncmp(list[0], "! Coolant 92 °C, limit 80 °C", 30));
    /* A sensor this app does not have is left out, and the file is written again without it. */
    reload(limits, "limits 1\n99 max 5\n1 max 92\n");
    assert(row_of("Coolant: max 92 °C") == coolant && row_of("Boost: Off") == 4);
    eventually(file_is(limits, "limits 1\n1 max 92\n"));
    /* So is a sensor that is no longer shown, once the engine is known. */
    reload(limits, "limits 1\n1 max 92\n15 max 300\n");
    assert(row_of("Coolant: max 92 °C") == coolant && row_of("Soot: Off") < 0);
    eventually(file_is(limits, "limits 1\n1 max 92\n"));
    choose_row(coolant); choose_row(0); choose("Off"); assert(!strcmp(list[0], "Maximum: Off"));
    back_list(); assert(MENU_ONLY); eventually(access(limits, F_OK));
    /* A file of another version, or with a line that cannot be read, counts as no limits. */
    reload(limits, "limits 2\n1 max 92\n");
    assert(row_of("Coolant: Off") == coolant && !*label); eventually(access(limits, F_OK));
    reload(limits, "limits 1\n1 max 92\n1 max\n");
    assert(row_of("Coolant: Off") == coolant && !*label); eventually(access(limits, F_OK));
    /* Nothing is left behind, however often the app starts. */
    int before = threads();
    for (int i = 0; i < 20; ++i) { choose_row(i % 2); eventually(test_running); restart_app(); open_app(); }
    eventually(threads() == before);
    shutdown_app(data);
    eventually(threads() == before - 1);
    puts("Module and saved settings passed");
    return 0;
}
