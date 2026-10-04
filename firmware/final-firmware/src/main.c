#include <stdint.h>

#include "hardware/clocks.h"
#include "key_events.h"
#include "flash_log.h"
#include "key_history.h"
#include "keyboard_bridge.h"
#include "pico/multicore.h"
#include "pico/flash.h"
#include "tusb.h"
#include "usb_host.h"

// Core 1 owns analysis state. Core 0 never reads or writes this history.
static volatile key_event_t last_observed_event;
static volatile bool observed_connected;
static key_history_t recent_presses;

/**
  * @brief  Retain recent key presses on Core 1 for future prediction work.
  * @param  None.
  * @retval Does not return; it polls events and flushes pages permanently.
  * @note   The ring stores HID keycodes and modifiers, not reconstructed text.
  */
static void analysis_core1_main(void) {
    key_history_init(&recent_presses);
    flash_log_init();
    key_event_t event;
    while (true) {
        if (key_events_try_get(&event)) {
            last_observed_event = event;
            if (event.kind == KEY_EVENT_CONNECTED) observed_connected = true;
            if (event.kind == KEY_EVENT_DISCONNECTED) observed_connected = false;
            if (event.kind == KEY_EVENT_PRESSED)
                key_history_record(&recent_presses, event.keycode, event.modifiers);
            flash_log_record(&event);
        } else {
            sleep_ms(1);
        }
        flash_log_flush_if_due();
    }
}

/**
  * @brief  Initialize clocks, cores, and both USB stacks, then run Core 0.
  * @param  None.
  * @retval Does not return during normal operation.
  * @note   Services the PIO USB host, native USB device, HID forwarding, and
  *         optional CDC status output in each iteration.
  */
int main(void) {
    // PIO USB needs a system clock divisible by 12 MHz.
    set_sys_clock_khz(120000, true);
    key_events_init();
    // Core 0 must participate when Core 1 briefly pauses flash execution.
    flash_safe_execute_core_init();
    multicore_launch_core1(analysis_core1_main);

    // Both USB stacks live on Core 0: PIO host port 1 and native device port 0.
    usb_host_init();
    tud_init(0);
    bool reported_log_full = false;

    while (true) {
        usb_host_task();
        tud_task();
        keyboard_bridge_task();

        // CDC remains a status channel; logged data stays in Pico flash.
        if (tud_cdc_connected() && tud_cdc_write_available() >= 64) {
            if (usb_host_take_status_change()) {
                char const *message = usb_host_keyboard_connected() ?
                    "Keyboard connected\r\n" : "Keyboard disconnected\r\n";
                tud_cdc_write_str(message);
            }
            if (!reported_log_full && flash_log_is_full()) {
                tud_cdc_write_str("Flash log full; recording stopped\r\n");
                reported_log_full = true;
            }
            tud_cdc_write_flush();
        }
    }
}
