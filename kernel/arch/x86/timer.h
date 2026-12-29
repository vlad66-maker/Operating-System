#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>

extern volatile uint32_t ticks;

void init_timer(uint32_t frequency);
void timer_handler(void);
void sleep(uint32_t ms);
// void nop_sleep(uint32_t ms);

#endif
