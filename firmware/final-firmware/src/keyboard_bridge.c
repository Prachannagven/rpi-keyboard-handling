#include "keyboard_bridge.h"

#include <string.h>

// Host and device TinyUSB tasks and this ring all run on Core 0. The ring keeps
// short presses when the laptop's interrupt endpoint is temporarily busy.
#define REPORT_QUEUE_DEPTH 32
static hid_keyboard_report_t reports[REPORT_QUEUE_DEPTH];
static uint8_t head;
static uint8_t tail;
static uint8_t count;
static hid_keyboard_report_t current;

static void enqueue(hid_keyboard_report_t const *report) {
    if (count == REPORT_QUEUE_DEPTH) {
        // A full queue must never leave a key logically stuck on the laptop.
        // Resynchronize to the newest complete state; older transitions are lost.
        head = tail = count = 0;
    }
    reports[tail] = *report;
    tail = (uint8_t)((tail + 1) % REPORT_QUEUE_DEPTH);
    ++count;
}

void keyboard_bridge_receive(hid_keyboard_report_t const *report) {
    current = *report;
    enqueue(report);
}

void keyboard_bridge_disconnect(void) {
    hid_keyboard_report_t empty = {0};
    current = empty;
    enqueue(&empty); // Release every key held when the physical keyboard vanished.
}

void tud_mount_cb(void) {
    // The laptop may have reconnected after many reports accumulated. Start
    // from the keyboard's current state rather than replaying stale key presses.
    head = tail = count = 0;
    enqueue(&current);
}

void tud_umount_cb(void) {
    head = tail = count = 0;
}

void keyboard_bridge_task(void) {
    if (!count || !tud_hid_ready()) return;
    hid_keyboard_report_t const *report = &reports[head];
    if (tud_hid_keyboard_report(0, report->modifier, report->keycode)) {
        head = (uint8_t)((head + 1) % REPORT_QUEUE_DEPTH);
        --count;
    }
}

// These device callbacks also run on Core 0, from tud_task(). The host may ask
// for the current report or send LED state (e.g. Caps Lock). LED forwarding to
// the physical keyboard can be added later; key forwarding does not depend on it.
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id,
                               hid_report_type_t report_type, uint8_t *buffer,
                               uint16_t reqlen) {
    (void)instance;
    (void)report_id;
    if (report_type != HID_REPORT_TYPE_INPUT || reqlen < sizeof(current)) return 0;
    memcpy(buffer, &current, sizeof(current));
    return sizeof(current);
}

void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id,
                          hid_report_type_t report_type, uint8_t const *buffer,
                          uint16_t bufsize) {
    (void)instance;
    (void)report_id;
    (void)report_type;
    (void)buffer;
    (void)bufsize;
}
