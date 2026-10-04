#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    KEY_EVENT_PRESSED,
    KEY_EVENT_RELEASED,
    KEY_EVENT_CONNECTED,
    KEY_EVENT_DISCONNECTED,
} key_event_kind_t;

typedef struct {
    key_event_kind_t kind;
    uint8_t keycode;
    uint8_t modifiers;
    uint32_t timestamp_ms;
} key_event_t;

/**
  * @brief  Initialize the inter-core observation queue.
  * @param  None.
  * @retval None.
  * @note   Core 0 must call this before launching Core 1.
  */
void key_events_init(void);

/**
  * @brief  Publish one event from Core 0 without blocking USB servicing.
  * @param  event: Observation copied into the queue if space is available.
  * @retval None. Overflow increments the dropped-event counter.
  */
void key_events_publish(key_event_t event);

/**
  * @brief  Attempt to consume an event without waiting.
  * @param  event: Output pointer for the received event.
  * @retval true if an event was received; false if the queue is empty.
  */
bool key_events_try_get(key_event_t *event);

/**
  * @brief  Wait on Core 1 until an event is available.
  * @param  event: Output pointer for the received event.
  * @retval None.
  */
void key_events_wait(key_event_t *event);

/**
  * @brief  Atomically read and clear the analysis-event overflow count.
  * @param  None.
  * @retval Number of events dropped since the previous call.
  */
uint32_t key_events_take_dropped(void);
