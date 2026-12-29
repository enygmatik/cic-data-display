#include "host/cfw.h"
#include "host/values.h"
#include <dirent.h>
#include <sys/stat.h>
#ifdef __APPLE__
#include <mach/mach.h>
#endif

extern volatile int test_boost, test_vary, test_break, test_running, test_mute, test_hold, test_held;
extern const char *volatile test_identity;
extern volatile unsigned test_mask;
#define DASH_LIST (native && !strcmp(title, "Engine") && count == 8 && !strcmp(list[0], "Engine data OK"))
#define PEAKS_LIST (native && !strcmp(title, "Session peaks") && count == 8 && !strcmp(list[7], "Reset peaks"))

#define MENU_ROWS (!native && count == 4 && !strcmp(list[0], "Live Data"))
#define BASIC (CICFW_HOST_CAP_KEY | CICFW_HOST_CAP_VISIBILITY)
#define COMPLETE (BASIC | CICFW_HOST_CAP_HMI_SCREEN | CICFW_HOST_CAP_HMI_POPUP)
#define SERVICE_ON "Service mode: On. Engine reading is stopped"
#define MENU_ONLY (MENU_ROWS && !*label)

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
static void write_file(const char *path, const char *text) {
    FILE *f = fopen(path, "w");
    assert(f && fputs(text, f) >= 0 && !fclose(f));
}
static void restart_with(const char *path, const char *text) {
    write_file(path, text);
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

/* Live Data is a list of CFW that follows the readings. */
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
static void settling(void) {
    choose_row(0); eventually(DASH_LIST); back_list();
    choose_row(2); eventually(count == 6); wait_ms(1200);
    test_identity = "DME / MSD80 N53/N54"; eventually(count == 5);
    wait_ms(400); choose_row(0); assert(!strcmp(title, "Alerts"));
    wait_ms(700); choose_row(0); assert(!strcmp(title, "Coolant maximum"));
    choose("100 °C"); assert(!strcmp(title, "Alerts")); choose("Coolant: max 100 °C"); choose("Off");
    choose("Boost: Off"); choose("1.00 bar"); test_boost = 171; eventually(*line);
    assert(count == 5); choose("Boost: max 1.00 bar"); choose("Off"); eventually(!*line); test_boost = 84;
    /* The worker can see that the menu is open before CFW has asked for its rows. */
    wait_ms(1200);
    pthread_mutex_lock(&runtime);
    module->event(self, CICFW_MOD_EV_VISIBILITY, 0, NULL); native = 0; module->event(self, CICFW_MOD_EV_FOCUS, 1, NULL);
    wait_ms(300); render();
    pthread_mutex_unlock(&runtime);
    choose_row(1); assert(native && !strcmp(title, "Session peaks"));
    test_identity = "DDE / D73N57B0 N57"; back_list();
}

#define HOT "Boost 1.71 bar, limit 1.00 bar"
static int stays(int running, int ms) {
    for (int i = 0; i < ms / 10; ++i) { if (test_running != running) return 0; tick(); }
    return 1;
}
/* Waits for this check in the log and returns the minutes it gives. */
static int check_minutes(int check) {
    int n = 0, minutes = -1;
    eventually(sscanf(logged_text, "check %d, %d min", &n, &minutes) == 2 && n == check);
    return minutes;
}
static void background(const char *data) {
    char limits[64], flag[64];
    snprintf(limits, sizeof limits, "%s/limits", data);
    snprintf(flag, sizeof flag, "%s/service-mode", data);
    test_keep_ms = 200;
    /* CFW loads the app when the CIC starts. Without an alert nothing is read. */
    host.capabilities = COMPLETE; restart_app(); assert(stays(0, 400));
    write_file(limits, "limits 1\n32 max 100\n");
    restart_app(); eventually(test_running); assert(stays(1, 600) && !*line);
    test_boost = 171; eventually(!strcmp(line, HOT));
    int before = notices; wait_ms(400); assert(notices == before);
    test_boost = 180; eventually(!strcmp(line, "Boost 1.80 bar, limit 1.00 bar"));
    before = notices; test_boost = 84; eventually(!*line); wait_ms(300); assert(notices == before + 1);
    refuse_notice = 1; test_boost = 171; wait_ms(300); assert(!*line); refuse_notice = 0; eventually(!strcmp(line, HOT));
    offered = COMPLETE; open_app(); choose_row(3); choose_row(0); eventually(!*line && !test_running); assert(stays(0, 400));
    eventually(!access(flag, F_OK)); restart_app(); assert(stays(0, 400));
    offered = COMPLETE; open_app(); choose_row(3); choose_row(0); eventually(!strcmp(line, HOT)); back_list();
    choose_row(0); eventually(native && !strcmp(list[5], "!- Boost (HIGH): 1.71 bar")); visible(0); assert(stays(1, 600)); visible(1);
    test_silent_ms = 300; test_check_ms = 300; test_answer_ms = 150; test_mute = MUTE_ALL;
    eventually(!*line); eventually(!test_running); eventually(!strcmp(list[0], "No answer. Ignition on?"));
    eventually(!strncmp(logged_text, "check 1, 0 min", 14)); eventually(!strncmp(logged_text, "check 2,", 8));
    for (int i = 0; i < 150; ++i) { assert(!strcmp(list[0], "No answer. Ignition on?")); tick(); }
    test_mute = 0; eventually(!strcmp(line, HOT)); assert(stays(1, 800));
    /* The count starts again, and its minutes go on from one check to the next. */
    test_minute_ms = 100; test_mute = MUTE_ALL;
    int first = check_minutes(1); assert(check_minutes(3) >= first + 6);
    test_minute_ms = 60000; test_mute = 0; eventually(!strcmp(line, HOT));
    test_check_ms = 1000; test_mute = MUTE_REPEATED; eventually(!test_running && !*line); assert(stays(0, 300));
    test_mute = 0; eventually(!strcmp(line, HOT));
    /* A reader that fails is tried again like an engine that does not answer, and the list says the same. */
    eventually(!strcmp(list[0], "Engine data OK"));
    test_break = 1; eventually(!test_running && !*line); eventually(!strcmp(list[0], "No answer. Ignition on?"));
    for (int i = 0; i < 150; ++i) { assert(!strcmp(list[0], "No answer. Ignition on?")); tick(); }
    test_break = 0; eventually(!strcmp(line, HOT));
    test_check_ms = 60000; test_mute = MUTE_ALL; eventually(!test_running); assert(stays(0, 400));
    test_mute = 0; choose_row(3); eventually(!strcmp(line, HOT));
    test_answer_ms = 60000; test_check_ms = 300; test_mute = MUTE_ALL; eventually(!test_running); eventually(test_running); assert(stays(1, 500));
    back_list(); eventually(test_running); choose_row(3); choose_row(0); eventually(!test_running); before = log_lines; assert(stays(0, 500) && log_lines == before);
    test_mute = 0; choose_row(0); eventually(!strcmp(line, HOT)); test_answer_ms = 150;
    back_list(); choose_row(2); choose("Boost: max 1.00 bar"); choose("Off"); eventually(!*line && access(limits, F_OK));
    visible(0); eventually(!test_running); visible(1); eventually(test_running);
    test_mute = MUTE_ALL; eventually(!test_running); before = log_lines; assert(stays(0, 600) && log_lines == before);
    back_list(); choose_row(0); eventually(test_running); eventually(!test_running && !strcmp(list[0], "Stopped. Reopen app")); assert(stays(0, 400));
    back_list(); choose_row(2); choose("Boost: Off"); test_check_ms = 60000; choose_row(5); eventually(test_running); eventually(!test_running);
    for (int i = 0; i < count; ++i) if (strstr(list[i], ": max ")) { choose_row(i); break; }
    choose("Off"); test_check_ms = 100; eventually(test_running); eventually(!test_running); before = log_lines; assert(stays(0, 500) && log_lines == before);
    test_mute = 0; test_silent_ms = 60000; test_boost = 84;
    back_list(); choose_row(0); eventually(!strcmp(list[5], "Boost: 0.84 bar")); back_list(); choose_row(2);
    choose("Boost: Off"); choose("1.00 bar"); test_boost = 171; eventually(!strcmp(line, HOT));
    eventually(!access(limits, F_OK));
    for (int k = 0; k < 2; ++k) {
        if (k) host.struct_size = offsetof(CicFwHostV1, hmi_notice); else host.hmi_notice = NULL;
        restart_app(); assert(!*line); before = notices; eventually(test_running); wait_ms(300); assert(notices == before);
        host.struct_size = sizeof host; host.hmi_notice = hmi_notice;
    }
    restart_app(); eventually(!strcmp(line, HOT)); assert(!unlink(limits));
    /* A reading that comes after the shutdown does not bring the text back. */
    test_hold = 1; eventually(test_held);
    pthread_mutex_lock(&runtime); module->shutdown(self); assert(!*line); before = notices; pthread_mutex_unlock(&runtime);
    test_hold = 0; wait_ms(300); assert(notices == before);
    test_boost = 84; test_keep_ms = 60000;
    pthread_mutex_lock(&runtime); assert(!module->init(&host, &self)); pthread_mutex_unlock(&runtime);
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
        if (!strcmp(argv[1], "background")) background(data);
        else { open_app(); if (!strcmp(argv[1], "list")) live_list(); else settling(); }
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
    int coolant = row_of("Coolant: Off");
    choose_row(coolant); assert(native && !strcmp(title, "Coolant maximum") && count <= 31);
    back_list(); assert(MENU_ONLY);
    choose_row(2); choose_row(coolant);
    choose("Back to Alerts"); assert(native && !strcmp(title, "Alerts"));
    char limits[64]; snprintf(limits, sizeof limits, "%s/limits", data);
    assert(access(limits, F_OK));
    choose_row(coolant); choose("92 °C"); assert(!strcmp(title, "Alerts") && row_of("Coolant: max 92 °C") == coolant);
    int waited = 0;
    while (!file_is(limits, "limits 1\n1 max 92\n") && ++waited < 150) tick();
    assert(waited < 150);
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
    choose_row(2); choose_row(coolant); choose("93 °C"); back_list();
    eventually(MENU_ROWS && !strcmp(label, "Alerts could not be saved"));
    choose_row(2); assert(row_of("Coolant: max 93 °C") == coolant && file_is(limits, "limits 1\n1 max 92\n"));
    assert(!chmod(data, 0700));
    choose_row(coolant); choose("92 °C"); back_list();
    eventually(MENU_ONLY);
    restart_app(); open_app(); for (int i = 0; i < 20; ++i) tick();
    assert(MENU_ONLY); choose_row(0); eventually(DASH_LIST);
    back_list(); choose_row(2); assert(native && row_of("Coolant: max 92 °C") == coolant);
    restart_with(limits, "limits 1\n1 max 80\n");
    eventually(!strcmp(line, "Coolant 92 °C, limit 80 °C"));
    /* Earlier versions also wrote a minimum, and whether a maximum warns. Only the maximum stays. */
    static const char *const older_files[] = {"limits 1\n1 min 20 max 80 alert\n", "limits 1\n1 min 90 max 80\n", "limits 1\n1 max 80 alert\n"};
    for (int k = 0; k < 3; ++k) {
        restart_with(limits, older_files[k]);
        eventually(file_is(limits, "limits 1\n1 max 80\n")); eventually(!strcmp(line, "Coolant 92 °C, limit 80 °C"));
    }
    reload(limits, "limits 1\n1 min 70\n"); assert(row_of("Coolant: Off") == coolant && !*label); eventually(access(limits, F_OK));
    /* A sensor this app does not have is left out, and the file is written again without it. */
    reload(limits, "limits 1\n99 max 5\n1 max 92\n");
    assert(row_of("Coolant: max 92 °C") == coolant && row_of("Boost: Off") == 4);
    eventually(file_is(limits, "limits 1\n1 max 92\n"));
    /* So is a sensor that is no longer shown, once the engine is known. */
    reload(limits, "limits 1\n1 max 92\n15 max 300\n");
    assert(row_of("Coolant: max 92 °C") == coolant && row_of("Soot: Off") < 0);
    eventually(file_is(limits, "limits 1\n1 max 92\n"));
    choose_row(coolant); choose("Off"); assert(row_of("Coolant: Off") == coolant);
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
