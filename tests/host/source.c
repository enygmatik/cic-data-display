#include "adapters/os/os.h"
#include "ports/source.h"
#include "values.h"

int source_session(struct App *app) {
    while (app_need(app).run) {
        struct DashboardFrame frame;
        uint32_t now = now_ms();
        frame.unit = CELSIUS;
        test_frame(&frame);
        for (int i = 0; i < SENSOR_COUNT; ++i) frame.sensors[i].stamp = now;
        app_publish(app, &frame, 0x03ffffffu, "DDE / D73N57B0 N57");
        pause_ms(100);
    }
    return 0;
}
