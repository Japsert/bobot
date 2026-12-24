
// USB descriptors, as requested by the host.
// Copied from the tinyusb audio_test example and edited to my needs.

#include "bsp/board_api.h"

// USB ProductID, we can pick any 16-bit number
#define USB_PID 0x4010

// ————————————————————————————————————————————————————————————————————
//  Device descriptors
// ————————————————————————————————————————————————————————————————————

tusb_desc_device_t const device_descriptor = {
    .bLength = sizeof(tusb_desc_device_t), // Size of this descriptor
    .bDescriptorType = TUSB_DESC_DEVICE,   // Descriptor type: device
    .bcdUSB = 0x0200,                      // USB specification: 2.0

    // Set device class to Interface Association Descriptor (IAD)
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE, // Read packet size from config

    .idVendor = 0xCafe,   // Development VendorID
    .idProduct = USB_PID, // ProductID
    .bcdDevice = 0x0100,  // Device version number: 1.00

    // Indices of string descriptors
    .iManufacturer = 0x01,
    .iProduct = 0x02,
    .iSerialNumber = 0x03,

    .bNumConfigurations = 0x01 // Number of possible configurations: just one
};

// Called when host sends GET DEVICE DESCRIPTOR; returns pointer to it
uint8_t const *tud_descriptor_device_cb(void) {
   return (uint8_t const *)&device_descriptor;
}

// ————————————————————————————————————————————————————————————————————
//  Configuration descriptor
// ————————————————————————————————————————————————————————————————————

// Interfaces: control and data channels
enum {
   ITF_NUM_AUDIO_CONTROL = 0,
   ITF_NUM_AUDIO_STREAMING,
   ITF_NUM_TOTAL
};

// String descriptor indices, here so we can use them for the configuration descriptor
enum {
   STRID_LANGID = 0,
   STRID_MANUFACTURER,
   STRID_PRODUCT,
   STRID_SERIAL,
   STRID_INTERFACE,
};

#define CONFIG_TOTAL_LEN (TUD_CONFIG_DESC_LEN + TUD_AUDIO_MIC_ONE_CH_DESC_LEN)

#define EPNUM_AUDIO 0x01 // Audio goes over endpoint number 1 (data channel)

uint8_t const configuration_descriptor[] = {
    TUD_CONFIG_DESCRIPTOR(1,                // Config number
                          ITF_NUM_TOTAL,    // Interface count
                          0,                // Name: unspecified, we only have one
                          CONFIG_TOTAL_LEN, // Total length
                          0x00,             // No extra attributes (remote wake-up)
                          100),             // Maximum current drawn (mA)

    // Use tinyusb's single channel microphone template
    TUD_AUDIO_MIC_ONE_CH_DESCRIPTOR(
        ITF_NUM_AUDIO_CONTROL,                          // Interface number: control channel
        STRID_INTERFACE,                                // Name: audio interface name
        CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_TX,     // Number of bytes per sample
        CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_TX * 8, // Number of bits used per sample
        0x80 | EPNUM_AUDIO,                             // Direction: device to host over endpoint 1
        CFG_TUD_AUDIO_EP_SZ_IN)                         // Largest audio packet
};

// Called when host sends GET CONFIGURATION DESCRIPTOR; returns pointer to it
// Its contents must exist long enough for transfer to complete
uint8_t const *tud_descriptor_configuration_cb(uint8_t index) {
   (void)index; // for multiple configurations
   return configuration_descriptor;
}

// ————————————————————————————————————————————————————————————————————
//  String descriptors
// ————————————————————————————————————————————————————————————————————

// Array of indices was moved to configuration descriptor
char const *string_descriptor_array[] = {
    (const char[]){0x09, 0x04}, // 0: Supported language: English (0x0409)
    "Jasper",                   // 1: Manufacturer
    "bobot",                    // 2: Product
    NULL,                       // 3: Serial ID is retrieved from board
    "bobot",                    // 4: Audio interface name, same as product
};

static uint16_t string_descriptor[32 + 1];

// Called when host sends GET STRING DESCRIPTOR; returns pointer to it
// Its contents must exist long enough for transfer to complete
uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
   (void)langid; // for support for multiple languages
   size_t nr_chars;

   switch (index) {
   case STRID_LANGID:
      memcpy(&string_descriptor[1], string_descriptor_array[0], 2);
      nr_chars = 1;
      break;

   case STRID_SERIAL:
      nr_chars = board_usb_get_serial(string_descriptor + 1, 32);
      break;

   default:
      if (!(index < sizeof(string_descriptor_array) / sizeof(string_descriptor_array[0])))
         return NULL;

      const char *str = string_descriptor_array[index];

      // Cap at max char
      nr_chars = strlen(str);
      size_t const max_count = sizeof(string_descriptor) / sizeof(string_descriptor[0]) -
                               1; // reserve 1 buffer slot for header (length + type)
      if (nr_chars > max_count)
         nr_chars = max_count;

      // Convert ASCII string into UTF-16
      for (size_t i = 0; i < nr_chars; i++)
         string_descriptor[1 + i] = str[i];
   }

   // The first byte is is the length of the string descriptor (including header),
   // the second byte specifies the descriptor to be of type string
   string_descriptor[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2 * nr_chars + 2));

   return string_descriptor;
}
