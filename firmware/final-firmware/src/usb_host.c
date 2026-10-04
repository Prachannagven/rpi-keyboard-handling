#include "usb_host.h"

#include <string.h>

#include "key_events.h"
#include "keyboard_bridge.h"
#include "pio_usb.h"
#include "tusb.h"

// Core 0 owns both TinyUSB stacks and the previous boot-keyboard report.
static uint8_t keyboard_addr;
static uint8_t keyboard_instance;
static hid_keyboard_report_t previous;
static bool connected;
static bool status_dirty;

/**
  * @brief  Read whether the selected physical keyboard is mounted.
  * @param  None.
  * @retval true when a keyboard interface is selected; false otherwise.
  * @note   Read only on Core 0; Core 1 receives separate connection events.
  */
bool usb_host_keyboard_connected(void) { return connected; }

/**
  * @brief  Consume the pending connected/disconnected status notification.
  * @param  None.
  * @retval true if the status changed since the previous call; false otherwise.
  * @note   The Core 0 main loop uses this to print one CDC status message.
  */
bool usb_host_take_status_change(void) {
    bool changed = status_dirty;
    status_dirty = false;
    return changed;
}

/**
  * @brief  Configure GP10/GP11 as PIO USB host and initialize TinyUSB port 1.
  * @param  None.
  * @retval None.
  * @note   Uses Pico-PIO-USB defaults for PIO0 and state machines 0, 1, 2.
  */
void usb_host_init(void) {
    // PIO0 SM0/1/2; D+=GP10 and D-=GP11. Host is TinyUSB root-hub port 1.
    pio_usb_configuration_t config = PIO_USB_DEFAULT_CONFIG;
    config.pin_dp = 10;
    tuh_configure(1, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &config);
    tuh_init(1);
}

/**
  * @brief  Service the PIO USB host state machine and its queued events.
  * @param  None.
  * @retval None.
  * @note   tuh_task() invokes the host HID callbacks below on Core 0.
  */
void usb_host_task(void) { tuh_task(); }

/**
  * @brief  Check whether one HID usage appears in a boot-keyboard report.
  * @param  report: Report whose six non-modifier key slots are searched.
  * @param  code: HID keyboard usage to find.
  * @retval true when code is present; false otherwise.
  */
static bool was_down(hid_keyboard_report_t const *report, uint8_t code) {
    for (unsigned i = 0; i < 6; ++i) {
        if (report->keycode[i] == code) return true;
    }
    return false;
}

/**
  * @brief  Publish press/release transitions between previous and new reports.
  * @param  current: New complete keyboard state to compare with previous.
  * @retval None. The previous report is not changed by this helper.
  * @note   Includes modifier-bit transitions as HID usages 0xE0 through 0xE7.
  */
static void publish_differences(hid_keyboard_report_t const *current) {
    for (unsigned i = 0; i < 6; ++i) {
        uint8_t code = current->keycode[i];
        if (code > 3 && !was_down(&previous, code))
            key_events_publish((key_event_t){.kind = KEY_EVENT_PRESSED,
                                             .keycode = code, .modifiers = current->modifier});
    }
    for (unsigned i = 0; i < 6; ++i) {
        uint8_t code = previous.keycode[i];
        if (code > 3 && !was_down(current, code))
            key_events_publish((key_event_t){.kind = KEY_EVENT_RELEASED,
                                             .keycode = code, .modifiers = current->modifier});
    }
    // HID modifiers occupy eight separate bits, representing usages E0-E7.
    uint8_t changed = previous.modifier ^ current->modifier;
    for (unsigned bit = 0; bit < 8; ++bit) {
        uint8_t mask = (uint8_t)(1u << bit);
        if (changed & mask) {
            key_events_publish((key_event_t){
                .kind = current->modifier & mask ? KEY_EVENT_PRESSED : KEY_EVENT_RELEASED,
                .keycode = (uint8_t)(0xE0u + bit), .modifiers = current->modifier});
        }
    }
}

// TinyUSB invokes these callbacks inside tuh_task(), still on Core 0.
/**
  * @brief  Select the first mounted boot-keyboard HID interface.
  * @param  dev_addr: TinyUSB address of the newly enumerated USB device.
  * @param  instance: HID interface index within that device.
  * @param  desc_report: HID report descriptor supplied by TinyUSB; unused here.
  * @param  desc_len: Length of desc_report; unused here.
  * @retval None. Non-keyboard or additional keyboard interfaces are ignored.
  * @note   Records connected status and requests the first input report.
  */
void tuh_hid_mount_cb(uint8_t dev_addr, uint8_t instance,
                      uint8_t const *desc_report, uint16_t desc_len) {
    (void)desc_report;
    (void)desc_len;
    if (connected || tuh_hid_interface_protocol(dev_addr, instance) != HID_ITF_PROTOCOL_KEYBOARD) return;
    keyboard_addr = dev_addr;
    keyboard_instance = instance;
    memset(&previous, 0, sizeof(previous));
    connected = true;
    status_dirty = true;
    key_events_publish((key_event_t){.kind = KEY_EVENT_CONNECTED});
    tuh_hid_receive_report(dev_addr, instance);
}

/**
  * @brief  Release held keys and clear state when the selected keyboard leaves.
  * @param  dev_addr: TinyUSB address of the removed USB device.
  * @param  instance: HID interface index being removed.
  * @retval None. Unselected interfaces do not change passthrough state.
  * @note   Sends an empty report toward the laptop and a disconnect event to
  *         Core 1.
  */
void tuh_hid_umount_cb(uint8_t dev_addr, uint8_t instance) {
    if (!connected || dev_addr != keyboard_addr || instance != keyboard_instance) return;
    hid_keyboard_report_t empty = {0};
    publish_differences(&empty);
    memset(&previous, 0, sizeof(previous));
    keyboard_bridge_disconnect();
    connected = false;
    status_dirty = true;
    key_events_publish((key_event_t){.kind = KEY_EVENT_DISCONNECTED});
}

/**
  * @brief  Forward a changed boot-keyboard report and publish its transitions.
  * @param  dev_addr: TinyUSB address that produced the input report.
  * @param  instance: HID interface index that produced the report.
  * @param  data: Raw report bytes from the physical keyboard.
  * @param  len: Number of received bytes; must equal the boot report size.
  * @retval None. Always requests another report for the selected interface.
  * @note   Called by tuh_task() on Core 0. Identical successive reports cause
  *         no new passthrough or analysis event.
  */
void tuh_hid_report_received_cb(uint8_t dev_addr, uint8_t instance,
                                uint8_t const *data, uint16_t len) {
    if (connected && dev_addr == keyboard_addr && instance == keyboard_instance) {
        // TinyUSB selects boot protocol by default. Its keyboard report is 8 bytes
        // with no report ID. Do not reinterpret larger/custom reports as that type.
        if (len == sizeof(hid_keyboard_report_t)) {
            hid_keyboard_report_t current;
            memcpy(&current, data, sizeof(current));
            if (memcmp(&current, &previous, sizeof(current)) != 0) {
                keyboard_bridge_receive(&current);
                publish_differences(&current);
                previous = current;
            }
        }
        tuh_hid_receive_report(dev_addr, instance);
    }
}
