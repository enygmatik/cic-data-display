/* Monitoring on the page with icons, a picture and two columns, and what is left without that page. */
#include "host/cfw.h"

#define COMPLETE (CICFW_HOST_CAP_KEY | CICFW_HOST_CAP_VISIBILITY | CICFW_HOST_CAP_HMI_SCREEN | CICFW_HOST_CAP_HMI_POPUP)
extern volatile int test_boost, test_running;
extern const char *volatile test_identity;

static char all[8192];
static void keep_log(void *ctx, const char *text) {
    (void)ctx;
    assert(strlen(all) + strlen(text) + 2 < sizeof all);
    strcat(strcat(all, text), "\n");
}
static int row_is(int row, const char *text) {
    pthread_mutex_lock(&runtime);
    int same = !strcmp(list[row], text);
    if (!same) fprintf(stderr, "row %d: \"%s\"\n", row, list[row]);
    pthread_mutex_unlock(&runtime);
    return same;
}
static void push_icon(int icon) {
    pthread_mutex_lock(&runtime);
    callback = 1; assert(module->event(self, CICFW_MOD_EV_ACTION, CICFW_HMI_TOOL1 + (uint32_t)icon, NULL)); callback = 0;
    render();
    unlock();
}
static int is(int place, const char *file) {
    char path[64];
    unsigned char end[16];
    snprintf(path, sizeof path, "assets/%s.png", file);
    FILE *f = fopen(path, "rb");
    assert(f && !fseek(f, -16, SEEK_END) && fread(end, 1, 16, f) == 16 && !fclose(f));
    pthread_mutex_lock(&runtime);
    int same = !memcmp(end, image[place], 16);
    pthread_mutex_unlock(&runtime);
    return same;
}
static int lines(const char *path) {
    int n = 0;
    FILE *f = fopen(path, "r");
    for (int c; f && (c = fgetc(f)) != EOF;) n += c == '\n';
    if (f) fclose(f);
    return n;
}
static void wait_a_moment(int ticks) { while (ticks--) tick(); }
static void touch(const char *path) { FILE *f = fopen(path, "w"); assert(f && !fclose(f)); }

static void on_the_page(void) {
    choose_row(0); assert(native && on_page && !strcmp(title, "Engine") && layout == CICFW_DASH_PICTURE_LEFT);
    assert(!strcmp(names, "Engine|Air and fuel|Filter") && images_sent == 4);
    assert(is(0, "icon-engine") && is(1, "icon-air") && is(2, "icon-filter") && is(3, "engine-normal"));
    eventually(!strcmp(list[5], "Boost\t0.84 bar")); assert(count == 8 && row_is(0, "Engine data\tOK"));
    assert(!strncmp(list[1], "Coolant\t", 8) && strstr(list[1], " °C"));
    assert(strstr(all, "pictures: out/pictures") && strstr(all, " e60-76617") && strstr(all, "pictures: out/none cannot be opened"));
    /* The icons. The page stays open, and the first row stays the status. */
    push_icon(1); assert(on_page && !strcmp(title, "Air and fuel") && !strncmp(list[1], "Manifold\t", 9));
    push_icon(2); assert(!strcmp(title, "Filter") && !strncmp(list[1], "DPF inlet\t", 10) && count == 7 && row_is(0, "Engine data\tOK"));
    push_icon(2); assert(!strcmp(title, "Filter") && count == 7);
    back_list(); assert(!strcmp(list[0], "Monitoring"));
    choose_row(0); assert(!strcmp(title, "Engine"));                             /* always the first one from the menu */
    /* Session peaks has a gauge and no icons. The other screens stay plain lists. */
    back_list(); choose_row(1); assert(on_page && !strcmp(title, "Session peaks") && !strcmp(names, "||") && is(3, "gauge"));
    assert(count == 8 && row_is(7, "Reset peaks") && !strncmp(list[0], "Coolant\t", 8) && !strncmp(list[1], "Oil\t", 4));
    int sent = images_sent; wait_a_moment(120); assert(images_sent == sent);
    choose_row(7); assert(on_page && !strcmp(title, "Session peaks") && !strcmp(list[7], "Reset peaks"));
    pthread_mutex_lock(&runtime); assert(!module->event(self, CICFW_MOD_EV_ACTION, CICFW_HMI_TOOL2, NULL)); pthread_mutex_unlock(&runtime);
    back_list(); choose_row(3); assert(count == 1);
    back_list(); choose_row(2); assert(count == 17 && !strcmp(title, "Alerts"));  /* the sensors of all categories */
}

static void red(void) {
    choose_row(4); choose_row(0);
    for (int i = 0; i < count; ++i) if (!strcmp(list[i], "1.00 bar")) { choose_row(i); break; }
    assert(!strcmp(list[0], "Maximum: 1.00 bar"));
    back_list(); choose_row(0); push_icon(1);
    int before = images_sent;
    wait_a_moment(150); assert(images_sent == before);                           /* only what changes */
    test_boost = 171; eventually(images_sent == before + 2);                     /* the engine and its category */
    assert(is(0, "icon-engine-red") && is(1, "icon-air") && is(2, "icon-filter") && is(3, "engine-red") && !strcmp(title, "Air and fuel"));
    assert(row_is(0, "! Boost HIGH\t1.71 bar"));
    push_icon(0); assert(row_is(5, "Boost HIGH\t1.71 bar") && is(3, "engine-red")); push_icon(1);
    wait_a_moment(120);
    choose_row(0); assert(row_is(0, "Engine data\tOK") && is(3, "engine-red"));    /* confirmed, and still too high */
    /* On Session peaks a new warning is a row above the readings, and the gauge stays. */
    test_boost = 84; wait_a_moment(150); back_list(); choose_row(1); test_boost = 171;
    eventually(row_is(0, "! Boost HIGH\t1.71 bar")); assert(count == 9 && is(3, "gauge") && row_is(5, "Boost\t1.71 bar"));
    wait_a_moment(120); choose_row(0); assert(count == 8 && row_is(4, "Boost\t1.71 bar") && !strcmp(title, "Session peaks"));
    back_list(); choose_row(0); assert(is(3, "engine-red") && is(0, "icon-engine-red")); push_icon(1);
    test_boost = 84; eventually(is(3, "engine-normal") && is(0, "icon-engine"));
}

static void another_engine(void) {
    test_identity = "DME / MSD80 N53/N54"; back_list(); wait_a_moment(50);
    choose_row(0); assert(!strcmp(names, "Engine|Air and fuel|"));
    push_icon(2); assert(!strcmp(title, "Engine")); push_icon(1); assert(!strcmp(title, "Air and fuel"));
    test_identity = "DDE / D73N57B0 N57"; back_list(); wait_a_moment(50);
    choose_row(0); assert(!strcmp(names, "Engine|Air and fuel|Filter"));
}

/* Without the page the categories are still there, one behind the other. */
static void plain_list(void) {
    assert(native && !on_page && !strcmp(title, "Engine") && count == 9 && row_is(8, "Next page: Air and fuel"));
    assert(row_is(0, "Engine data OK") && row_is(5, "Boost: 0.84 bar"));
    choose_row(8); assert(!strcmp(title, "Air and fuel") && !strcmp(list[count - 1], "Next page: Filter"));
    back_list();
}

/* MENU leaves the page without a word when the CFW.so in the flash is a released one. */
static void left_with_menu(void) {
    unreported = 1; test_keep_ms = 100; test_unseen_ms = 1500;
    choose_row(0); eventually(test_running && row_is(0, "Engine data\tOK"));
    wait_a_moment(60); assert(test_running);
    eventually(!test_running); eventually(!strcmp(list[0], "Reopen app\tStopped"));
    push_icon(1); eventually(test_running && !strcmp(list[0], "Engine data\tOK"));    /* a push starts it again */
    test_unseen_ms = 60000; back_list();
    /* With a CFW.so that reports it, reading goes on for as long as the page is in front. */
    unreported = 0; test_unseen_ms = 300;
    choose_row(0); wait_a_moment(100); assert(test_running);
    visible(0); eventually(!test_running); visible(1); eventually(test_running);
    test_unseen_ms = 60000; test_keep_ms = 60000; back_list();
}

int main(void) {
    char data[] = "out/session-XXXXXX", limits[64];
    assert(!system("mkdir -p out/pictures"));
    touch("out/pictures/ResDB.vehicle-argb8888-e60"); touch("out/pictures/ResDB.vehicle-e60-76617"); touch("out/pictures/ResDB.text");
    has_dashboard = 1;
    boot(data);
    host.log = keep_log;
    offered = COMPLETE | CICFW_HOST_CAP_HMI_DASHBOARD;
    open_app();
    wait_a_moment(30);
    on_the_page();
    red();
    another_engine();
    back_list(); refuse_page = 1; choose_row(0); assert(strstr(all, "refused by CFW")); plain_list();
    choose_row(1); assert(!on_page && count == 8 && !strncmp(list[1], "Oil: ", 5)); back_list(); refuse_page = 0;
    left_with_menu();
    /* The question about Service mode, then the page again. */
    choose_row(3); choose_row(0); back_list(); choose_row(0); assert(asking && !on_page); answer(1); assert(!native && !asking);
    choose_row(0); assert(on_page && !strcmp(title, "Engine")); back_list();
    /* Opened from the menu of CFW: the app has the page, but not there. Limits of other categories stay. */
    choose_row(2); choose_row(16); assert(!strcmp(title, "Since regen")); choose_row(0); choose_row(5);
    assert(strcmp(list[0], "Maximum: Off"));
    snprintf(limits, sizeof limits, "%s/limits", data); eventually(lines(limits) == 3);     /* the head, Boost and this one */
    restart_app(); offered = COMPLETE; open_app(); wait_a_moment(50);
    choose_row(0); eventually(!strcmp(list[0], "Engine data OK")); plain_list();
    choose_row(2); assert(count == 17 && strcmp(list[16], "Since regen: Off"));
    back_list();
    assert(!unlink(limits));
    shutdown_app(data);
    puts("Dashboard test passed");
    return 0;
}
