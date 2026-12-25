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
_Static_assert(sizeof(struct Ui) == 940, "struct Ui changed: change SCREEN_VERSION and this size");
/* One datagram. 2048 bytes is the most a local socket takes by default on BSD-derived systems,
 * in case asking for more room is refused. */
_Static_assert(sizeof(struct ScreenMessage) <= 2048, "the snapshot no longer fits one default datagram");
enum { SCREEN_ROOM = 4 * sizeof(struct ScreenMessage) };
enum { REPLY_READY = 1 };
/* The module binds SCREEN_APP and the renderer binds SCREEN_VIEW, both in a folder the module makes.
 * The renderer is started with that folder, the graphics library and the module's process id,
 * or with SCREEN_RESTORE and the graphics library to give the screen back to the car. */
#define SCREEN_APP "app"
#define SCREEN_VIEW "view"
#define SCREEN_RESTORE "--restore"
#endif
