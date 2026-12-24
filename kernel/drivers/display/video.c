#include "font.h"
#include "video.h"

uint32_t pitch = 0;
uint8_t  pixelwidth = 0;

void draw_char_bg(uint8_t *screen, int32_t x, int32_t y, uint8_t ch, uint32_t fg, uint32_t bg) {
    if (ch >= 128) ch = '?';
    const uint8_t *glyph = font_data[ch];

    for (int32_t l = 0; l < 8; l++) {
        for (int32_t i = 0; i < 8; i++) {
            uint32_t color = (glyph[l] & (1 << i)) ? fg : bg;
            put_pixel(screen, x + i, y + l, color);
        }
    }
}

void put_pixel(uint8_t *screen, int32_t x, int32_t y, uint32_t color) {
    if (x < 0 || y < 0) return;

    uint32_t where = (uint32_t)x * pixelwidth + (uint32_t)y * pitch;
    screen[where]     = color & 0xFF;
    screen[where + 1] = (color >> 8) & 0xFF;
    screen[where + 2] = (color >> 16) & 0xFF;
}

void fill_rect(uint8_t *vram, uint8_t r, uint8_t g, uint8_t b, uint32_t w, uint32_t h) {
    uint8_t *where = vram;

    for (uint32_t i = 0; i < h; i++) {
        for (uint32_t j = 0; j < w; j++) {
            where[j * pixelwidth]     = b;
            where[j * pixelwidth + 1] = g;
            where[j * pixelwidth + 2] = r;
        }
        where += pitch;
    }
}

void draw_char(uint8_t *screen, int32_t x, int32_t y, const uint8_t *font_char, uint32_t color) {
    for (int32_t l = 0; l < 8; l++) {
        for (int32_t i = 0; i < 8; i++) {
            if (font_char[l] & (1 << i)) {
                put_pixel(screen, x + i, y + l, color);
            }
        }
    }
}

void draw_string(uint8_t *screen, int32_t x, int32_t y, const char *input, uint32_t color) {
    while (*input) {
        uint8_t ch = (uint8_t)*input;
        if (ch < 128) {
            draw_char(screen, x, y, font_data[ch], color);
        }
        x += 8;
        input++;
    }
}

void draw_icon(uint8_t *screen, int32_t x, int32_t y, uint32_t w, uint32_t h, const uint32_t *pixels) {
    uint32_t j = 0;
    for (uint32_t l = 0; l < h; l++) {
        for (uint32_t i = 0; i < w; i++, j++) {
            put_pixel(screen, x + (int32_t)i, y + (int32_t)l, pixels[j]);
        }
    }
}
