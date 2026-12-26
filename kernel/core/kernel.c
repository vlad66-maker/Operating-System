#include "kernel/arch/x86/idt.h"
#include "kernel/arch/x86/timer.h"
#include "kernel/drivers/keyboard/keyboard.h"
#include "kernel/drivers/display/video.h"
#include "kernel/drivers/display/terminal.h"
#include "kernel/drivers/ata/ata.h"
#include "kernel/drivers/sound/sound.h"
#include "kernel/filesystem/fat/fat.h"
#include "kernel/core/sys_info.h"
#include "kernel/arch/x86/asm_functions.h"
#include "kernel/memory/memory_map/memory_map.h"

typedef struct {
    uint16_t attributes;
    uint8_t window_a;
    uint8_t window_b;
    uint16_t granularity;
    uint16_t window_size;
    uint16_t segment_a;
    uint16_t segment_b;
    uint32_t win_func_ptr;
    uint16_t pitch;
    uint16_t width;
    uint16_t height;
    uint8_t w_char;
    uint8_t y_char;
    uint8_t planes;
    uint8_t bpp;
    uint8_t banks;
    uint8_t memory_model;
    uint8_t bank_size;
    uint8_t image_pages;
    uint8_t reserved0;

    uint8_t red_mask;
    uint8_t red_position;
    uint8_t green_mask;
    uint8_t green_position;
    uint8_t blue_mask;
    uint8_t blue_position;
    uint8_t reserved_mask;
    uint8_t reserved_position;
    uint8_t direct_color_attributes;

    uint32_t framebuffer;
    uint32_t off_screen_mem_off;
    uint16_t off_screen_mem_size;
    uint8_t reserved1[206];
} __attribute__((packed)) vbe_mode_info_structure;


void kmain(vbe_mode_info_structure* vbe)
{
    pitch = vbe->pitch;
    pixelwidth = vbe->bpp / 8;
    uint8_t *screen = (uint8_t *)(uintptr_t)vbe->framebuffer;
    idt_init();
    memory_map_init();
    if (!memory_map_init()) {
        for (;;) {
            __asm__ volatile ("cli; hlt");
        }
    }

    terminal_init(screen, vbe->width, vbe->height, vbe->bpp);
    init_timer(1000);
    keyboard_init();
    __asm__ volatile ("sti");
    if (fat_init() < 0) {
        terminal_print("FAT initialization failed!\n", COLOR_ERROR);
    } else {
        terminal_print("FAT initialized!\n", COLOR_SUCCESS);
    }
    play_startup_melody();
    terminal_run();
}
