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

bool usb_host_keyboard_connected(void) { return connected; }
bool usb_host_take_status_change(void) {
    bool changed = status_dirty;
    status_dirty = false;
    return changed;
}

void usb_host_init(void) {
    // PIO0 SM0/1/2; D+=GP10 and D-=GP11. Host is TinyUSB root-hub port 1.
    pio_usb_configuration_t config = PIO_USB_DEFAULT_CONFIG;
    config.pin_dp = 10;
    tuh_configure(1, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &config);
    tuh_init(1);
}

void usb_host_task(void) { tuh_task(); }

static bool was_down(hid_keyboard_report_t const *report, uint8_t code) {
    for (unsigned i = 0; i < 6; ++i) {
        if (report->keycode[i] == code) return true;
    }
    return false;
}

static void publish_differences(hid_keyboard_report_t const *current) {
    for (unsigned i = 0; i < 6; ++i) {
        uint8_t code = current->keycode[i];
        if (code > 3 && !was_down(&previous, code))
            key_events_publish((key_event_t){KEY_EVENT_PRESSED, code, current->modifier});
    }
    for (unsigned i = 0; i < 6; ++i) {
        uint8_t code = previous.keycode[i];
        if (code > 3 && !was_down(current, code))
            key_events_publish((key_event_t){KEY_EVENT_RELEASED, code, current->modifier});
    }
    // HID modifiers occupy eight separate bits, representing usages E0-E7.
    uint8_t changed = previous.modifier ^ current->modifier;
    for (unsigned bit = 0; bit < 8; ++bit) {
        uint8_t mask = (uint8_t)(1u << bit);
        if (changed & mask) {
            key_events_publish((key_event_t){
                current->modifier & mask ? KEY_EVENT_PRESSED : KEY_EVENT_RELEASED,
                (uint8_t)(0xE0u + bit), current->modifier});
        }
    }
}

// TinyUSB invokes these callbacks inside tuh_task(), still on Core 0.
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
