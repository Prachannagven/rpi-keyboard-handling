#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// 256 entries x 2 bytes = 512 bytes of RAM, plus ring metadata.
#define KEY_HISTORY_CAPACITY 256u

typedef struct {
    uint8_t keycode;
    uint8_t modifiers;
} key_press_t;

typedef struct {
    key_press_t entries[KEY_HISTORY_CAPACITY];
    uint16_t next;
    uint16_t count;
} key_history_t;

/**
  * @brief  Start an empty in-memory key-press history.
  * @param  history: Core 1-owned history to initialize.
  * @retval None.
  */
void key_history_init(key_history_t *history);

/**
  * @brief  Append one new HID key press, overwriting the oldest when full.
  * @param  history: Core 1-owned history to update.
  * @param  keycode: HID keyboard usage of the newly pressed key.
  * @param  modifiers: Modifier byte carried with that press event.
  * @retval None.
  */
void key_history_record(key_history_t *history, uint8_t keycode,
                        uint8_t modifiers);

/**
  * @brief  Read a stored key press by its age without changing the ring.
  * @param  history: History to read.
  * @param  age: Zero for newest, one for the press before it, and so on.
  * @param  out: Output pointer for the selected record.
  * @retval true if age exists; false if it exceeds the stored count.
  */
bool key_history_get_recent(key_history_t const *history, size_t age,
                            key_press_t *out);

/**
  * @brief  Read the number of key presses currently retained in RAM.
  * @param  history: History to inspect.
  * @retval A value from zero through KEY_HISTORY_CAPACITY.
  */
size_t key_history_count(key_history_t const *history);
