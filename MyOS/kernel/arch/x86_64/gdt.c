
#include <stdint.h>
#include "gdt.h"

struct __attribute__((packed)) gdt_entry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t base_middle;
    uint8_t access;
    uint8_t granularity;
    uint8_t base_high;
};

struct __attribute__((packed)) gdt_pointer {
    uint16_t limit;
    uint64_t base;
};

static struct gdt_entry gdt[3];

static struct gdt_pointer gdt_ptr;

extern void gdt_load(uint64_t pointer);

static void gdt_set_entry(
    int index,
    uint8_t access,
    uint8_t granularity
)
{
    gdt[index].limit_low = 0;
    gdt[index].base_low = 0;
    gdt[index].base_middle = 0;
    gdt[index].access = access;
    gdt[index].granularity = granularity;
    gdt[index].base_high = 0;
}

void gdt_initialize(void)
{
    gdt_set_entry(0, 0x00, 0x00);

    // Kernel code: selector 0x08
    gdt_set_entry(1, 0x9A, 0x20);

    // Kernel data: selector 0x10
    gdt_set_entry(2, 0x92, 0x00);

    gdt_ptr.limit = sizeof(gdt) - 1;
    gdt_ptr.base = (uint64_t)&gdt;

    gdt_load((uint64_t)&gdt_ptr);
}
