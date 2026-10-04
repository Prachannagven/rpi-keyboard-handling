#pragma once

#include "tusb.h"

// Core 0 only. Reports preserve modifiers and all six boot-keyboard key slots.
void keyboard_bridge_receive(hid_keyboard_report_t const *report);
void keyboard_bridge_disconnect(void);
void keyboard_bridge_task(void);
