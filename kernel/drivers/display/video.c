#include "font.h"
#include "video.h"
#include "kernel/arch/x86/timer.h"
#include "kernel/memory/mem_functions.h"
uint32_t pitch = 0;
uint8_t  pixelwidth = 0;
uint8_t *front_buffer = 0;
uint8_t *back_buffer  = 0;
static uint32_t screen_size_dwords = 0;

void video_init_double_buffer(uint8_t *vram, uint32_t width, uint32_t height, uint32_t fb_pitch, uint8_t bpp) {
    (void)width;
    front_buffer = vram;
    pitch = fb_pitch;
    pixelwidth = bpp / 8;

    uint32_t total_bytes = height * pitch;
    screen_size_dwords = total_bytes / 4;

    back_buffer = (uint8_t *)kmalloc(total_bytes);
    if (!back_buffer) {
        // Запасной вариант, если памяти не хватило — рисуем напрямую
        back_buffer = front_buffer;
    }
}

// Мгновенно переносит весь кадр из ОЗУ в видеокарту через rep movsd
void video_swap(void) {
    if (!back_buffer || !front_buffer || back_buffer == front_buffer) return;

    __asm__ volatile (
        "cld\n\t"
        "rep movsd"
        : "+D"(front_buffer), "+S"(back_buffer), "+c"(screen_size_dwords)
        :
        : "memory"
    );
    // Восстанавливаем указатели (rep movsd сдвигает EDI и ESI вперед)
    front_buffer -= screen_size_dwords * 4;
    back_buffer  -= screen_size_dwords * 4;
}

// Переносит только изменившиеся строки (идеально для ввода символов без перерисовки всего 1080p!)
void video_swap_rect(uint32_t y, uint32_t h) {
    if (!back_buffer || !front_buffer || back_buffer == front_buffer) return;

    uint32_t offset = y * pitch;
    uint32_t dwords = (h * pitch) / 4;
    uint8_t *dst = front_buffer + offset;
    uint8_t *src = back_buffer + offset;

    __asm__ volatile (
        "cld\n\t"
        "rep movsd"
        : "+D"(dst), "+S"(src), "+c"(dwords)
        :
        : "memory"
    );
}
void put_pixel(uint8_t *screen, int32_t x, int32_t y, uint32_t color) {
    if (x < 0 || y < 0) return;

    uint8_t *where = screen + (uint32_t)y * pitch + (uint32_t)x * pixelwidth;
    if (pixelwidth == 4) {
        *(uint32_t *)where = color;
    } else {
        where[0] = color & 0xFF;
        where[1] = (color >> 8) & 0xFF;
        where[2] = (color >> 16) & 0xFF;
    }
}

void draw_char_bg(uint8_t *screen, int32_t x, int32_t y, uint8_t ch, uint32_t fg, uint32_t bg) {
    if (x < 0 || y < 0) return;
    if (ch >= 128) ch = '?';
    const uint8_t *glyph = font_data[ch];

    uint8_t *row = screen + (uint32_t)y * pitch + (uint32_t)x * pixelwidth;

    if (pixelwidth == 4) {
        for (int32_t l = 0; l < 8; l++) {
            uint32_t *px = (uint32_t *)row;
            uint8_t bits = glyph[l];
            for (int32_t i = 0; i < 8; i++) {
                px[i] = (bits & (1 << i)) ? fg : bg;
            }
            row += pitch;
        }
    } else {
        for (int32_t l = 0; l < 8; l++) {
            uint8_t bits = glyph[l];
            for (int32_t i = 0; i < 8; i++) {
                uint32_t color = (bits & (1 << i)) ? fg : bg;
                uint8_t *p = row + i * pixelwidth;
                p[0] = color & 0xFF;
                p[1] = (color >> 8) & 0xFF;
                p[2] = (color >> 16) & 0xFF;
            }
            row += pitch;
        }
    }
}

void fill_rect(uint8_t *vram, uint8_t r, uint8_t g, uint8_t b, uint32_t w, uint32_t h) {
    uint8_t *where = vram;
    uint32_t color32 = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;

    if (pixelwidth == 4) {
        for (uint32_t i = 0; i < h; i++) {
            uint32_t *row = (uint32_t *)where;
            for (uint32_t j = 0; j < w; j++) {
                row[j] = color32;
            }
            where += pitch;
        }
    } else {
        for (uint32_t i = 0; i < h; i++) {
            for (uint32_t j = 0; j < w; j++) {
                where[j * pixelwidth]     = b;
                where[j * pixelwidth + 1] = g;
                where[j * pixelwidth + 2] = r;
            }
            where += pitch;
        }
    }
}

void draw_char(uint8_t *screen, int32_t x, int32_t y, const uint8_t *font_char, uint32_t color) {
    if (x < 0 || y < 0) return;
    uint8_t *row = screen + (uint32_t)y * pitch + (uint32_t)x * pixelwidth;

    if (pixelwidth == 4) {
        for (int32_t l = 0; l < 8; l++) {
            sleep(100000);
            uint32_t *px = (uint32_t *)row;
            uint8_t bits = font_char[l];
            for (int32_t i = 0; i < 8; i++) {
                if (bits & (1 << i)) px[i] = color;
            }
            row += pitch;
        }
    } else {
        for (int32_t l = 0; l < 8; l++) {
            uint8_t bits = font_char[l];
            for (int32_t i = 0; i < 8; i++) {
                if (bits & (1 << i)) {
                    uint8_t *p = row + i * pixelwidth;
                    p[0] = color & 0xFF;
                    p[1] = (color >> 8) & 0xFF;
                    p[2] = (color >> 16) & 0xFF;
                }
            }
            row += pitch;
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
