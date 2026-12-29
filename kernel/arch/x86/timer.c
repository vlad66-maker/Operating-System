#include <stdint.h>
#include "kernel/arch/x86/timer.h"
#include "kernel/arch/x86/asm_functions.h"

volatile uint32_t ticks = 0;

void init_timer(uint32_t frequency)
{
    uint32_t divisor = 1193182 / frequency;
    outb(0x43, 0x36);
    outb(0x40, (uint8_t)(divisor & 0xFF));
    outb(0x40, (uint8_t)((divisor >> 8) & 0xFF));
}

void timer_handler(void) {
    ticks++;
    outb(0x20, 0x20);
}
void sleep(uint32_t ms)
{
    uint32_t target = ticks + ms;
    while (ticks < target) {
        __asm__ volatile ("hlt");
    }
}

// void nop_sleep(uint32_t ms)
// {
//     uint32_t target = ticks + ms;
//     while (ticks < target) {
//         __asm__ volatile ("nop");
//     }
// }