#include "pico/stdlib.h"

#define DELAY_TIME 1000

/**
  * @brief  Configure the Pico's onboard LED as an output and blink it forever.
  * @param  None.
  * @retval Does not return; the LED loop runs until the board resets.
  */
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
