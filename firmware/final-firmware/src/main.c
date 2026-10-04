#include <stdint.h>

#include "hardware/clocks.h"
#include "key_events.h"
#include "keyboard_bridge.h"
#include "pico/multicore.h"
#include "tusb.h"
#include "usb_host.h"

// Core 1 owns analysis only. It retains the latest observation for a debugger;
// no prediction logic is present yet.
static volatile key_event_t last_observed_event;
static volatile bool observed_connected;

/**
  * @brief  Receive observations on Core 1 for future analysis.
  * @param  None.
  * @retval Does not return; it waits for events in a permanent loop.
  * @note   Currently saves the latest event and connection state for a debugger.
  */
static void analysis_core1_main(void) {
    key_event_t event;
    while (true) {
        key_events_wait(&event);
        last_observed_event = event;
        if (event.kind == KEY_EVENT_CONNECTED) observed_connected = true;
        if (event.kind == KEY_EVENT_DISCONNECTED) observed_connected = false;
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
    multicore_launch_core1(analysis_core1_main);

    // Both USB stacks live on Core 0: PIO host port 1 and native device port 0.
    usb_host_init();
    tud_init(0);

    while (true) {
        usb_host_task();
        tud_task();
        keyboard_bridge_task();

        // CDC is only for status. HID reports are sent by keyboard_bridge_task().
        if (tud_cdc_connected() && tud_cdc_write_available() >= 32) {
            if (usb_host_take_status_change()) {
                char const *message = usb_host_keyboard_connected() ?
                    "Keyboard connected\r\n" : "Keyboard disconnected\r\n";
                tud_cdc_write_str(message);
            }
            tud_cdc_write_flush();
        }
    }
}
