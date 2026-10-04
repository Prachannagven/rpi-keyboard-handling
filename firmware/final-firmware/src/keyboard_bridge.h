#pragma once

#include "tusb.h"

/**
  * @brief  Queue a complete physical keyboard state for laptop HID forwarding.
  * @param  report: Eight-byte boot-keyboard report to copy.
  * @retval None.
  * @note   Core 0 only; preserves modifiers and all six key slots.
  */
void keyboard_bridge_receive(hid_keyboard_report_t const *report);

/**
  * @brief  Queue an empty report so the laptop releases held keys.
  * @param  None.
  * @retval None.
  */
void keyboard_bridge_disconnect(void);

/**
  * @brief  Send a queued report when the native USB HID endpoint is ready.
  * @param  None.
  * @retval None.
  * @note   Call frequently from the Core 0 main loop.
  */
void keyboard_bridge_task(void);
