#include "key_history.h"

/**
  * @brief  Reset ring indices so the history appears empty.
  * @param  history: Core 1-owned history to initialize.
  * @retval None. Old bytes are inaccessible until overwritten.
  */
void key_history_init(key_history_t *history) {
    history->next = 0;
    history->count = 0;
}

/**
  * @brief  Record one new HID press in the fixed-size ring.
  * @param  history: Core 1-owned history to update.
  * @param  keycode: HID keyboard usage to retain.
  * @param  modifiers: Modifier state accompanying that press.
  * @retval None. The oldest entry is replaced after 256 presses.
  */
void key_history_record(key_history_t *history, uint8_t keycode,
                        uint8_t modifiers) {
    history->entries[history->next] = (key_press_t){keycode, modifiers};
    history->next = (uint16_t)((history->next + 1u) % KEY_HISTORY_CAPACITY);
    if (history->count < KEY_HISTORY_CAPACITY) ++history->count;
}

/**
  * @brief  Fetch a press by recency from the circular storage.
  * @param  history: History to inspect.
  * @param  age: Zero-based age, with zero meaning newest.
  * @param  out: Destination for the selected keycode and modifier byte.
  * @retval true when a record exists at age; false otherwise.
  */
bool key_history_get_recent(key_history_t const *history, size_t age,
                            key_press_t *out) {
    if (age >= history->count) return false;
    size_t index = (history->next + KEY_HISTORY_CAPACITY - 1u - age)
                   % KEY_HISTORY_CAPACITY;
    *out = history->entries[index];
    return true;
}

/**
  * @brief  Report how many of the 256 ring entries contain valid presses.
  * @param  history: History to inspect.
  * @retval Number of stored records, up to KEY_HISTORY_CAPACITY.
  */
size_t key_history_count(key_history_t const *history) {
    return history->count;
}
