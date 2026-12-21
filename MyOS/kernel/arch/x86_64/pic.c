
#include <stdint.h>
#include "pic.h"

#define PIC1_COMMAND 0x20
#define PIC1_DATA    0x21
#define PIC2_COMMAND 0xA0
#define PIC2_DATA    0xA1

static void io_wait(void)
{
    __asm__ volatile ("outb %%al, $0x80" : : "a"(0));
}

static void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile (
        "outb %0, %1"
        :
        : "a"(value), "Nd"(port)
    );
}

static uint8_t inb(uint16_t port)
{
    uint8_t value;

    __asm__ volatile (
        "inb %1, %0"
        : "=a"(value)
        : "Nd"(port)
    );

    return value;
}

void pic_initialize(void)
{
    uint8_t master_mask = inb(PIC1_DATA);
    uint8_t slave_mask = inb(PIC2_DATA);

    /* Begin PIC initialization. */
    outb(PIC1_COMMAND, 0x11);
    io_wait();

    outb(PIC2_COMMAND, 0x11);
    io_wait();

    /* Remap master PIC to vectors 32-39. */
    outb(PIC1_DATA, 0x20);
    io_wait();

    /* Remap slave PIC to vectors 40-47. */
    outb(PIC2_DATA, 0x28);
    io_wait();

    /* Configure master/slave relationship. */
    outb(PIC1_DATA, 0x04);
    io_wait();

    outb(PIC2_DATA, 0x02);
    io_wait();

    /* Set 8086 mode. */
    outb(PIC1_DATA, 0x01);
    io_wait();

    outb(PIC2_DATA, 0x01);
    io_wait();

    /* Restore the previous interrupt masks. */
    outb(PIC1_DATA, master_mask);
    outb(PIC2_DATA, slave_mask);
}

void pic_send_eoi(uint8_t irq)
{
    if (irq >= 8)
        outb(PIC2_COMMAND, 0x20);

    outb(PIC1_COMMAND, 0x20);
}

void pic_unmask_irq(uint8_t irq)
{
    if (irq >= 16)
        return;

    uint16_t port = (irq < 8) ? PIC1_DATA : PIC2_DATA;
    uint8_t line = (irq < 8) ? irq : irq - 8;

    uint8_t mask = inb(port);
    mask &= (uint8_t)~(1u << line);

    outb(port, mask);
}

void pic_mask_irq(uint8_t irq)
{
    if (irq >= 16)
        return;

    uint16_t port = (irq < 8) ? PIC1_DATA : PIC2_DATA;
    uint8_t line = (irq < 8) ? irq : irq - 8;

    uint8_t mask = inb(port);
    mask |= (uint8_t)(1u << line);

    outb(port, mask);
}
