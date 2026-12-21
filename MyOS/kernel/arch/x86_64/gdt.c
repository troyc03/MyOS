#include <stdint.h>
#include "gdt.h"

#define GDT_ENTRIES 7
#define TSS_SELECTOR 0x28

struct __attribute__((packed)) gdt_pointer {
    uint16_t limit;
    uint64_t base;
};

/* 64-bit architectural Task State Segment. */
struct __attribute__((packed)) x86_64_tss {
    uint32_t reserved0;
    uint64_t rsp0;
    uint64_t rsp1;
    uint64_t rsp2;
    uint64_t reserved1;
    uint64_t ist1;
    uint64_t ist2;
    uint64_t ist3;
    uint64_t ist4;
    uint64_t ist5;
    uint64_t ist6;
    uint64_t ist7;
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base;
};

static uint64_t gdt[GDT_ENTRIES] __attribute__((aligned(16)));
static struct gdt_pointer gdt_ptr;
static struct x86_64_tss tss __attribute__((aligned(16)));

extern void gdt_load(uint64_t pointer);
extern void tss_load(uint16_t selector);

static void gdt_set_tss_descriptor(uint64_t base, uint32_t limit)
{
    /* Present, DPL 0, available 64-bit TSS (system descriptor type 0x9). */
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
    for (unsigned i = 0; i < GDT_ENTRIES; ++i)
        gdt[i] = 0;

    /* Flat long-mode kernel and user segments. */
    gdt[1] = 0x00AF9A000000FFFFULL; /* 0x08: kernel code, DPL 0 */
    gdt[2] = 0x00CF92000000FFFFULL; /* 0x10: kernel data, DPL 0 */
    gdt[3] = 0x00CFF2000000FFFFULL; /* 0x18: user data, DPL 3 */
    gdt[4] = 0x00AFFA000000FFFFULL; /* 0x20: user code, DPL 3 */

    for (unsigned i = 0; i < sizeof(tss); ++i)
        ((uint8_t *)&tss)[i] = 0;

    /* Disable user-mode I/O-port access unless explicitly permitted later. */
    tss.iomap_base = sizeof(tss);
    gdt_set_tss_descriptor((uint64_t)(uintptr_t)&tss, sizeof(tss) - 1);

    gdt_ptr.limit = sizeof(gdt) - 1;
    gdt_ptr.base = (uint64_t)(uintptr_t)gdt;

    gdt_load((uint64_t)(uintptr_t)&gdt_ptr);
    tss_load(TSS_SELECTOR);
}

void gdt_set_kernel_stack(uint64_t stack_top)
{
    tss.rsp0 = stack_top;
}
