#include "pico/stdlib.h" // dw
#include <boards/pico.h>
#include <hardware/dma.h>
#include <hardware/gpio.h>
#include <hardware/irq.h>
#include <hardware/pio.h>
#include <hardware/regs/intctrl.h>
#include <hardware/structs/dma.h>
#include <hardware/timer.h>
#include <hardware/uart.h>
#include <pico/platform/common.h>
#include <pico/platform/compiler.h>
#include <pico/stdio.h>
#include <pico/stdlib.h>
#include <pico/time.h>
#include <pico/types.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Assembled PIO program
#include "usb-mic.pio.h"

#define USBMIC_SD_PIN 27
#define USBMIC_WS_PIN 28
#define USBMIC_SCK_PIN 29

#define RING_BUF_NR_SAMPLES_SHIFT 13 // 8192 ≈ 0.5 second
#define RING_BUF_NR_SAMPLES (1 << RING_BUF_NR_SAMPLES_SHIFT)
#define RING_BUF_SIZE_BYTES_SHIFT (RING_BUF_NR_SAMPLES_SHIFT + 2)
#define RING_BUF_SIZE_BYTES (1 << RING_BUF_SIZE_BYTES_SHIFT)

// Needs to be aligned (thanks channel_config_set_ring for not telling us)
volatile int32_t ring_buf[RING_BUF_NR_SAMPLES] __attribute__((aligned(RING_BUF_SIZE_BYTES)));
volatile int32_t ring_buf_copy[RING_BUF_NR_SAMPLES];
volatile int dma_chan;
volatile bool do_print_buffer = false;
volatile int dma_trigger_count = 0;

void led_init() {
   gpio_init(PICO_DEFAULT_LED_PIN);
   gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
}

int32_t sign_extend(uint32_t value) {
   uint32_t sign = UINT32_C(1) << (24 - 1);
   return (int32_t)((value & 0x00ffffff) ^ sign) - (int32_t)sign;
}

void dma_handler() {
   dma_channel_start(dma_chan);    // trigger next DMA cycle
   dma_hw->ints0 = 1u << dma_chan; // clear interrupt

   if (!do_print_buffer) {
      do_print_buffer = true;
   } else {
      // Main loop did not keep up, turn on LED to signal error
      gpio_put(PICO_DEFAULT_LED_PIN, true);
   }

   dma_trigger_count++;
   //  todo: use ping-pong buffer, rn we're skipping values
}

int main() {
   // Output to Mac over UART
   stdio_init_all();
   led_init();

   // Set up PIO state machine
   PIO pio;
   uint sm;
   uint offset;
   bool ok = pio_claim_free_sm_and_add_program(&usbmic_program, &pio, &sm, &offset);
   hard_assert(ok);

   // Set up and start DMA
   dma_chan = dma_claim_unused_channel(true);
   dma_channel_set_irq0_enabled(dma_chan, true);
   irq_set_exclusive_handler(DMA_IRQ_0, dma_handler);
   irq_set_enabled(DMA_IRQ_0, true);
   dma_channel_config c = dma_channel_get_default_config(dma_chan);
   channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
   channel_config_set_write_increment(&c, true);
   channel_config_set_read_increment(&c, false);
   channel_config_set_dreq(&c, pio_get_dreq(pio, sm, false));
   channel_config_set_ring(&c, true, RING_BUF_SIZE_BYTES_SHIFT);
   dma_channel_configure(dma_chan, &c,
                         ring_buf,            // Write pointer
                         &pio->rxf[sm],       // Read pointer
                         RING_BUF_NR_SAMPLES, // Number of transfers
                         true                 // Start immediately
   );

   // Start state machine
   usbmic_program_init(pio, sm, offset, USBMIC_SD_PIN, USBMIC_WS_PIN, USBMIC_SCK_PIN);

   while (true) {
      if (do_print_buffer) {
         //printf("\n>%d begin\n", dma_trigger_count);
         memcpy((void *)ring_buf_copy, (void *)ring_buf, RING_BUF_SIZE_BYTES);
         for (int i = 0; i < RING_BUF_NR_SAMPLES; i++)
            printf("%d ", sign_extend(ring_buf_copy[i]));
         //printf("\n>%d end\n", dma_trigger_count);

         do_print_buffer = false;
      }
   }

   // Free and unload
   pio_remove_program_and_unclaim_sm(&usbmic_program, pio, sm, offset);
}
