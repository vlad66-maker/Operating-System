// keyboard.h
#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <stdint.h>
#define KEY_UP    0x80
#define KEY_DOWN  0x81
#define KEY_LEFT  0x82
#define KEY_RIGHT 0x83
#define KEY_DEL   0x84

extern volatile uint8_t kbd_ctrl;
extern volatile uint8_t kbd_alt;
extern volatile uint8_t kbd_shift;

char keyboard_getchar(void);
void keyboard_readline(uint8_t *screen, int32_t x, int32_t y, char *buffer, uint32_t max_len, uint32_t color);
void keyboard_init(void);
#endif
