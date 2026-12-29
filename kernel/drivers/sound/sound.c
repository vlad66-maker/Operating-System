#include "kernel/drivers/sound/sound.h"
#include "kernel/arch/x86/asm_functions.h"
#include "kernel/arch/x86/timer.h"
#include <stdint.h>

void sound_play(uint32_t frequency) {
    if (frequency == 0) {
        sound_stop();
        return;
    }

    uint32_t divisor = 1193182 / frequency;

    outb(0x43, 0xB6);
    outb(0x42, (uint8_t)(divisor & 0xFF));
    outb(0x42, (uint8_t)((divisor >> 8) & 0xFF));

    uint8_t tmp = inb(0x61);
    if ((tmp & 0x03) != 0x03) {
        outb(0x61, tmp | 0x03);
    }
}

void sound_stop(void) {
    uint8_t tmp = inb(0x61) & 0xFC;
    outb(0x61, tmp);
}

void beep(uint32_t frequency, uint32_t duration_ms) {
    sound_play(frequency);
    sleep(duration_ms);
    sound_stop();
}

void play_startup_melody(void) {
    beep(523, 120);
    sleep(35);
    beep(659, 120);
    sleep(35);
    beep(784, 120);
    sleep(35);
    beep(988, 120);
    sleep(45);
    beep(1047, 160);
    sleep(65);
}
