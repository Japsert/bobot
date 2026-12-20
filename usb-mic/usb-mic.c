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

#define BUF_NR_SAMPLES_SHIFT 13 // 8192 ≈ 0.5 s
#define BUF_NR_SAMPLES (1 << BUF_NR_SAMPLES_SHIFT)
#define BUF_HALF_NR_SAMPLES (BUF_NR_SAMPLES / 2)
#define BUF_SIZE_BYTES_SHIFT (BUF_NR_SAMPLES_SHIFT + 2)
#define BUF_SIZE_BYTES (1 << BUF_SIZE_BYTES_SHIFT)

// Needs to be aligned (thanks channel_config_set_ring for not telling us)
static volatile int32_t buf[BUF_NR_SAMPLES] __attribute__((aligned(BUF_SIZE_BYTES)));
#define BUF_HALF_1 (buf)
#define BUF_HALF_2 (buf + BUF_HALF_NR_SAMPLES)
volatile int ctrl_chan;
volatile int data_chan;
volatile int dma_trigger_count = 0;

void led_init() {
   gpio_init(PICO_DEFAULT_LED_PIN);
   gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
}

void data_isr();

// Set up ping-pong DMA.
// The control channel configures the data channel's write pointer,
// and moves it from one buffer to the other once it finishes.
// Every time a buffer half is done, we process it.
void dma_init(PIO pio, uint sm) {
   ctrl_chan = dma_claim_unused_channel(true);
   data_chan = dma_claim_unused_channel(true);
   dma_channel_config c;

   // Buffer halves
   static const struct {
      volatile int32_t *write_addr;
      uint32_t transfer_count;
   } control_channel_buffers[] = {{BUF_HALF_1, BUF_HALF_NR_SAMPLES},
                                  {BUF_HALF_2, BUF_HALF_NR_SAMPLES}};

   // Control channel
   c = dma_channel_get_default_config(ctrl_chan);
   channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
   channel_config_set_read_increment(&c, true);  // Loop over buffer array
   channel_config_set_ring(&c, false, 4);        // Read: 1 << 4 = 16 bytes = size of buffer array
   channel_config_set_write_increment(&c, true); // We write to two registers, so we need increment
   channel_config_set_ring(&c, true, 3);         // Write: 1 << 3 = 8 bytes = two registers
   // We use alias 1 to set the data channel's write address and length, then trigger it.
   //           +0x0        +0x4          +0x8          +0xC (Trigger)
   // Alias 1:  CTRL        READ_ADDR     WRITE_ADDR    TRANS_COUNT
   io_rw_32 *data_chan_config_alias_ptr = &dma_hw->ch[data_chan].al1_write_addr;
   dma_channel_configure(data_chan, &c,
                         data_chan_config_alias_ptr,  // Initial write address
                         &control_channel_buffers[0], // Initial read address
                         2,                           // The number of transfers (2 * 32 bits)
                         false                        // Don't start yet
   );

   // Data channel
   dma_channel_set_irq0_enabled(data_chan, true);  // Enable interrupts
   irq_set_exclusive_handler(DMA_IRQ_0, data_isr); // On interrupt, call data_isr
   irq_set_enabled(DMA_IRQ_0, true);
   c = dma_channel_get_default_config(data_chan);
   channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
   channel_config_set_write_increment(&c, true);
   channel_config_set_read_increment(&c, false);
   channel_config_set_dreq(&c, pio_get_dreq(pio, sm, false)); // Match frequency to incoming data
   channel_config_set_chain_to(&c, ctrl_chan);                // Switch to control channel when done
   dma_channel_configure(data_chan, &c,
                         NULL,           // Initial write pointer will be set by the control channel
                         &pio->rxf[sm],  // Read pointer
                         BUF_NR_SAMPLES, // Number of transfers
                         true            // Start immediately. Everything is automatic from here
   );
}

int32_t sign_extend(uint32_t value) {
   uint32_t sign = UINT32_C(1) << (24 - 1);
   return (int32_t)((value & 0x00ffffff) ^ sign) - (int32_t)sign;
}

void data_isr() {
   // dma_hw->ints0 = 1u << data_chan; // clear interrupt — TODO: needed?

   

   dma_trigger_count++;
}

int main() {
   // Output to Mac over UART
   stdio_init_all();
   led_init();

   // Set up PIO state machine
   PIO pio;
   uint sm, offset;
   bool ok = pio_claim_free_sm_and_add_program(&usbmic_program, &pio, &sm, &offset);
   hard_assert(ok);

   // Initialize DMA from PIO to ping-pong buffer
   dma_init(pio, sm);

   // Start state machine
   usbmic_program_init(pio, sm, offset, USBMIC_SD_PIN, USBMIC_WS_PIN, USBMIC_SCK_PIN);

   // Main loop
   while (true) {
      
   }

   // Free and unload
   pio_remove_program_and_unclaim_sm(&usbmic_program, pio, sm, offset);
}
