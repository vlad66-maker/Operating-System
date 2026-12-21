// idt.c
#include "idt.h"
#include "asm_functions.h"

typedef struct __attribute__((packed)) {
    uint16_t base_low;
    uint16_t sel;
    uint8_t  always0;
    uint8_t  flags;
    uint16_t base_high;
} idt_entry_t;

typedef struct __attribute__((packed)) {
    uint16_t limit;
    uint32_t base;
} idt_ptr_t;

static idt_entry_t idt[256];
static idt_ptr_t   idtp;

extern void irq1_stub(void);
extern void irq0_stub(void);

static void idt_set_gate(uint8_t num, uint32_t base, uint16_t sel, uint8_t flags) {
    idt[num].base_low  = base & 0xFFFF;
    idt[num].base_high = (base >> 16) & 0xFFFF;
    idt[num].sel       = sel;
    idt[num].always0   = 0;
    idt[num].flags     = flags;
}

static void pic_remap(void) {
    // Инициализация Master и Slave PIC
    outb(0x20, 0x11);
    outb(0xA0, 0x11);
    // Смещаем IRQ0..7 -> 0x20..0x27, IRQ8..15 -> 0x28..0x2F
    outb(0x21, 0x20);
    outb(0xA1, 0x28);
    outb(0x21, 0x04);
    outb(0xA1, 0x02);
    outb(0x21, 0x01);
    outb(0xA1, 0x01);

    // Маскируем все прерывания, кроме IRQ1 (клавиатура, бит 1 = 0 -> 11111101b = 0xFD)
    outb(0x21, 0xFC);
    outb(0xA1, 0xFF);
}

void idt_init(void) {
    idtp.limit = (sizeof(idt_entry_t) * 256) - 1;
    idtp.base  = (uint32_t)&idt;

    for (int i = 0; i < 256; i++) {
        idt_set_gate(i, 0, 0, 0);
    }

    pic_remap();

    uint16_t code_selector;
    __asm__ volatile ("mov %%cs, %0" : "=r"(code_selector));
    // Вектор 33 (0x21) = IRQ1 (клавиатура). 0x08 — сегмент кода GDT, 0x8E — 32-bit Interrupt Gate
    idt_set_gate(32, (uint32_t)irq0_stub, code_selector, 0x8E);
    idt_set_gate(33, (uint32_t)irq1_stub, code_selector, 0x8E);

    __asm__ volatile ("lidt (%0)" : : "r"(&idtp));
    __asm__ volatile ("sti"); // разрешаем аппаратные прерывания
}
