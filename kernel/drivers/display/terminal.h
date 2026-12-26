#ifndef TERMINAL_H
#define TERMINAL_H

#include <stdint.h>

#define COLOR_BG      0x101418
#define COLOR_TEXT    0xE0E0E0
#define COLOR_PROMPT  0x00FF66
#define COLOR_INFO    0x66CCFF
#define COLOR_ERR     0xFF5555
#define COLOR_ERROR   0xFF5555
#define COLOR_SUCCESS 0x00FF66
#define COLOR_WARN    0xFFFF55
void terminal_run(void);
void terminal_init(uint8_t *fb, uint32_t width, uint32_t height, uint8_t bpp);
void terminal_putchar(char c, uint32_t color);
void terminal_print(const char *str, uint32_t color);
void print_uint(uint32_t num, uint32_t color);

#endif
