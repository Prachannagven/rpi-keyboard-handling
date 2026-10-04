#pragma once

#include "key_events.h"

/**
  * @brief  Find the next unused page in the reserved flash log.
  * @param  None.
  * @retval None.
  * @note   Call on Core 1 before accepting events. Existing pages are retained.
  */
void flash_log_init(void);

/**
  * @brief  Add an observed HID transition to the current RAM staging page.
  * @param  event: Press, release, connect, or disconnect event from Core 0.
  * @retval None. A full flash region stops accepting events.
  */
void flash_log_record(key_event_t const *event);

/**
  * @brief  Program a partial page after one second, or retry a full page.
  * @param  None.
  * @retval None. An unsuccessful write leaves the RAM page for a later retry.
  */
void flash_log_flush_if_due(void);

/**
  * @brief  Check whether every reserved flash page has been used.
  * @param  None.
  * @retval true when recording has stopped because the log is full.
  */
bool flash_log_is_full(void);
