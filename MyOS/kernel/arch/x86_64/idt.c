#include <stdint.h>
#include "idt.h"

extern void irq0_stub(void);
extern void irq1_stub(void);
extern void irq12_stub(void);
extern void syscall_stub(void);
extern void (*exception_stub_table[])(void);
extern void idt_load(uint64_t pointer);

struct __attribute__((packed)) idt_entry {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t ist;
    uint8_t flags;
    uint16_t offset_middle;
    uint32_t offset_high;
    uint32_t reserved;
};

struct __attribute__((packed)) idt_pointer { uint16_t limit; uint64_t base; };

static struct idt_entry idt[IDT_ENTRIES];
static struct idt_pointer idt_ptr;

void idt_set_gate(uint8_t vector, uint64_t handler, uint8_t flags)
{
    struct idt_entry *entry = &idt[vector];
    entry->offset_low = (uint16_t)(handler & 0xFFFF);
    entry->selector = IDT_KERNEL_CODE_SELECTOR;
    entry->ist = 0;
    entry->flags = flags;
    entry->offset_middle = (uint16_t)((handler >> 16) & 0xFFFF);
    entry->offset_high = (uint32_t)(handler >> 32);
    entry->reserved = 0;
}

void idt_initialize(void)
{
    for (uint32_t i = 0; i < IDT_ENTRIES; ++i) {
        idt[i].offset_low = 0;
        idt[i].selector = 0;
        idt[i].ist = 0;
        idt[i].flags = 0;
        idt[i].offset_middle = 0;
        idt[i].offset_high = 0;
        idt[i].reserved = 0;
    }

    for (uint32_t vector = 0; vector < 32; ++vector)
        idt_set_gate((uint8_t)vector,
                     (uint64_t)(uintptr_t)exception_stub_table[vector],
                     IDT_INTERRUPT_GATE);

    idt_set_gate(32, (uint64_t)irq0_stub, IDT_INTERRUPT_GATE);
    idt_set_gate(33, (uint64_t)irq1_stub, IDT_INTERRUPT_GATE);
    idt_set_gate(44, (uint64_t)irq12_stub, IDT_INTERRUPT_GATE);
    /* DPL 3 permits user code to invoke int 0x80; handler executes in Ring 0. */
    idt_set_gate(0x80, (uint64_t)syscall_stub, IDT_USER_INTERRUPT_GATE);

    idt_ptr.limit = sizeof(idt) - 1;
    idt_ptr.base = (uint64_t)(uintptr_t)&idt[0];
    idt_load((uint64_t)(uintptr_t)&idt_ptr);
}
