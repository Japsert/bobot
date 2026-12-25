#include "pio.h"
#include <hardware/pio.h>

// Assembled PIO program
#include "tinyusb-mic.pio.h"

#define USBMIC_SD_PIN 27
#define USBMIC_WS_PIN 28
#define USBMIC_SCK_PIN 29

PIO pio;
uint sm, offset;

// Set up PIO state machine
void pio_init() {
   bool ok = pio_claim_free_sm_and_add_program(&tinyusbmic_program, &pio, &sm, &offset);
   hard_assert(ok);
}

// Start state machine
void pio_start() {
   tinyusbmic_program_init(pio, sm, offset, USBMIC_SD_PIN, USBMIC_WS_PIN, USBMIC_SCK_PIN);
}
