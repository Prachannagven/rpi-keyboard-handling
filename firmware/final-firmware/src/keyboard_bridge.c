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

/**
  * @brief  Copy one complete boot-keyboard report into the Core 0 output ring.
  * @param  report: Keyboard state to queue for the laptop.
  * @retval None. If full, old pending reports are discarded before this copy.
  * @note   Keeping the newest full state lets the laptop recover held-key state.
  */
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

/**
  * @brief  Save a physical keyboard state and schedule it for HID forwarding.
  * @param  report: Newly received eight-byte boot-keyboard report.
  * @retval None.
  * @note   Called on Core 0 by the TinyUSB host report callback.
  */
void keyboard_bridge_receive(hid_keyboard_report_t const *report) {
    current = *report;
    enqueue(report);
}

/**
  * @brief  Schedule an all-released report when the physical keyboard leaves.
  * @param  None.
  * @retval None.
  * @note   Prevents keys from remaining logically held on the laptop.
  */
void keyboard_bridge_disconnect(void) {
    hid_keyboard_report_t empty = {0};
    current = empty;
    enqueue(&empty); // Release every key held when the physical keyboard vanished.
}

/**
  * @brief  Restart HID forwarding from current state after laptop enumeration.
  * @param  None.
  * @retval None.
  * @note   TinyUSB device callback invoked on Core 0 from tud_task().
  */
void tud_mount_cb(void) {
    // The laptop may have reconnected after many reports accumulated. Start
    // from the keyboard's current state rather than replaying stale key presses.
    head = tail = count = 0;
    enqueue(&current);
}

/**
  * @brief  Discard pending laptop-bound reports when native USB disconnects.
  * @param  None.
  * @retval None.
  * @note   TinyUSB device callback invoked on Core 0 from tud_task().
  */
void tud_umount_cb(void) {
    head = tail = count = 0;
}

/**
  * @brief  Send the oldest queued keyboard state when the HID endpoint is ready.
  * @param  None.
  * @retval None. A busy or unavailable endpoint leaves the report queued.
  * @note   Called once per Core 0 main-loop iteration; never waits for USB.
  */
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
/**
  * @brief  Return the latest keyboard state for a laptop HID GET_REPORT request.
  * @param  instance: TinyUSB device HID interface index; only one is configured.
  * @param  report_id: Requested report ID; boot keyboard uses ID zero.
  * @param  report_type: Requested HID report type; input is supported.
  * @param  buffer: Destination provided by TinyUSB for report bytes.
  * @param  reqlen: Number of bytes available in buffer.
  * @retval Eight bytes for a valid input request; zero otherwise.
  */
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id,
                               hid_report_type_t report_type, uint8_t *buffer,
                               uint16_t reqlen) {
    (void)instance;
    (void)report_id;
    if (report_type != HID_REPORT_TYPE_INPUT || reqlen < sizeof(current)) return 0;
    memcpy(buffer, &current, sizeof(current));
    return sizeof(current);
}

/**
  * @brief  Handle a laptop HID SET_REPORT request for the keyboard interface.
  * @param  instance: TinyUSB device HID interface index.
  * @param  report_id: Output report ID supplied by the laptop.
  * @param  report_type: HID report type, commonly output for keyboard LEDs.
  * @param  buffer: Bytes supplied by the laptop.
  * @param  bufsize: Number of supplied bytes.
  * @retval None. LED output is currently ignored.
  */
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id,
                          hid_report_type_t report_type, uint8_t const *buffer,
                          uint16_t bufsize) {
    (void)instance;
    (void)report_id;
    (void)report_type;
    (void)buffer;
    (void)bufsize;
}
