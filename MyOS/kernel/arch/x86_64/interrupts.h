
#ifndef INTERRUPTS_H
#define INTERRUPTS_H

#include <stdint.h>

uint64_t interrupt_dispatch(uint64_t vector, uint64_t saved_stack);
int exception_dispatch(uint64_t vector, uint64_t error, uint64_t code_segment,
                       uint64_t *saved_instruction_pointer);
void interrupts_enable(void);
void interrupts_disable(void);

#endif
