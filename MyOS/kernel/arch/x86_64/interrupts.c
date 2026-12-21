
#include <stdint.h>

#include "interrupts.h"
#include "pic.h"
#include "scheduler.h"

#include "drivers/timer.h"
#include "drivers/keyboard.h"
#include "drivers/mouse.h"

uint64_t interrupt_dispatch(uint64_t vector, uint64_t saved_stack)
{
    switch (vector)
    {
        case 32:
            timer_interrupt_handler();
            pic_send_eoi(0);
            return scheduler_on_timer(saved_stack);

        case 33:
            keyboard_interrupt_handler();
            pic_send_eoi(1);
            break;

        case 44:
            mouse_interrupt_handler();
            pic_send_eoi(12);
            break;

        default:
            break;
    }
    return saved_stack;
}

void interrupts_enable(void)
{
    __asm__ volatile ("sti" ::: "memory");
}

void interrupts_disable(void)
{
    __asm__ volatile ("cli" ::: "memory");
}
