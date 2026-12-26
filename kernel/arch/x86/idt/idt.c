#include "kernel/arch/x86/idt/idt.h"
#include "kernel/arch/x86/asm_functions.h"
#include "kernel/drivers/display/video.h"
#include "kernel/drivers/keyboard/keyboard.h"
#include "kernel/arch/x86/timer.h"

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
    fill_rect(framebuffer, 150, 0, 0, 1024, 768);

    draw_string(framebuffer, 40, 40,  "==================================================", 0xFFAAAA);
    draw_string(framebuffer, 40, 56,  "                 KERNEL PANIC                     ", 0xFFFFFF);
    draw_string(framebuffer, 40, 72,  "==================================================", 0xFFAAAA);

    const char *reason = (regs->int_no < 32) ? exception_messages[regs->int_no] : "Manual Kernel Panic";
    draw_string(framebuffer, 40, 104, "Exception:", 0xFFCCCC);
    draw_string(framebuffer, 130, 104, reason, 0xFFFF00);

    draw_reg(40,  140, "INT_NO:", regs->int_no);
    draw_reg(240, 140, "ERR:   ", regs->err_code);
    draw_reg(440, 140, "EIP:   ", regs->eip);

    draw_reg(40,  180, "EAX:   ", regs->eax);
    draw_reg(40,  200, "EBX:   ", regs->ebx);
    draw_reg(40,  220, "ECX:   ", regs->ecx);
    draw_reg(40,  240, "EDX:   ", regs->edx);

    draw_reg(240, 180, "ESI:   ", regs->esi);
    draw_reg(240, 200, "EDI:   ", regs->edi);
    draw_reg(240, 220, "ESP:   ", regs->esp);
    draw_reg(240, 240, "EBP:   ", regs->ebp);

    draw_reg(440, 180, "CS:    ", regs->cs);
    draw_reg(440, 200, "EFLAGS:", regs->eflags);

    draw_string(framebuffer, 40, 290, "System halted. Please reboot your computer.", 0xFFFFFF);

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

    idt_set_gate(32, (uint32_t)irq0_stub, cs, 0x8E); // Возвращаем твой таймер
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
