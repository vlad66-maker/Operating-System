#ifndef SOUND_H
#define SOUND_H
#include <stdint.h>

void sound_play(uint32_t frequency);
void sound_stop(void);
void beep(uint32_t frequency, uint32_t duration_ms);
void play_startup_melody(void);

#endif
