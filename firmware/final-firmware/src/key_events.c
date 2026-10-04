#include "key_events.h"

#include "pico/util/queue.h"

static queue_t event_queue;
static uint32_t dropped_events;

void key_events_init(void) {
    queue_init(&event_queue, sizeof(key_event_t), 64);
}

void key_events_publish(key_event_t event) {
    if (!queue_try_add(&event_queue, &event)) {
        // An atomic scalar makes the loss visible without slowing the host task.
        __atomic_fetch_add(&dropped_events, 1, __ATOMIC_RELAXED);
    }
}

bool key_events_try_get(key_event_t *event) {
    return queue_try_remove(&event_queue, event);
}

void key_events_wait(key_event_t *event) {
    queue_remove_blocking(&event_queue, event);
}

uint32_t key_events_take_dropped(void) {
    return __atomic_exchange_n(&dropped_events, 0, __ATOMIC_RELAXED);
}
