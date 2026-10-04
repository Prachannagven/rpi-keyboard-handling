#pragma once

#include <stdbool.h>

// Core 0 entry points. PIO USB host and the native USB device share Core 0.
void usb_host_init(void);
void usb_host_task(void);
bool usb_host_keyboard_connected(void);
bool usb_host_take_status_change(void);
