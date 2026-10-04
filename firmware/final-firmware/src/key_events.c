#include "key_events.h"

#include "pico/util/queue.h"
#include "pico/time.h"

static queue_t event_queue;
static uint32_t dropped_events;

/**
  * @brief  Create the 64-element queue used for Core 0 to Core 1 observations.
  * @param  None.
  * @retval None.
  * @note   Call on Core 0 before launching Core 1 or publishing events.
  */
void key_events_init(void) {
    queue_init(&event_queue, sizeof(key_event_t), 64);
}

/**
  * @brief  Try to publish one observation without waiting for the consumer.
  * @param  event: Press, release, connect, or disconnect event to copy.
  * @retval None. A full queue drops the event and increments dropped_events.
  * @note   Called by the TinyUSB host callbacks on Core 0.
  */
void key_events_publish(key_event_t event) {
    event.timestamp_ms = to_ms_since_boot(get_absolute_time());
    if (!queue_try_add(&event_queue, &event)) {
        // An atomic scalar makes the loss visible without slowing the host task.
        __atomic_fetch_add(&dropped_events, 1, __ATOMIC_RELAXED);
    }
}

/**
  * @brief  Try to remove one observation without blocking.
  * @param  event: Output pointer that receives the event if one is available.
  * @retval true if an event was removed; false if the queue was empty.
  */
bool key_events_try_get(key_event_t *event) {
    return queue_try_remove(&event_queue, event);
}

/**
  * @brief  Wait until one observation can be removed from the queue.
  * @param  event: Output pointer that receives the next event.
  * @retval None.
  * @note   Used by the Core 1 analysis loop; it does not delay Core 0.
  */
void key_events_wait(key_event_t *event) {
    queue_remove_blocking(&event_queue, event);
}

/**
  * @brief  Read and clear the number of observations dropped by a full queue.
  * @param  None.
  * @retval Number of events dropped since the previous call.
  * @note   The atomic exchange is safe across the two cores.
  */
uint32_t key_events_take_dropped(void) {
    return __atomic_exchange_n(&dropped_events, 0, __ATOMIC_RELAXED);
}
