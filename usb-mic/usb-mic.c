#include "pico/stdlib.h" // dw
#include <hardware/dma.h>
#include <stdio.h>

// Assembled PIO program
#include "usb-mic.pio.h"

#define USBMIC_SD_PIN 27
#define USBMIC_WS_PIN 28
#define USBMIC_SCK_PIN 29

#define BUF_HALF_NR_SAMPLES_SHIFT 12 // 4096 ≈ 0.25 s, so total buffer 0.5 s
#define BUF_HALF_NR_SAMPLES (1 << BUF_HALF_NR_SAMPLES_SHIFT)
#define BUF_HALF_SIZE_BYTES_SHIFT (BUF_HALF_NR_SAMPLES_SHIFT + 2)
#define BUF_HALF_SIZE_BYTES (1 << BUF_HALF_SIZE_BYTES_SHIFT)

#define GAIN (1 << 11)

// TODO: remove volatile and replace by memcpy
// Needs to be aligned for ring to work
static volatile int32_t ping_buf[BUF_HALF_NR_SAMPLES] __attribute__((aligned(BUF_HALF_SIZE_BYTES)));
static volatile int32_t pong_buf[BUF_HALF_NR_SAMPLES] __attribute__((aligned(BUF_HALF_SIZE_BYTES)));
volatile int ping_ch, pong_ch;
volatile bool is_ping_buf_filled = false, is_pong_buf_filled = false;

void led_init() {
   gpio_init(PICO_DEFAULT_LED_PIN);
   gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
}

void led_alarm() { gpio_put(PICO_DEFAULT_LED_PIN, true); }

void dma_isr();

// Set up ping-pong DMA.
// The control channel configures the data channel's write pointer,
// and moves it from one buffer to the other once it finishes.
// Every time a buffer half is done, we process it.
void dma_init(PIO pio, uint sm) {
   ping_ch = dma_claim_unused_channel(true);
   pong_ch = dma_claim_unused_channel(true);
   dma_channel_config c;
   const volatile void *sm_rx_fifo = &pio->rxf[sm];

   // Configure ping channel
   c = dma_channel_get_default_config(ping_ch);
   channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
   channel_config_set_write_increment(&c, true);
   channel_config_set_ring(&c, true, BUF_HALF_SIZE_BYTES_SHIFT); // Wrap at end of buffer half
   channel_config_set_read_increment(&c, false);
   channel_config_set_dreq(&c, pio_get_dreq(pio, sm, false)); // Match frequency to incoming data
   channel_config_set_chain_to(&c, pong_ch);                  // Switch to other half automatically
   dma_channel_set_irq0_enabled(ping_ch, true);  // Trigger interrupt once buffer half filled
   dma_channel_configure(ping_ch, &c, &ping_buf, // Initial write address
                         sm_rx_fifo,             // Read address
                         BUF_HALF_NR_SAMPLES,    // Number of transfers
                         false                   // Don't start yet
   );

   // Configure pong channel (very similar to ping)
   c = dma_channel_get_default_config(pong_ch);
   channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
   channel_config_set_write_increment(&c, true);
   channel_config_set_ring(&c, true, BUF_HALF_SIZE_BYTES_SHIFT);
   channel_config_set_read_increment(&c, false);
   channel_config_set_dreq(&c, pio_get_dreq(pio, sm, false));
   channel_config_set_chain_to(&c, ping_ch);
   dma_channel_set_irq0_enabled(pong_ch, true);
   dma_channel_configure(pong_ch, &c, &pong_buf, sm_rx_fifo, BUF_HALF_NR_SAMPLES, false);

   // Register interrupt handler and enable interrupts
   irq_set_exclusive_handler(DMA_IRQ_0, dma_isr);
   irq_set_enabled(DMA_IRQ_0, true);

   // Start first channel, which triggers the ping-pong chain
   dma_start_channel_mask(1 << ping_ch);
}

int32_t sign_extend(uint32_t value) {
   uint32_t sign = UINT32_C(1) << (24 - 1);
   return (int32_t)((value & 0x00ffffff) ^ sign) - (int32_t)sign;
}

void print_buf_half(volatile int32_t *buf_half) {
   for (int i = 0; i < BUF_HALF_NR_SAMPLES; i++)
      buf_half[i] = sign_extend(buf_half[i]) * GAIN;

   fwrite(buf_half, sizeof(int32_t), BUF_HALF_NR_SAMPLES, stdout);
   fflush(stdout);
}

void dma_isr() {
   if (dma_channel_get_irq0_status(ping_ch)) {
      dma_channel_acknowledge_irq0(ping_ch);
      // Once ping is done, pong should have been emptied (printed) already.
      if (is_pong_buf_filled)
         led_alarm();
      is_ping_buf_filled = true;
   }

   if (dma_channel_get_irq0_status(pong_ch)) {
      dma_channel_acknowledge_irq0(pong_ch);
      if (is_ping_buf_filled) // Same for pong
         led_alarm();
      is_pong_buf_filled = true;
   }
}

int main() {
   // Output to Mac over USB
   stdio_init_all();
   stdio_set_translate_crlf(&stdio_usb, false);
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
      if (is_ping_buf_filled) {
         print_buf_half(ping_buf);
         is_ping_buf_filled = false;
      }
      if (is_pong_buf_filled) {
         print_buf_half(pong_buf);
         is_pong_buf_filled = false;
      }
   }

   // Free and unload
   pio_remove_program_and_unclaim_sm(&usbmic_program, pio, sm, offset);
}
