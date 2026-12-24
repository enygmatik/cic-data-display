/* Telemetry rules, then the app end to end with a collector double. */
#include "host/cfw.h"
#include "telemetry.h"
#include "ui.h"
#include <dirent.h>

static int receive(struct Telemetry *t, const char *msg, uint32_t now) {
    return telemetry_receive(t, msg, strlen(msg), now);
}

static void packets(void) {
    struct Telemetry t = {0};
    struct DashboardFrame f;
    assert(!receive(&t, "N57/1 S 0 3000 200 71", 200));
    assert(receive(&t, "N57/1 CAP 121f 0 1 DDE test", 200));
    assert(receive(&t, "N57/1 S 3 1870 200 71", 200));
    assert(receive(&t, "N57/1 S 4 1020 180 71", 200));
    assert(receive(&t, "N57/1 P 2760 350 200 71", 200));
    assert(receive(&t, "N57/1 S 1 91.6 200 71", 200));
    assert(!receive(&t, "N57/1 S 0 2200 199 71", 200));
    assert(!receive(&t, "N57/1 S 0 2200 200 99", 200));
    assert(!receive(&t, "N57/1 S 0 NaN 200 71", 200));
    assert(!receive(&t, "N57/1 S 0 2000 200 71 bad", 200));
    assert(!receive(&t, "N57/1 P 500 1200 200 71", 200));
    assert(!receive(&t, "N57/1 S 12 1200 200 71", 200));
    telemetry_frame(&t, 200, CELSIUS, &f);
    assert(f.sensors[BOOST_CENTIBAR].valid && f.sensors[BOOST_CENTIBAR].value == 85);
    assert(f.sensors[ENGINE_RPM].value == 2760 && f.sensors[COOLANT_C].value == 92);
    assert(receive(&t, "N57/1 X 4", 210));
    telemetry_frame(&t, 210, CELSIUS, &f);
    assert(!f.sensors[BOOST_CENTIBAR].valid);
    telemetry_frame(&t, 6201, CELSIUS, &f);
    assert(!f.sensors[ENGINE_RPM].valid && f.sensors[COOLANT_C].valid);
    assert(receive(&t, "N57/1 I no identity", 2201));
    telemetry_frame(&t, 2201, CELSIUS, &f);
    assert(!f.sensors[COOLANT_C].valid);
    assert(receive(&t, "N57/1 CAP 1 0 0 test", 5));
    assert(!receive(&t, "N57/1 S 1 85 5 71", 5));
    assert(receive(&t, "N57/1 S 0 0 4294967290 71", 5));
    telemetry_frame(&t, 5, CELSIUS, &f);
    assert(f.sensors[ENGINE_RPM].valid && f.sensors[ENGINE_RPM].value == 0);
}

static void sessions(void) {
    struct Telemetry t = {0};
    struct DashboardFrame f;
    static struct Ui ui;
    assert(receive(&t, "N57/1 CAP fffffffff 0 1 first", 0));
    assert(receive(&t, "N57/1 P 2000 300 0 71", 0));
    assert(receive(&t, "N57/1 S 20 -0.42 0 71", 0));
    assert(receive(&t, "N57/1 S 31 4.78 0 71", 0));
    assert(!receive(&t, "N57/1 S 32 1 0 71", 0));
    assert(receive(&t, "N57/1 S 15 12.6 0 71", 0));
    assert(receive(&t, "N57/1 S 1 94 0 71", 0));
    telemetry_frame(&t, 0, CELSIUS, &f);
    ui.capabilities = ~0u;
    ui_select(&ui, 0);
    ui_sample(&ui, &f);
    assert(f.sensors[POWER_KW].value == 628 && f.sensors[LOW_FUEL].value == 478);
    assert(receive(&t, "N57/1 S 0 1500 201 71", 201));
    telemetry_frame(&t, 201, CELSIUS, &f);
    ui_sample(&ui, &f);
    assert(f.sensors[POWER_KW].value == 628 && f.sensors[POWER_KW].stamp == 0);     /* of the torque reading */
    /* Torque read between two RPM readings: 1750 RPM and 200 Nm. */
    assert(receive(&t, "N57/1 S 5 200 701 71", 701) && receive(&t, "N57/1 S 0 2000 1201 71", 1201));
    telemetry_frame(&t, 1201, CELSIUS, &f);
    assert(f.sensors[POWER_KW].value == 367 && f.sensors[POWER_KW].stamp == 701);
    /* RPM readings too far apart say nothing about the moment between them. */
    assert(receive(&t, "N57/1 S 5 400 2000 71", 2000) && receive(&t, "N57/1 S 0 2000 5000 71", 5000));
    telemetry_frame(&t, 5000, CELSIUS, &f);
    assert(f.sensors[POWER_KW].value == 367);
    assert(receive(&t, "N57/1 X 5", 5000));
    telemetry_frame(&t, 5000, CELSIUS, &f);
    assert(!f.sensors[POWER_KW].valid && ui.peaks.sensors[POWER_KW].value == 628);
    assert(ui.peaks.sensors[ENGINE_RPM].value == 2000 && ui.peaks.sensors[CORR1].value == -42);
    /* Derived values carry the older of their two acquisition times. */
    assert(receive(&t, "N57/1 S 3 1800 5300 71", 5300) && receive(&t, "N57/1 S 4 1000 5250 71", 5300));
    telemetry_frame(&t, 5300, CELSIUS, &f);
    assert(f.sensors[BOOST_CENTIBAR].stamp == 5250 && f.sensors[ENGINE_RPM].stamp == 5000);
    telemetry_frame(&t, 15001, CELSIUS, &f);
    assert(f.sensors[SOOT].valid && !f.sensors[COOLANT_C].valid);
    telemetry_frame(&t, 45001, CELSIUS, &f);
    assert(!f.sensors[SOOT].valid);
    unsigned epoch = t.epoch;
    assert(receive(&t, "N57/1 CAP fffffffff 0 1 second", 100));
    assert(epoch != t.epoch && !t.data[0].valid);
}

static void link_states(void) {
    static const struct { const char *text; enum Link link; } steps[] = {
        {"Identificando ECU", LINK_SEARCHING}, {"Sin respuesta de la ECU / poner contacto", LINK_NO_ANSWER},
        {"Identificando ECU / FA", LINK_NO_ANSWER}, {"Servicio de diagnosis no disponible", LINK_NO_SERVICE},
        {"ECU identificada / valores de solo lectura", LINK_OK}, {"Registro detenido: almacenamiento no disponible", LINK_OK},
        {"Conexion ECU perdida / reintentando identificacion", LINK_LOST}, {"Identificando ECU / F7", LINK_LOST},
        {"ECU identificada / valores de solo lectura", LINK_OK}, {"Trabajo ECU rechazado / reintentando", LINK_LOST},
        {"ECU sin perfil de lectura compatible", LINK_UNSUPPORTED}
    };
    struct Telemetry t = {0};
    char packet[128];
    t.link = LINK_SEARCHING;
    for (unsigned i = 0; i < sizeof steps / sizeof *steps; ++i) {
        snprintf(packet, sizeof packet, "N57/1 T %s", steps[i].text);
        assert(receive(&t, packet, 0) && receive(&t, "N57/1 I ECU", 0) && t.link == steps[i].link);
    }
}

static int list_has(const char *text) { return strstr(list[0], text) != NULL; }

/* The reader has a folder for as long as its process exists. */
static int running(const char *data) {
    DIR *dir = opendir(data);
    int found = 0;
    for (struct dirent *e; dir && (e = readdir(dir));) found |= !strncmp(e->d_name, "r-", 2);
    if (dir) closedir(dir);
    return found;
}

int main(void) {
    char data[] = "out/session-XXXXXX";
    packets();
    sessions();
    link_states();
    boot(data);
    offered = CICFW_HOST_CAP_KEY | CICFW_HOST_CAP_VISIBILITY | CICFW_HOST_CAP_HMI_SCREEN | CICFW_HOST_CAP_HMI_POPUP;
    open_app(); choose_row(0);
    eventually(pixel(182, 305, 0xf04a3a) && showing());     /* collector to pixels: 0.72 bar */
    assert(sources == 1);
    /* Coolant alert: setup by hand, then a rising value. */
    press_key(CICFW_KEY_BACK, 1); choose_row(2);
    /* The reader calls it a DDE: the diesel sensors that this car has, and no others. */
    assert(native && count == 5 && !strcmp(list[0], "Boost: Off") && !strcmp(list[1], "Exhaust: Off"));
    assert(!strcmp(list[2], "Coolant: Off") && !strcmp(list[3], "Intake: Off") && !strcmp(list[4], "Manifold: Off"));
    choose_row(2); eventually(showing() && pixel(700, 114, 0xff7a2f));
    press_key(CICFW_KEY_PUSH, 1);   /* maximum on, at 92 */
    press_key(CICFW_KEY_CW, 2); press_key(CICFW_KEY_PUSH, 1);
    press_key(CICFW_KEY_CW, 1); press_key(CICFW_KEY_PUSH, 1);
    assert(!full && !native);
    FILE *hot = fopen("out/hot", "w"); assert(hot); fclose(hot);
    eventually(list_has("! Coolant 105"));      /* on the BMW menu, through refresh() */
    assert(refreshes > 0 && list_has("limit 92"));
    choose_row(0); assert(full); eventually(showing() && pixel(154, 118, 0xff7a2f));
    press_key(CICFW_KEY_PUSH, 1); assert(!full && !list_has("Coolant"));
    unlink("out/hot"); for (int i = 0; i < 60; ++i) tick();
    hot = fopen("out/hot", "w"); assert(hot); fclose(hot);
    choose_row(1); eventually(showing() && pixel(154, 118, 0xff7a2f));   /* over Session peaks */
    unlink("out/hot");
    eventually(!pixel(154, 118, 0xff7a2f));      /* closes by itself, screen stays */
    assert(full);
    /* The dashboard says why it is empty, until the engine is identified. */
    press_key(CICFW_KEY_BACK, 1); choose_row(0); eventually(showing() && !pixel(640, 428, 0x07090d));
    FILE *mute = fopen("out/mute", "w"); assert(mute); fclose(mute);
    visible(0); eventually(!showing()); for (int i = 0; i < 30; ++i) tick();
    visible(1); eventually(showing() && pixel(640, 428, 0x07090d));
    unlink("out/mute"); eventually(!pixel(640, 428, 0x07090d) && pixel(182, 305, 0xf04a3a));
    /* An interruption stops the collector, and coming back starts it again. */
    visible(0); visible(1);
    for (int i = 0; i < 20; ++i) tick();
    int before = sources;
    visible(0); eventually(!showing()); for (int i = 0; i < 30; ++i) tick();
    visible(1); eventually(sources == before + 1 && showing());
    /* Service mode ends the reader, and nothing starts it again. */
    press_key(CICFW_KEY_BACK, 1); choose_row(3); eventually(running(data));
    choose_row(0); eventually(!running(data) && strstr(list[0], "Engine reading is stopped"));
    before = sources;
    back_list(); open_app();
    choose_row(0); assert(asking); for (int i = 0; i < 40; ++i) tick();
    answer(0); restart_app(); open_app();
    for (int i = 0; i < 40; ++i) tick();
    assert(sources == before && !running(data));
    choose_row(0); answer(1); choose_row(0);
    eventually(sources == before + 1 && pixel(182, 305, 0xf04a3a) && showing());
    /* Set an alert, leave, and open the menu again: it warns without another push. */
    press_key(CICFW_KEY_BACK, 1); choose_row(2); choose_row(2);
    press_key(CICFW_KEY_PUSH, 1);
    press_key(CICFW_KEY_CW, 2); press_key(CICFW_KEY_PUSH, 1);
    test_keep_ms = 1500;
    press_key(CICFW_KEY_CW, 1); press_key(CICFW_KEY_PUSH, 1); assert(!full); eventually(!running(data));
    before = sources;
    hot = fopen("out/hot", "w"); assert(hot); fclose(hot);
    for (int i = 0; i < 20; ++i) tick();
    assert(sources == before);
    open_app(); eventually(list_has("! Coolant 105")); assert(!full && sources == before + 1);
    /* Our own redraws for that warning do not keep the reader running. */
    before = refreshes;
    for (int i = 0; i < 12; ++i) {
        if (i % 2) { hot = fopen("out/hot", "w"); assert(hot); fclose(hot); } else unlink("out/hot");
        for (int k = 0; k < 20; ++k) tick();
    }
    assert(refreshes > before && !running(data));
    unlink("out/hot");
    shutdown_app(data);
    puts("Telemetry, alerts and live lifecycle passed");
    return 0;
}
