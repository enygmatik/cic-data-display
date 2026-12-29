#include "adapters/os/os.h"
#include "ports/source.h"
#include "values.h"

/* The test changes these to see the screens follow. */
volatile int test_boost = 84, test_vary, test_break;
volatile int test_running, test_mute;
volatile int test_hold, test_held;      /* stop between the question whether to read and the reading */
volatile unsigned test_mask;
const char *volatile test_identity = "DDE / D73N57B0 N57";

int source_session(struct App *app) {
    uint32_t last = now_ms();
    int searching = 1;
    for (struct Need need; !test_break && (need = app_need(app)).run;) {
        struct DashboardFrame frame;
        uint32_t now = now_ms();
        test_running = 1;
        test_mask = need.mask;
        frame.unit = CELSIUS;
        test_frame(&frame);
        if (test_vary) ++test_boost;
        frame.sensors[BOOST_CENTIBAR].value = test_boost;
        for (int i = 0; i < SENSOR_COUNT; ++i) frame.sensors[i].stamp = test_mute == MUTE_REPEATED ? last : now;
        if (test_mute != MUTE_REPEATED) last = now;
        for (int i = 0; test_mute == MUTE_ALL && i < SENSOR_COUNT; ++i) frame.sensors[i].valid = 0;
        app_link(app, test_mute != MUTE_ALL ? LINK_OK : searching ? LINK_SEARCHING : LINK_NO_ANSWER);
        searching = 0;
        while (test_hold) { test_held = 1; pause_ms(1); }
        test_held = 0;
        app_publish(app, &frame, 0x03ffffffu, test_mute == MUTE_ALL ? NULL : test_identity);
        pause_ms(100);
    }
    test_running = 0;
    if (test_break) app_link(app, LINK_STOPPED);
    return test_break;
}
