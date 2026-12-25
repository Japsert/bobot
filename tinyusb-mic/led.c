#include "led.h"
#include <hardware/gpio.h>

void led_init() {
   gpio_init(PICO_DEFAULT_LED_PIN);
   gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
}

void led_alarm() {
   gpio_put(PICO_DEFAULT_LED_PIN, true);
}
