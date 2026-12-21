
#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>

#define TIMER_FREQUENCY 100

void timer_initialize(void);
void timer_interrupt_handler(void);

uint64_t timer_get_ticks(void);
uint64_t timer_get_uptime(void);

#endif
