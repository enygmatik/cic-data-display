#ifndef CIC_TRANSPORT_H
#define CIC_TRANSPORT_H
#include "core/ui.h"
#include <stdint.h>
#define SCREEN_VERSION 6u
struct ScreenMessage {
    uint32_t version, size;
    int32_t visible;
    struct Ui ui;
};
/* One datagram. 2048 bytes is the most a local socket takes by default on BSD-derived systems,
 * in case asking for more room is refused. */
_Static_assert(sizeof(struct ScreenMessage) <= 2048, "the snapshot no longer fits one default datagram");
enum { SCREEN_ROOM = 4 * sizeof(struct ScreenMessage) };
enum { REPLY_READY = 1 };
#endif
