#include "kernel/arch/x86/idt/idt.h"
#include "kernel/arch/x86/asm_functions.h"
#include "kernel/drivers/display/video.h"
#include "kernel/drivers/keyboard/keyboard.h"
#include "kernel/arch/x86/timer.h"
#include "kernel/memory/vmm/vmm.h"

extern uint8_t *framebuffer;
extern void irq1_handler_c(void);

static idt_entry_t idt[256];
static idt_ptr_t   idtp;

static const char *exception_messages[32] = {
    "Division By Zero",
    "Debug",
    "Non Maskable Interrupt",
    "Breakpoint",
    "Into Detected Overflow",
    "Out of Bounds",
    "Invalid Opcode",
    "No Coprocessor",
    "Double Fault",
    "Coprocessor Segment Overrun",
    "Bad TSS",
    "Segment Not Present",
    "Stack Fault",
    "General Protection Fault",
    "Page Fault",
    "Unknown Interrupt",
    "Coprocessor Fault",
    "Alignment Check",
    "Machine Check",
    "Reserved", "Reserved", "Reserved", "Reserved", "Reserved",
    "Reserved", "Reserved", "Reserved", "Reserved", "Reserved",
    "Reserved", "Reserved", "Reserved"
};

static void uint32_to_hex(uint32_t val, char *buf) {
    const char *hex = "0123456789ABCDEF";
    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 0; i < 8; i++) {
        buf[9 - i] = hex[val & 0xF];
        val >>= 4;
    }
    buf[10] = '\0';
}

static void draw_reg(int32_t x, int32_t y, const char *label, uint32_t val) {
    char hex_buf[11];
    uint32_to_hex(val, hex_buf);
    draw_string(framebuffer, x, y, label, 0xCCCCCC);
    draw_string(framebuffer, x + 72, y, hex_buf, 0xFFFFFF);
}

void kernel_panic(registers_t *regs) {
    uint32_t fb = (uint32_t)(uintptr_t)framebuffer;
    if (fb != 0) {
        // Если пейджинг уже включен — на всякий случай маппим первые 4 МБ экрана
        uint32_t cr0;
        __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
        if (cr0 & 0x80000000) {
            uint32_t fb_aligned = fb & ~0xFFF;
            for (uint32_t off = 0; off < 4 * 1024 * 1024; off += 4096) {
                vmm_map_page(fb_aligned + off, fb_aligned + off, PAGE_RW);
            }
        }

        // 1. Рисуем сплошную красную полосу сверху экрана (работает при любом BPP: 24 и 32 бита!)
        uint8_t *raw = (uint8_t *)fb;
        for (uint32_t i = 0; i < 1024 * 60 * 3; i += 3) {
            raw[i] = 0x00;     // Blue
            raw[i + 1] = 0x00; // Green
            raw[i + 2] = 0xFF; // Red
        }

        // 2. Рисуем белые квадраты — их количество равно номеру ошибки (regs->int_no)
        for (uint32_t n = 0; n < regs->int_no && n < 32; n++) {
            for (uint32_t y = 15; y < 40; y++) {
                for (uint32_t x = 15 + n * 25; x < 32 + n * 25; x++) {
                    uint32_t pos = (y * 1024 + x) * 3;
                    raw[pos] = 0xFF;
                    raw[pos + 1] = 0xFF;
                    raw[pos + 2] = 0xFF;
                }
            }
        }
    }

    // Останавливаем процессор здесь, чтобы не уйти в перезагрузку
    while (1) {
        __asm__ volatile ("cli; hlt");
    }
}


static void idt_set_gate(uint8_t num, uint32_t base, uint16_t sel, uint8_t flags) {
    idt[num].base_low  = base & 0xFFFF;
    idt[num].base_high = (base >> 16) & 0xFFFF;
    idt[num].sel       = sel;
    idt[num].always0   = 0;
    idt[num].flags     = flags;
}

static void pic_remap(void) {
    outb(0x20, 0x11);
    outb(0xA0, 0x11);
    outb(0x21, 0x20);
    outb(0xA1, 0x28);
    outb(0x21, 0x04);
    outb(0xA1, 0x02);
    outb(0x21, 0x01);
    outb(0xA1, 0x01);

    outb(0x21, 0xFC);
    outb(0xA1, 0xFF);
}

void idt_init(void) {
    idtp.limit = (sizeof(idt_entry_t) * 256) - 1;
    idtp.base  = (uint32_t)&idt;

    for (int i = 0; i < 256; i++) {
        idt_set_gate(i, 0, 0, 0);
    }

    uint16_t cs;
    __asm__ volatile ("mov %%cs, %0" : "=r"(cs));

    void (*isr_table[32])(void) = {
        isr0,  isr1,  isr2,  isr3,  isr4,  isr5,  isr6,  isr7,
        isr8,  isr9,  isr10, isr11, isr12, isr13, isr14, isr15,
        isr16, isr17, isr18, isr19, isr20, isr21, isr22, isr23,
        isr24, isr25, isr26, isr27, isr28, isr29, isr30, isr31
    };
    for (int i = 0; i < 32; i++) {
        idt_set_gate(i, (uint32_t)isr_table[i], cs, 0x8E);
    }

    pic_remap();
    void (*irq_table[16])(void) = {
        irq0,  irq1,  irq2,  irq3,  irq4,  irq5,  irq6,  irq7,
        irq8,  irq9,  irq10, irq11, irq12, irq13, irq14, irq15
    };
    for (int i = 0; i < 16; i++) {
        idt_set_gate(32 + i, (uint32_t)irq_table[i], cs, 0x8E);
    }
    extern void irq0_stub(void);
    extern void irq1_stub(void);

    idt_set_gate(32, (uint32_t)irq0_stub, cs, 0x8E);
    idt_set_gate(33, (uint32_t)irq1_stub, cs, 0x8E);
    idt_set_gate(0x80, (uint32_t)isr128, cs, 0xEE);

    __asm__ volatile ("lidt (%0)" : : "r"(&idtp));
}

void isr_handler(registers_t *regs) {
    if (regs->int_no < 32) {
        kernel_panic(regs);
    } 
    else if (regs->int_no == 0x80) {
        if (regs->eax == 1) {
            draw_string(framebuffer, (int32_t)regs->ecx, (int32_t)regs->edx, (const char *)regs->ebx, 0x00FF00);
        }
    }
}

void irq_handler(registers_t *regs) {
    if (regs->int_no == 32) {
        timer_handler();
        return;
    }
    else if (regs->int_no == 33) {
        irq1_handler_c();
        return;
    }

    if (regs->int_no >= 40) {
        outb(0xA0, 0x20);
    }
    outb(0x20, 0x20);
}
