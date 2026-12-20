
#ifndef INTERRUPTS_H
#define INTERRUPTS_H

#include <stdint.h>

void interrupt_dispatch(uint64_t vector);
void interrupts_enable(void);
void interrupts_disable(void);

#endif
