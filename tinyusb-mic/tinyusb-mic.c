#include "class/audio/audio.h"
#include "common/tusb_common.h"
#include "pico/stdlib.h" // dw
#include "tusb.h"
#include <boards/pico.h>

#define USBMIC_SD_PIN 27
#define USBMIC_WS_PIN 28
#define USBMIC_SCK_PIN 29

#define BUF_NR_SAMPLES (16)

enum {
   BLINK_NOT_MOUNTED = 250,
   BLINK_MOUNTED = 1000,
};
static uint blink_interval_ms = BLINK_NOT_MOUNTED;

static const int16_t buf[16] = {0, 3135,  5793,  7568,  8192,  7568,  5793,  3135,
                                0, -3135, -5793, -7568, -8192, -7568, -5793, -3135};

// USB: initialization and callbacks

void usb_init() {
   tusb_rhport_init_t device_init = {
       .role = TUSB_ROLE_DEVICE,
       .speed = TUSB_SPEED_AUTO,
   };
   tusb_init(BOARD_TUD_RHPORT, &device_init);
}

bool tud_audio_set_req_ep_cb(uint8_t rhport, tusb_control_request_t const *p_request,
                             uint8_t *pBuff) {
}

// Invoked when audio class specific set request received for an interface
bool tud_audio_set_req_itf_cb(uint8_t rhport, tusb_control_request_t const *p_request,
                              uint8_t *pBuff) {
}

// Invoked when audio class specific set request received for an entity
bool tud_audio_set_req_entity_cb(uint8_t rhport, tusb_control_request_t const *p_request,
                                 uint8_t *pBuff) {
}

// Invoked when audio class specific get request received for an EP
bool tud_audio_get_req_ep_cb(uint8_t rhport, tusb_control_request_t const *p_request) {
}

// Invoked when audio class specific get request received for an interface
bool tud_audio_get_req_itf_cb(uint8_t rhport, tusb_control_request_t const *p_request) {
}

// Answer host requests for an entity; currently returns sample rate
bool tud_audio_get_req_entity_cb(uint8_t rhport, tusb_control_request_t const *p_request) {
   uint16_t entity = TU_U16_HIGH(p_request->wIndex);
   uint16_t control = TU_U16_HIGH(p_request->wValue);
   int value_or_range = p_request->bRequest;

   if (entity == 4 && control == AUDIO_CS_CTRL_SAM_FREQ) {
      if (value_or_range == AUDIO_CS_REQ_CUR) {
         uint32_t return_value = 16000;
         return tud_audio_buffer_and_schedule_control_xfer(rhport, p_request, &return_value,
                                                           sizeof((return_value)));
      } else if (value_or_range == AUDIO_CS_REQ_RANGE) {
         audio_control_range_4_n_t(1) return_range = {.wNumSubRanges = 1,
                                                      .subrange[0] = {
                                                          .bMin = 16000,
                                                          .bMax = 16000,
                                                          .bRes = 0,
                                                      }};
         return tud_audio_buffer_and_schedule_control_xfer(rhport, p_request, &return_range,
                                                           sizeof(return_range));
      }
   }

   return false;
}

bool tud_audio_tx_done_pre_load_cb(uint8_t rhport, uint8_t itf, uint8_t ep_in,
                                   uint8_t cur_alt_setting) {
}

bool tud_audio_tx_done_post_load_cb(uint8_t rhport, uint16_t n_bytes_copied, uint8_t itf,
                                    uint8_t ep_in, uint8_t cur_alt_setting) {
}

bool tud_audio_set_itf_close_EP_cb(uint8_t rhport, tusb_control_request_t const *p_request) {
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

// Audio task: simulate audio receive callback

void audio_task() {
   tud_audio_write((uint8_t *)buf, sizeof(buf));
}

//

int main() {
   // Output to Mac over USB
   stdio_init_all();
   led_init();
   usb_init();

   // Main loop
   while (true) {
      tud_task();
      // led_status_task();
      // audio_task();
   }
}
