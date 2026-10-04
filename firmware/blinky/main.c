#include "pico/stdlib.h"

#define DELAY_TIME 1000

int main(void) {
    const uint led_pin = PICO_DEFAULT_LED_PIN;

    gpio_init(led_pin);
    gpio_set_dir(led_pin, 1);

    while (true) {
        gpio_put(led_pin, 1);
        sleep_ms(DELAY_TIME);
        gpio_put(led_pin, 0);
        sleep_ms(DELAY_TIME);
    }
}
