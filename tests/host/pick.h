/* Shared by the tests and the screen tour. Never part of the app. */
#ifndef TEST_PICK_H
#define TEST_PICK_H
#include "ui.h"

/* Turns in the open sensor list to a row and takes it. Zero when the list has no such row. */
static inline int test_pick(struct Ui *ui, int choice, uint32_t now) {
    int rows[UI_PICKER_ROWS], cursor, shows;
    for (int i = 0; i < UI_PICKER_ROWS; ++i) {
        if (!ui_picker(ui, rows, &cursor, &shows)) return 0;
        if (rows[cursor] == choice) {
            ui_key(ui, UI_PUSH, 0, now);
            return 1;
        }
        ui_key(ui, UI_TURN, 1, now);
    }
    return 0;
}
#endif
