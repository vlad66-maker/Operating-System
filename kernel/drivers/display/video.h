#ifndef VIDEO_H
#define VIDEO_H

#include <stdint.h>

extern uint32_t pitch;
extern uint8_t  pixelwidth;
extern uint8_t *front_buffer;
extern uint8_t *back_buffer;

void video_init_double_buffer(uint8_t *vram, uint32_t width, uint32_t height, uint32_t fb_pitch, uint8_t bpp);
void video_swap(void);
void video_swap_rect(uint32_t y, uint32_t h);
void put_pixel(uint8_t *screen, int32_t x, int32_t y, uint32_t color);
void fill_rect(uint8_t *vram, uint8_t r, uint8_t g, uint8_t b, uint32_t w, uint32_t h);
void draw_char(uint8_t *screen, int32_t x, int32_t y, const uint8_t *font_char, uint32_t color);
void draw_string(uint8_t *screen, int32_t x, int32_t y, const char *input, uint32_t color);
void draw_icon(uint8_t *screen, int32_t x, int32_t y, uint32_t w, uint32_t h, const uint32_t *pixels);
void draw_char_bg(uint8_t *screen, int32_t x, int32_t y, uint8_t ch, uint32_t fg, uint32_t bg);


#endif
