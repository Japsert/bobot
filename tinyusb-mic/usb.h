#ifndef USB_H
#define USB_H

#include <stdbool.h>

extern bool is_streaming;

void usb_init();
void usb_tud_task();

#endif
