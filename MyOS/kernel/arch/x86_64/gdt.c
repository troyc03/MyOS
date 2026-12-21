#include <stdint.h>
#include "gdt.h"

#define GDT_ENTRIES 7
#define TSS_SELECTOR 0x28
#define RING0_STACK_SIZE 16384

struct __attribute__((packed)) gdt_pointer { uint16_t limit; uint64_t base; };

struct __attribute__((packed)) x86_64_tss {
    uint32_t reserved0;
    uint64_t rsp0, rsp1, rsp2, reserved1;
    uint64_t ist1, ist2, ist3, ist4, ist5, ist6, ist7;
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base;
};

static uint64_t gdt[GDT_ENTRIES] __attribute__((aligned(16)));
static struct gdt_pointer gdt_ptr;
static struct x86_64_tss tss __attribute__((aligned(16)));
static uint8_t ring0_entry_stack[RING0_STACK_SIZE] __attribute__((aligned(16)));

extern void gdt_load(uint64_t pointer);
extern void tss_load(uint16_t selector);

static uint64_t bootstrap_stack_top(void)
{
    return ((uint64_t)(uintptr_t)&ring0_entry_stack[sizeof(ring0_entry_stack)]) & ~0xFULL;
}

static void gdt_set_tss_descriptor(uint64_t base, uint32_t limit)
{
    const uint64_t access = 0x89;
    gdt[5] = ((uint64_t)(limit & 0xFFFF)) |
             ((base & 0xFFFFFFULL) << 16) |
             (access << 40) |
             ((uint64_t)((limit >> 16) & 0x0F) << 48) |
             (((base >> 24) & 0xFFULL) << 56);
    gdt[6] = base >> 32;
}

void gdt_initialize(void)
{
    for (unsigned i = 0; i < GDT_ENTRIES; ++i) gdt[i] = 0;
    gdt[1] = 0x00AF9A000000FFFFULL;
    gdt[2] = 0x00CF92000000FFFFULL;
    gdt[3] = 0x00CFF2000000FFFFULL;
    gdt[4] = 0x00AFFA000000FFFFULL;

    for (unsigned i = 0; i < sizeof(tss); ++i) ((uint8_t *)&tss)[i] = 0;
    tss.rsp0 = bootstrap_stack_top();
    tss.iomap_base = sizeof(tss);
    gdt_set_tss_descriptor((uint64_t)(uintptr_t)&tss, sizeof(tss) - 1);

    gdt_ptr.limit = sizeof(gdt) - 1;
    gdt_ptr.base = (uint64_t)(uintptr_t)gdt;
    gdt_load((uint64_t)(uintptr_t)&gdt_ptr);
    tss_load(TSS_SELECTOR);
}

void gdt_set_kernel_stack(uint64_t stack_top)
{
    tss.rsp0 = stack_top & ~0xFULL;
}

void gdt_reset_kernel_stack(void)
{
    tss.rsp0 = bootstrap_stack_top();
}
