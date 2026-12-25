#include "led.h"
#include <hardware/gpio.h>
#include <pico/time.h>

void led_init() {
   gpio_init(PICO_DEFAULT_LED_PIN);
   gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
}

int64_t led_alarm_off(alarm_id_t id, void *user_data) {
   gpio_put(PICO_DEFAULT_LED_PIN, false);
   return 0; // don't repeat
}

void led_alarm(int duration_ms) {
   gpio_put(PICO_DEFAULT_LED_PIN, true);
   add_alarm_in_ms(duration_ms, led_alarm_off, NULL, false);
}
