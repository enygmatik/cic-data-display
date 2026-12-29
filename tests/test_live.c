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

#define HOT "Coolant 105 °C, limit 92 °C"
/* The reader's stand-in reports a hot engine, or answers nothing, while these files exist. */
static void flag(const char *path, int on) {
    if (!on) { unlink(path); return; }
    FILE *f = fopen(path, "w");
    assert(f && !fclose(f));
}
static void heat(int on) { flag("out/hot", on); }
static void mute(int on) { flag("out/mute", on); }
static void wait_ms(int ms) { for (int i = 0; i < ms / 10; ++i) tick(); }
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
    choose_row(0); choose("92 °C"); assert(!strcmp(title, "Alerts") && !strcmp(list[0], "Coolant: max 92 °C"));
    back_list();
    heat(1); eventually(!strcmp(line, HOT)); assert(!native && count == 4);
    choose_row(0); eventually(!strcmp(list[1], "!- Coolant (HIGH): 105 °C")); assert(list_has("Engine data OK"));
    heat(0); eventually(!strcmp(list[1], "Coolant: 92 °C") && !*line);
    back_list(); choose_row(1); eventually(!strcmp(title, "Session peaks") && !strcmp(list[0], "Coolant: 105 °C") && count == 8);
    back_list(); choose_row(0); eventually(list_has("Engine data OK"));
    mute(1);
    eventually(list_has("No answer. Ignition on?") && !strcmp(list[1], "Coolant: --"));
    mute(0); eventually(list_has("Engine data OK") && !strcmp(list[1], "Coolant: 92 °C"));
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
    char limits[64]; snprintf(limits, sizeof limits, "%s/limits", data);
    assert(!access(limits, F_OK));
    test_keep_ms = 300; before = sources; visible(0); wait_ms(900); assert(running(data) && sources == before);
    heat(1); eventually(!strcmp(line, HOT)); heat(0); eventually(!*line);
    test_silent_ms = 500; test_check_ms = 1000; test_answer_ms = 500;
    mute(1);
    eventually(!running(data)); before = sources; wait_ms(300); assert(!running(data) && sources == before);
    eventually(sources == before + 1); eventually(!running(data));
    mute(0); heat(1); test_answer_ms = 3000; eventually(!strcmp(line, HOT)); wait_ms(1200); assert(running(data));
    heat(0); test_silent_ms = test_check_ms = 60000; test_answer_ms = 20000;
    visible(1); back_list(); choose_row(2); choose("Coolant: max 92 °C"); choose("Off"); eventually(access(limits, F_OK));
    visible(0); eventually(!running(data)); before = sources; wait_ms(300); assert(sources == before);
    visible(1); eventually(sources == before + 1 && running(data));
    test_keep_ms = 1500; back_list(); eventually(!running(data)); test_keep_ms = 60000;
    /* No reader stays behind, however often the app starts. */
    for (int i = 0; i < 20; ++i) { choose_row(0); eventually(running(data)); restart_app(); open_app(); }
    shutdown_app(data);
    assert(waitpid(-1, NULL, WNOHANG) < 0 && errno == ECHILD);
    puts("Telemetry, alerts and live lifecycle passed");
    return 0;
}
