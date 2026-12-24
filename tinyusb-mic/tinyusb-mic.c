#include "hardware/structs/usb.h"
#include "hardware/structs/usb_dpram.h"
#include "pico/stdlib.h" // dw
#include "tusb.h"

#define USBMIC_SD_PIN 27
#define USBMIC_WS_PIN 28
#define USBMIC_SCK_PIN 29

enum {
   BLINK_NOT_MOUNTED = 250,
   BLINK_MOUNTED = 1000,
};
static uint blink_interval_ms = BLINK_NOT_MOUNTED;

// Audio
#define BUF_NR_SAMPLES (16)
static const int16_t buf[16] = {0, 3135,  5793,  7568,  8192,  7568,  5793,  3135,
                                0, -3135, -5793, -7568, -8192, -7568, -5793, -3135};
static bool mute = false;
static int16_t volume = 0; // 0 dB
#define VOLUME_MIN_DB -50
#define VOLUME_MAX_DB 0
#define VOLUME_STEP_DB 1
static uint32_t sample_rate = 16000; // 16 kHz
enum Entity {
   INPUT_TERMINAL = 1,
   FEATURE = 2,
   CLOCK_SOURCE = 4,
};

// USB: initialization and callbacks

void usb_init() {
   tusb_rhport_init_t device_init = {
       .role = TUSB_ROLE_DEVICE,
       .speed = TUSB_SPEED_AUTO,
   };
   tusb_init(BOARD_TUD_RHPORT, &device_init);
}

// Handle host SET requests
bool tud_audio_set_req_entity_cb(uint8_t rhport, tusb_control_request_t const *p_request,
                                 uint8_t *pBuff) {
   // According to the UAC2 spec
   uint8_t entity = TU_U16_HIGH(p_request->wIndex);
   uint8_t control = TU_U16_HIGH(p_request->wValue);
   uint8_t channel = TU_U16_LOW(p_request->wValue);

   printf("entity set request: entity %d, control %d, channel %d", entity, control, channel);

   // We only support setting the value, not the range
   TU_VERIFY(p_request->bRequest == AUDIO_CS_REQ_CUR);

   // We only support setting features
   if (entity == FEATURE) {

      // Mute
      if (control == AUDIO_FU_CTRL_MUTE) {
         TU_VERIFY(p_request->wLength == sizeof(audio_control_cur_1_t));
         mute = ((audio_control_cur_1_t *)pBuff)->bCur;
         return true;
      }

      // Volume
      if (control == AUDIO_FU_CTRL_VOLUME) {
         TU_VERIFY(p_request->wLength == sizeof(audio_control_cur_2_t));
         volume = (uint16_t)((audio_control_cur_2_t *)pBuff)->bCur;
         return true;
      }
   }

   // Unsupported or unknown request
   return false;
}

// Answer host GET requests
bool tud_audio_get_req_entity_cb(uint8_t rhport, tusb_control_request_t const *p_request) {
   // According to the UAC2 spec
   uint8_t entity = TU_U16_HIGH(p_request->wIndex);
   uint8_t control = TU_U16_HIGH(p_request->wValue);
   int value_or_range = p_request->bRequest;

   printf("entity get request: entity %d, control %d, value/range %d\n", entity, control,
          value_or_range);

   // Input Terminal entity
   if (entity == INPUT_TERMINAL) {
      // Connector control
      if (control == AUDIO_TE_CTRL_CONNECTOR) {
         audio_desc_channel_cluster_t return_audio_channel_cluster = {
             .bNrChannels = 1,
             .bmChannelConfig = AUDIO_CHANNEL_CONFIG_NON_PREDEFINED, // Speaker positions
             .iChannelNames = 0, // Name: unspecified, we only have one audio channel
         };
         return tud_audio_buffer_and_schedule_control_xfer(rhport, p_request,
                                                           &return_audio_channel_cluster,
                                                           sizeof(return_audio_channel_cluster));
      }
   }

   // Feature entity
   if (entity == FEATURE) {

      // Mute control
      if (control == AUDIO_FU_CTRL_MUTE)
         // For mute, there's no range, only a value
         return tud_control_xfer(rhport, p_request, &mute, sizeof(mute));

      // Volume control
      if (control == AUDIO_FU_CTRL_VOLUME) {

         // Value
         if (value_or_range == AUDIO_CS_REQ_CUR)
            return tud_control_xfer(rhport, p_request, &volume, sizeof(volume));

         // Range
         if (value_or_range == AUDIO_CS_REQ_RANGE) {
            // 2-byte range parameters, 1 subrange
            audio_control_range_2_n_t(1)
                audio_range = {.wNumSubRanges = 1,
                               .subrange[0] = {
                                   // Ranges are divided by 256, so compensate
                                   .bMin = VOLUME_MIN_DB * 256,
                                   .bMax = VOLUME_MAX_DB * 256,
                                   .bRes = VOLUME_STEP_DB * 256,
                               }};
            return tud_audio_buffer_and_schedule_control_xfer(rhport, p_request, &audio_range,
                                                              sizeof(audio_range));
         }
      }
   }

   // Clock Source entity
   if (entity == CLOCK_SOURCE) {

      // Sampling Frequency control
      if (control == AUDIO_CS_CTRL_SAM_FREQ) {
         // Value
         if (value_or_range == AUDIO_CS_REQ_CUR)
            return tud_control_xfer(rhport, p_request, &sample_rate, sizeof((sample_rate)));

         // Range
         if (value_or_range == AUDIO_CS_REQ_RANGE) {
            audio_control_range_4_n_t(1) range = {.wNumSubRanges = 1,
                                                  .subrange[0] = {
                                                      .bMin = sample_rate,
                                                      .bMax = sample_rate,
                                                      .bRes = 0,
                                                  }};
            return tud_audio_buffer_and_schedule_control_xfer(rhport, p_request, &range,
                                                              sizeof(range));
         }
      }

      // Clock Validity control
      if (control == AUDIO_CS_CTRL_CLK_VALID) {
         bool return_clock_valid = true;
         return tud_audio_buffer_and_schedule_control_xfer(rhport, p_request, &return_clock_valid,
                                                           sizeof(return_clock_valid));
      }
   }

   // Unsupported or unknown request
   return false;
}

// Called when the host requests a new audio packet
bool tud_audio_tx_done_pre_load_cb(uint8_t rhport, uint8_t itf, uint8_t ep_in,
                                   uint8_t cur_alt_setting) {
   tud_audio_write((uint8_t *)buf, sizeof(buf));
   // static uint16_t count = 0;
   // int16_t frame[16];
   // for (int i = 0; i < 16; i++)
   //    frame[i] = (int16_t)count++;
   // tud_audio_write((uint8_t *)frame, sizeof(frame));
   return true;
}

// TinyUSB 0.18.0 (which comes with the Pico SDK) doesn't close the audio endpoint when the host
// stops streaming, which leads to the board hanging on Linux. MacOS reopens the stream differently,
// so no problems there.
bool tud_audio_set_itf_close_EP_cb(uint8_t rhport, tusb_control_request_t const *p_request) {
   const uint32_t ep1_in = USB_EP_ABORT_EP1_IN_BITS; // endpoint 0x81

   hw_set_bits(&usb_hw->abort, ep1_in);
   for (int i = 0; i < 10000 && !(usb_hw->abort_done & ep1_in); i++)
      ;                              // wait, but never forever
   usb_dpram->ep_buf_ctrl[1].in = 0; // remove the queued packet
   usb_hw->abort_done = ep1_in;      // writing 1 clears the flag
   hw_clear_bits(&usb_hw->abort, ep1_in);
   return true;
}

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
