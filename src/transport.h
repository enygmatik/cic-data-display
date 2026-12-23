/* Adapter to renderer datagrams. Both programs ship together in one package. */
#ifndef CIC_TRANSPORT_H
#define CIC_TRANSPORT_H
#include "ui.h"
#define SCREEN_VERSION 1u
struct ScreenMessage {
    uint32_t version, size;
    int32_t visible;
    struct Ui ui;
};
enum { REPLY_READY = 1, REPLY_FAILED };
#endif
