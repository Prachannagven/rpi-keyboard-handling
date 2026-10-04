#pragma once

#include <stdbool.h>

/**
  * @brief  Configure and initialize the GP10/GP11 PIO USB host on Core 0.
  * @param  None.
  * @retval None.
  */
void usb_host_init(void);

/**
  * @brief  Run one TinyUSB host task iteration on Core 0.
  * @param  None.
  * @retval None.
  */
void usb_host_task(void);

/**
  * @brief  Query the selected physical keyboard's connection state.
  * @param  None.
  * @retval true when connected; false otherwise.
  */
bool usb_host_keyboard_connected(void);

/**
  * @brief  Check and clear a pending change in keyboard connection state.
  * @param  None.
  * @retval true if the state changed; false otherwise.
  */
bool usb_host_take_status_change(void);
