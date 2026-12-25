#ifndef DMA_H
#define DMA_H

#include <hardware/pio.h>

void dma_init(PIO pio, uint sm);
void dma_task();

#endif
