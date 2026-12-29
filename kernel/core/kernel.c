#include "kernel/arch/x86/idt/idt.h"
#include "kernel/arch/x86/timer.h"
#include "kernel/drivers/keyboard/keyboard.h"
#include "kernel/drivers/display/video.h"
#include "kernel/drivers/display/terminal.h"
#include "kernel/drivers/ata/ata.h"
#include "kernel/drivers/sound/sound.h"
#include "fs/fat/fat.h"
#include "kernel/core/sys_info.h"
#include "kernel/arch/x86/asm_functions.h"
#include "kernel/memory/memory.h"


// Добавь в начало kernel.c вместо старой структуры VBE:
typedef struct {
    uint32_t type;
    uint32_t size;
} __attribute__((packed)) mb2_tag_t;

typedef struct {
    uint32_t type;
    uint32_t size;
    uint64_t framebuffer_addr;
    uint32_t framebuffer_pitch;
    uint32_t framebuffer_width;
    uint32_t framebuffer_height;
    uint8_t  framebuffer_bpp;
    uint8_t  framebuffer_type;
    uint16_t reserved;
} __attribute__((packed)) mb2_tag_framebuffer_t;

uint32_t *framebuffer = 0;

void kmain(uint32_t magic, uint32_t mb_info_addr)
{
    uint32_t fb_addr = 0;
    uint16_t width = 1024;
    uint16_t height = 768;
    uint8_t  bpp = 32;
    uint32_t fb_pitch = 1024 * 4;

    // 1. Читаем теги от GRUB2 (если magic == 0x36D76289)
    if (magic == 0x36D76289 && mb_info_addr != 0) {
        // Первые 8 байт структуры — общий размер и reserved, теги идут со смещения +8
        uint8_t *ptr = (uint8_t *)(uintptr_t)(mb_info_addr + 8);
        while (1) {
            mb2_tag_t *tag = (mb2_tag_t *)ptr;
            if (tag->type == 0) break; // End tag

            if (tag->type == 8) { // Tag 8 = Framebuffer info от GRUB2
                mb2_tag_framebuffer_t *fb_tag = (mb2_tag_framebuffer_t *)tag;
                fb_addr  = (uint32_t)fb_tag->framebuffer_addr;
                fb_pitch = fb_tag->framebuffer_pitch;
                width    = (uint16_t)fb_tag->framebuffer_width;
                height   = (uint16_t)fb_tag->framebuffer_height;
                bpp      = fb_tag->framebuffer_bpp;
            }

            // Каждый следующий тег выровнен по 8 байт
            ptr += (tag->size + 7) & ~7;
        }
    }

    framebuffer = (uint32_t *)fb_addr;
    pitch = fb_pitch;
    pixelwidth = bpp / 8;
    uint8_t *screen = (uint8_t *)fb_addr;

    idt_init();
    memory_init(fb_addr);
    terminal_init(screen, width, height, bpp);

    terminal_print("Lolipop OS booted via GRUB2!\n", 0x00FF00);

    init_timer(1000);
    keyboard_init();
    fat_init();

    __asm__ volatile ("sti");
    video_swap();
    play_startup_melody();
    terminal_run();
}
