
#include <stdint.h>

#include "interrupts.h"
#include "drivers/timer.h"
#include "drivers/keyboard.h"
#include "pic.h"

void interrupt_dispatch(uint64_t vector)
{
    if (vector == 32)
    {
        timer_interrupt_handler();
        pic_send_eoi(0);
    }
    else if (vector == 33)
    {
        keyboard_interrupt_handler();
        pic_send_eoi(1);
    }
}

void interrupts_enable(void)
{
    __asm__ volatile ("sti");
}

void interrupts_disable(void)
{
    __asm__ volatile ("cli");
}
