#include "host/cfw.h"
#include "adapters/reader/telemetry.h"
#include "core/ui.h"
#include <dirent.h>
#include <sys/wait.h>

static int receive(struct Telemetry *t, const char *msg, uint32_t now) {
    return telemetry_receive(t, msg, strlen(msg), now);
}

static void packets(void) {
    struct Telemetry t = {0};
    struct DashboardFrame f;
    assert(!receive(&t, "N57/1 S 1 90 200 1", 200));
    assert(receive(&t, "N57/1 CAP 121f 0 1 DDE test", 200));
    assert(receive(&t, "N57/1 S 3 1870 200 1", 200));
    assert(receive(&t, "N57/1 S 4 1020 180 1", 200));
    assert(!receive(&t, "N57/1 P 2760 350 200 1", 200));
    assert(!receive(&t, "N57/1 S 0 2760 200 1", 200));
    assert(receive(&t, "N57/1 S 1 91.6 200 1", 200));
    assert(!receive(&t, "N57/1 S 1 80 199 1", 200));
    assert(!receive(&t, "N57/1 S 1 80 200 99", 200));
    assert(!receive(&t, "N57/1 S 1 NaN 200 1", 200));
    assert(!receive(&t, "N57/1 S 1 80 200 1 bad", 200));
    assert(!receive(&t, "N57/1 S 12 1200 200 1", 200));
    telemetry_frame(&t, 200, &f);
    assert(f.sensors[BOOST_CENTIBAR].valid && f.sensors[BOOST_CENTIBAR].value == 85);
    assert(f.sensors[COOLANT_C].value == 92);
    assert(receive(&t, "N57/1 X 4", 210));
    telemetry_frame(&t, 210, &f);
    assert(!f.sensors[BOOST_CENTIBAR].valid);
    telemetry_frame(&t, 6201, &f);
    assert(!f.sensors[MANIFOLD].valid && f.sensors[COOLANT_C].valid);
    assert(receive(&t, "N57/1 I no identity", 2201));
    telemetry_frame(&t, 2201, &f);
    assert(!f.sensors[COOLANT_C].valid);
    assert(receive(&t, "N57/1 CAP 2 0 0 test", 5));
    assert(!receive(&t, "N57/1 S 2 85 5 1", 5));
    assert(receive(&t, "N57/1 S 1 0 4294967290 1", 5));
    telemetry_frame(&t, 5, &f);
    assert(f.sensors[COOLANT_C].valid && f.sensors[COOLANT_C].value == 0);
}

static void sessions(void) {
    struct Telemetry t = {0};
    struct DashboardFrame f;
    static struct Ui ui;
    assert(receive(&t, "N57/1 CAP fffffffff 0 1 first", 0));
    assert(receive(&t, "N57/1 S 3 2000 0 1", 0));
    assert(receive(&t, "N57/1 S 27 0.97 0 1", 0));
    assert(receive(&t, "N57/1 S 31 4.78 0 1", 0));
    assert(!receive(&t, "N57/1 S 32 1 0 1", 0));
    assert(receive(&t, "N57/1 S 15 12.6 0 1", 0));
    assert(receive(&t, "N57/1 S 1 94 0 1", 0));
    telemetry_frame(&t, 0, &f);
    ui.capabilities = ~0u;
    ui_select(&ui, 0, 0);
    ui_sample(&ui, &f);
    assert(f.sensors[LOW_FUEL].value == 478);
    assert(receive(&t, "N57/1 S 3 1500 201 1", 201));
    telemetry_frame(&t, 201, &f);
    ui_sample(&ui, &f);
    assert(receive(&t, "N57/1 S 9 40 5000 1", 5000));
    assert(receive(&t, "N57/1 X 31", 5000));
    telemetry_frame(&t, 5000, &f);
    assert(!f.sensors[LOW_FUEL].valid);
    assert(ui.peaks.sensors[MANIFOLD].value == 2000 && ui.peaks.sensors[LAMBDA1].value == 97);
    assert(receive(&t, "N57/1 S 3 1800 5300 1", 5300) && receive(&t, "N57/1 S 4 1000 5250 1", 5300));
    telemetry_frame(&t, 5300, &f);
    assert(f.sensors[BOOST_CENTIBAR].stamp == 5250 && f.sensors[INTAKE_C].stamp == 5000);
    telemetry_frame(&t, 15001, &f);
    assert(f.sensors[SOOT].valid && !f.sensors[COOLANT_C].valid);
    telemetry_frame(&t, 45001, &f);
    assert(!f.sensors[SOOT].valid);
    assert(receive(&t, "N57/1 CAP fffffffff 0 1 second", 100));
    assert(!t.data[3].valid);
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

/* The reader's stand-in reports a hot engine while this file exists. */
static void heat(int on) {
    if (!on) { unlink("out/hot"); return; }
    FILE *f = fopen("out/hot", "w");
    assert(f && !fclose(f));
}
static void wait_ms(int ms) { for (int i = 0; i < ms / 10; ++i) tick(); }
static void choose(const char *text) {
    int row = 0;
    while (row < count && strcmp(list[row], text)) ++row;
    assert(row < count);
    choose_row(row);
}
static int list_has(const char *text) { return strstr(list[0], text) != NULL; }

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
    offered = CICFW_HOST_CAP_VISIBILITY | CICFW_HOST_CAP_HMI_SCREEN | CICFW_HOST_CAP_HMI_POPUP;
    open_app(); choose_row(0);
    eventually(list_has("Engine data OK") && !strcmp(list[5], "Boost: 0.72 bar") && !strcmp(list[1], "Coolant: 92 °C"));
    assert(sources == 1 && native && count == 8 && !strcmp(title, "Engine") && !strcmp(list[2], "Oil: --"));
    back_list(); choose_row(2);
    assert(native && count == 4 && !strcmp(list[0], "Coolant: Off") && !strcmp(list[1], "Intake: Off"));
    assert(!strcmp(list[2], "Exhaust: Off") && !strcmp(list[3], "Boost: Off"));
    choose_row(0); choose_row(0); choose("92 °C");
    assert(!strcmp(title, "Coolant") && !strcmp(list[0], "Maximum: 92 °C") && count == 3);
    back_list();
    heat(1); eventually(list_has("! Coolant 105")); assert(refreshes > 0 && list_has("limit 92") && count == 5);
    wait_ms(1100); choose_row(0); assert(!native && count == 4 && !list_has("Coolant"));    /* confirmed on the menu */
    choose_row(0); eventually(!strcmp(list[1], "Coolant: 105 °C HIGH")); assert(list_has("Engine data OK"));
    heat(0); eventually(!strcmp(list[1], "Coolant: 92 °C"));
    heat(1); eventually(list_has("! Coolant 105")); choose_row(0); assert(native && list_has("Engine data OK"));
    back_list(); heat(0); wait_ms(600);
    choose_row(1); eventually(!strcmp(title, "Session peaks") && !strcmp(list[0], "Coolant: 105 °C") && count == 8);
    heat(1); eventually(list_has("! Coolant 105") && count == 9);
    heat(0); eventually(!list_has("!") && count == 8);
    back_list(); wait_ms(1100); choose_row(0); eventually(list_has("Engine data OK"));
    FILE *mute = fopen("out/mute", "w"); assert(mute); fclose(mute);
    eventually(list_has("No answer. Ignition on?") && !strcmp(list[1], "Coolant: --"));
    unlink("out/mute"); eventually(list_has("Engine data OK") && !strcmp(list[1], "Coolant: 92 °C"));
    back_list(); choose_row(3); eventually(running(data));
    choose_row(0); eventually(!running(data) && strstr(list[0], "Engine reading is stopped"));
    int before = sources;
    back_list(); open_app();
    choose_row(0); assert(asking); wait_ms(400);
    answer(0); restart_app(); open_app();
    wait_ms(400);
    assert(sources == before && !running(data));
    choose_row(0); answer(1); choose_row(0);
    eventually(sources == before + 1 && !strcmp(list[1], "Coolant: 92 °C"));
    /* A phone call hides the list for longer than reading goes on. */
    test_keep_ms = 300; visible(0); eventually(!running(data)); before = sources; wait_ms(300); assert(sources == before);
    visible(1); eventually(sources == before + 1 && list_has("Engine data OK") && !strcmp(list[1], "Coolant: 92 °C"));
    test_keep_ms = 60000;
    /* The limit from before the restart is still there. */
    back_list(); choose_row(2); assert(!strcmp(list[0], "Coolant: max 92 °C"));
    test_keep_ms = 1500; back_list(); eventually(!running(data));
    before = sources; heat(1); wait_ms(200); assert(sources == before);
    open_app(); eventually(list_has("! Coolant 105")); assert(sources == before + 1);
    /* Redrawing for a warning does not keep the reader going. */
    before = refreshes;
    for (int i = 0; i < 12; ++i) { heat(i % 2); wait_ms(200); }
    assert(refreshes > before && !running(data));
    heat(0);
    /* Without a limit there is no file, and the folder can go. */
    char limits[64]; snprintf(limits, sizeof limits, "%s/limits", data);
    assert(!access(limits, F_OK));
    test_keep_ms = 60000; open_app(); choose_row(0); eventually(!strcmp(list[1], "Coolant: 92 °C")); back_list(); wait_ms(1100);
    choose_row(2); choose("Coolant: max 92 °C"); choose_row(0); choose("Off"); eventually(access(limits, F_OK));
    /* No reader stays behind, however often the app starts. */
    back_list();
    for (int i = 0; i < 20; ++i) { choose_row(0); eventually(running(data)); restart_app(); open_app(); }
    shutdown_app(data);
    assert(waitpid(-1, NULL, WNOHANG) < 0 && errno == ECHILD);
    puts("Telemetry, alerts and live lifecycle passed");
    return 0;
}
