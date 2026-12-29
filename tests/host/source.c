#include "adapters/os/os.h"
#include "ports/source.h"
#include "values.h"

/* The test changes these to see the screens follow. */
volatile int test_boost = 84, test_vary, test_break;
volatile int test_running;
volatile unsigned test_mask;
const char *volatile test_identity = "DDE / D73N57B0 N57";

int source_session(struct App *app) {
    for (struct Need need; !test_break && (need = app_need(app)).run;) {
        struct DashboardFrame frame;
        uint32_t now = now_ms();
        test_running = 1;
        test_mask = need.mask;
        frame.unit = CELSIUS;
        test_frame(&frame);
        if (test_vary) ++test_boost;
        frame.sensors[BOOST_CENTIBAR].value = test_boost;
        for (int i = 0; i < SENSOR_COUNT; ++i) frame.sensors[i].stamp = now;
        app_link(app, LINK_OK);
        app_publish(app, &frame, 0x03ffffffu, test_identity);
        pause_ms(100);
    }
    test_running = 0;
    if (test_break) app_link(app, LINK_STOPPED);
    return test_break;
}
