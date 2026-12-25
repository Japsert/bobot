#include "dma.h"
#include "led.h"
#include "tusb.h"
#include "usb.h"
#include <hardware/dma.h>
#include <hardware/pio.h>

#define BUF_NR_SAMPLES_SHIFT 4 // 16 = 1 ms
#define BUF_NR_SAMPLES (1 << BUF_NR_SAMPLES_SHIFT)
#define RECV_BUF_SIZE_BYTES_SHIFT (BUF_NR_SAMPLES_SHIFT + 2) // 4 bytes per sample
#define RECV_BUF_SIZE_BYTES (1 << RECV_BUF_SIZE_BYTES_SHIFT)
#define SEND_BUF_SIZE_BYTES_SHIFT (BUF_NR_SAMPLES_SHIFT + 1) // 2 bytes per sample
#define SEND_BUF_SIZE_BYTES (1 << SEND_BUF_SIZE_BYTES_SHIFT)

#define GAIN (1 << 3)

// TODO: remove volatile and replace by memcpy
// Needs to be aligned for ring to work
static volatile int32_t ping_recv_buf[BUF_NR_SAMPLES] __attribute__((aligned(RECV_BUF_SIZE_BYTES)));
static volatile int32_t pong_recv_buf[BUF_NR_SAMPLES] __attribute__((aligned(RECV_BUF_SIZE_BYTES)));
static int16_t ping_send_buf[BUF_NR_SAMPLES];
static int16_t pong_send_buf[BUF_NR_SAMPLES];
volatile int ping_ch, pong_ch;
volatile bool is_ping_buf_filled = false, is_pong_buf_filled = false;

void dma_isr();
void process_buf(volatile int32_t *recv_buf, int16_t *send_buf);
void send_buf(int16_t *buf);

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
   channel_config_set_ring(&c, true, RECV_BUF_SIZE_BYTES_SHIFT); // Wrap at end of buffer half
   channel_config_set_read_increment(&c, false);
   channel_config_set_dreq(&c, pio_get_dreq(pio, sm, false)); // Match frequency to incoming data
   channel_config_set_chain_to(&c, pong_ch);                  // Switch to other half automatically
   dma_channel_set_irq0_enabled(ping_ch, true);       // Trigger interrupt once buffer half filled
   dma_channel_configure(ping_ch, &c, &ping_recv_buf, // Initial write address
                         sm_rx_fifo,                  // Read address
                         BUF_NR_SAMPLES,              // Number of transfers
                         false                        // Don't start yet
   );

   // Configure pong channel (very similar to ping)
   c = dma_channel_get_default_config(pong_ch);
   channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
   channel_config_set_write_increment(&c, true);
   channel_config_set_ring(&c, true, RECV_BUF_SIZE_BYTES_SHIFT);
   channel_config_set_read_increment(&c, false);
   channel_config_set_dreq(&c, pio_get_dreq(pio, sm, false));
   channel_config_set_chain_to(&c, ping_ch);
   dma_channel_set_irq0_enabled(pong_ch, true);
   dma_channel_configure(pong_ch, &c, &pong_recv_buf, sm_rx_fifo, BUF_NR_SAMPLES, false);

   // Register interrupt handler and enable interrupts
   irq_set_exclusive_handler(DMA_IRQ_0, dma_isr);
   irq_set_enabled(DMA_IRQ_0, true);

   // Start first channel, which triggers the ping-pong chain
   dma_start_channel_mask(1 << ping_ch);
}

void dma_task() {
   if (is_ping_buf_filled) {
      process_buf(ping_recv_buf, ping_send_buf);
      if (is_streaming)
         send_buf(ping_send_buf);
      is_ping_buf_filled = false;
   }
   if (is_pong_buf_filled) {
      process_buf(pong_recv_buf, pong_send_buf);
      if (is_streaming)
         send_buf(pong_send_buf);
      is_pong_buf_filled = false;
   }
}

void dma_isr() {
   if (dma_channel_get_irq0_status(ping_ch)) {
      dma_channel_acknowledge_irq0(ping_ch);
      // Once ping is done, pong should have been emptied (printed) already.
      if (is_pong_buf_filled)
         led_alarm(100);
      is_ping_buf_filled = true;
   }

   if (dma_channel_get_irq0_status(pong_ch)) {
      dma_channel_acknowledge_irq0(pong_ch);
      if (is_ping_buf_filled) // Same for pong
         led_alarm(100);
      is_pong_buf_filled = true;
   }
}

int32_t sign_extend(uint32_t value) {
   uint32_t sign = UINT32_C(1) << (24 - 1);
   return (int32_t)((value & 0x00ffffff) ^ sign) - (int32_t)sign;
}

int32_t clamp(int32_t value, int16_t min, int16_t max) {
   return MIN(MAX(value, min), max);
}

void process_buf(volatile int32_t *recv_buf, int16_t *send_buf) {
   for (int i = 0; i < BUF_NR_SAMPLES; i++) {
      int32_t sample = recv_buf[i];
      sample = sign_extend(sample);                 // Sign extend 24 bit sample to 32 bits
      sample *= GAIN;                               // Apply gain to make it audible
      sample >>= 8;                                 // Shrink to 16 bits: shift unneeded detail,
      sample = clamp(sample, INT16_MIN, INT16_MAX); //   clamp to fit in 16 bits,
      send_buf[i] = (int16_t)sample;                //   and cast down.
   }
}

void send_buf(int16_t *buf) {
   if (tu_fifo_remaining(tud_audio_get_ep_in_ff()) < SEND_BUF_SIZE_BYTES)
      led_alarm(300);
   tud_audio_write(buf, SEND_BUF_SIZE_BYTES);
}
