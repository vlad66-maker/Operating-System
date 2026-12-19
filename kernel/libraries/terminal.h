#ifndef TERMINAL_H
#define TERMINAL_H

#include <stdint.h>

void terminal_init(uint8_t *fb, uint32_t width, uint32_t height, uint8_t bpp);
void terminal_run(void);

#endif
