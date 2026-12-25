#include "dma.h"
#include "led.h"
#include "pio.h"
#include "usb.h"
#include <pico/stdio.h>

int main() {
   // Output to Mac over UART
   stdio_init_all();
   led_init();
   usb_init();

   pio_init();
   dma_init(pio, sm);
   pio_start();

   // Main loop
   while (true) {
      usb_tud_task();
      dma_task();
   }
}
