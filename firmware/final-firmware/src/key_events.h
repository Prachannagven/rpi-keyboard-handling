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
} key_event_t;

// Initialize on Core 0 before launching Core 1.
void key_events_init(void);

// Core 0 producer. Never waits for Core 1.
void key_events_publish(key_event_t event);

// Core 1 consumer.
bool key_events_try_get(key_event_t *event);
void key_events_wait(key_event_t *event);
uint32_t key_events_take_dropped(void);
