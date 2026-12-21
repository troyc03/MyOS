#ifndef IDT_H
#define IDT_H

#include <stdint.h>

#define IDT_ENTRIES 256
#define IDT_KERNEL_CODE_SELECTOR 0x08
#define IDT_INTERRUPT_GATE 0x8E
#define IDT_USER_INTERRUPT_GATE 0xEE

void idt_initialize(void);
void idt_set_gate(uint8_t vector, uint64_t handler, uint8_t flags);

#endif
