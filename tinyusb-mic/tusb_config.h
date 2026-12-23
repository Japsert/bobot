// USB configuration. Contains compile-time settings, read by the descriptor macros.
// Copied from the tinyusb audio_test example and edited to my needs.

#ifndef _TUSB_CONFIG_H_
#define _TUSB_CONFIG_H_

//--------------------------------------------------------------------+
// Board Specific Configuration
//--------------------------------------------------------------------+

// Sets the USB port on the device, the RP2040 has only one. Used by main.c.
#ifndef BOARD_TUD_RHPORT
#define BOARD_TUD_RHPORT 0
#endif

// USB speed, the default is full speed
#ifndef BOARD_TUD_MAX_SPEED
#define BOARD_TUD_MAX_SPEED OPT_MODE_DEFAULT_SPEED
#endif

//--------------------------------------------------------------------
// COMMON CONFIGURATION
//--------------------------------------------------------------------

// Sets Device mode (not Host)
#define CFG_TUD_ENABLED 1

// Same as USB speed above
#define CFG_TUD_MAX_SPEED BOARD_TUD_MAX_SPEED

//--------------------------------------------------------------------
// DEVICE CONFIGURATION
//--------------------------------------------------------------------

// Control channel size, keep at default. Read by descriptor.
#ifndef CFG_TUD_ENDPOINT0_SIZE
#define CFG_TUD_ENDPOINT0_SIZE 64
#endif

// Device class: Audio (not CDC, MSC, HID, MIDI or Vendor)
#define CFG_TUD_AUDIO 1

//--------------------------------------------------------------------
// AUDIO CLASS DRIVER CONFIGURATION
// These are read in tinyusb/src/class/audio/audio_device.h.
//--------------------------------------------------------------------

#define CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE 16000 // Sample rate: 16kHz

#define CFG_TUD_AUDIO_FUNC_1_DESC_LEN                                                              \
   TUD_AUDIO_MIC_ONE_CH_DESC_LEN            // Length of the audio descriptor
#define CFG_TUD_AUDIO_FUNC_1_N_AS_INT 1     // Number of streaming interfaces
#define CFG_TUD_AUDIO_FUNC_1_CTRL_BUF_SZ 64 // Size of buffer for host requests

#define CFG_TUD_AUDIO_ENABLE_EP_IN 1                 // Turns on device-to-host audio
#define CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_TX 2 // 16-bit (2 byte) samples
#define CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_TX 1         // Mono
// Largest packet size
#define CFG_TUD_AUDIO_EP_SZ_IN                                                                     \
   TUD_AUDIO_EP_SIZE(CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE, CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_TX, \
                     CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_TX)
// Tells the driver that largest packet size
#define CFG_TUD_AUDIO_FUNC_1_EP_IN_SZ_MAX CFG_TUD_AUDIO_EP_SZ_IN
// Size of buffer between mic audio data and USB
// Default 1x, but Claude advised 4x because the buffer would be too small
#define CFG_TUD_AUDIO_FUNC_1_EP_IN_SW_BUF_SZ (4 * CFG_TUD_AUDIO_EP_SZ_IN)

#endif /* _TUSB_CONFIG_H_ */
