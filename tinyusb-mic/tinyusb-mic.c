#include "pico/stdlib.h" // dw
#include "tusb.h"
#include "usb.h"

#define USBMIC_SD_PIN 27
#define USBMIC_WS_PIN 28
#define USBMIC_SCK_PIN 29

enum {
   BLINK_NOT_MOUNTED = 250,
   BLINK_MOUNTED = 1000,
};
static uint blink_interval_ms = BLINK_NOT_MOUNTED;

// Device callbacks

void tud_mount_cb() {
   blink_interval_ms = BLINK_MOUNTED;
}

void tud_umount_cb() {
   blink_interval_ms = BLINK_NOT_MOUNTED;
}

// Led status task

void led_init() {
   gpio_init(PICO_DEFAULT_LED_PIN);
   gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
}

void led_status_task(void) {
   static uint32_t start_ms = 0;
   static bool led_state = false;

   // Blink every interval ms
   if (tusb_time_millis_api() - start_ms < blink_interval_ms)
      return;
   start_ms += blink_interval_ms;

   gpio_put(PICO_DEFAULT_LED_PIN, led_state);
   led_state = !led_state;
}

int main() {
   // Output to Mac over UART
   stdio_init_all();
   led_init();
   usb_init();

   // Main loop
   while (true) {
      tud_task();
      // led_status_task();
   }
}
