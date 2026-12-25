#ifndef PIO_H
#define PIO_H

#include <hardware/pio.h>

extern PIO pio;
extern uint sm, offset;

void pio_init();
void pio_start();

#endif
