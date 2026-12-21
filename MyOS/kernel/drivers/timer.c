
#include <stdint.h>

#include "timer.h"
#include "arch/x86_64/pic.h"

#define PIT_CHANNEL0 0x40
#define PIT_COMMAND  0x43
#define PIT_BASE_FREQUENCY 1193182

static volatile uint64_t timer_ticks = 0;

static void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile (
        "outb %0, %1"
        :
        : "a"(value), "Nd"(port)
    );
}

void timer_initialize(void)
{
    uint16_t divisor =
        (uint16_t)(PIT_BASE_FREQUENCY / TIMER_FREQUENCY);

    timer_ticks = 0;

    /* Channel 0, low/high byte, square wave mode. */
    outb(PIT_COMMAND, 0x36);

    outb(PIT_CHANNEL0, (uint8_t)(divisor & 0xFF));
    outb(PIT_CHANNEL0, (uint8_t)(divisor >> 8));

    /* Enable timer IRQ. */
    pic_unmask_irq(0);
}

void timer_interrupt_handler(void)
{
    timer_ticks++;
}

uint64_t timer_get_ticks(void)
{
    return timer_ticks;
}

uint64_t timer_get_uptime(void)
{
    return timer_ticks / TIMER_FREQUENCY;
}
