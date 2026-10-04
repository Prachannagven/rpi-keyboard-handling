#include <string.h>
#include "tusb.h"

// Native USB presents a keyboard HID interface plus CDC status serial.
static tusb_desc_device_t const device = {
    .bLength = sizeof(tusb_desc_device_t), .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200, .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON, .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE, .idVendor = 0xCafe,
    .idProduct = 0x4012, .bcdDevice = 0x0100,
    .iManufacturer = 1, .iProduct = 2, .iSerialNumber = 3,
    .bNumConfigurations = 1,
};

/**
  * @brief  Supply the laptop-facing USB device descriptor to TinyUSB.
  * @param  None.
  * @retval Pointer to the static device descriptor.
  * @note   Called during native USB enumeration on Core 0.
  */
uint8_t const *tud_descriptor_device_cb(void) { return (uint8_t const *)&device; }

static uint8_t const hid_report[] = {TUD_HID_REPORT_DESC_KEYBOARD()};

/**
  * @brief  Describe the native USB HID interface as a boot keyboard.
  * @param  instance: TinyUSB HID device interface index; only index zero exists.
  * @retval Pointer to the static keyboard report descriptor.
  */
uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance) {
    (void)instance;
    return hid_report;
}

static uint8_t const configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, 3, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_HID_DESC_LEN, 0, 100),
    TUD_CDC_DESCRIPTOR(0, 4, 0x81, 8, 0x02, 0x82, 64),
    TUD_HID_DESCRIPTOR(2, 5, HID_ITF_PROTOCOL_KEYBOARD, sizeof(hid_report),
                       0x83, CFG_TUD_HID_EP_BUFSIZE, 1),
};

/**
  * @brief  Supply the composite CDC plus HID configuration descriptor.
  * @param  index: Requested configuration index; only index zero is configured.
  * @retval Pointer to the static configuration descriptor.
  * @note   The descriptor defines two CDC interfaces and one keyboard HID
  *         interface on the Pico's native USB peripheral.
  */
uint8_t const *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return configuration;
}

static char const *const strings[] = {
    "", "Pico project", "Keyboard passthrough", "0001", "Keyboard status CDC",
    "Keyboard HID",
};
static uint16_t string_buffer[32];

/**
  * @brief  Supply a USB language or UTF-16 string descriptor.
  * @param  index: String index requested by the laptop; zero means language ID.
  * @param  langid: Requested language ID; currently unused.
  * @retval Pointer to the static string buffer, or NULL for an unknown index.
  * @note   TinyUSB consumes the buffer during native USB enumeration on Core 0.
  */
uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    if (index == 0) {
        string_buffer[0] = (TUSB_DESC_STRING << 8) | 4;
        string_buffer[1] = 0x0409;
        return string_buffer;
    }
    if (index >= sizeof(strings) / sizeof(strings[0])) return NULL;
    size_t count = strlen(strings[index]);
    if (count > 31) count = 31;
    string_buffer[0] = (TUSB_DESC_STRING << 8) | (uint16_t)(2 * count + 2);
    for (size_t i = 0; i < count; ++i) string_buffer[i + 1] = strings[index][i];
    return string_buffer;
}
