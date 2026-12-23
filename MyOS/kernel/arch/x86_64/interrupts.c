
#include <stdint.h>

#include "interrupts.h"
#include "pic.h"
#include "scheduler.h"

#include "drivers/timer.h"
#include "drivers/keyboard.h"
#include "drivers/mouse.h"
#include "terminal/terminal.h"

extern const uint8_t user_copy_from_start[];
extern const uint8_t user_copy_from_end[];
extern const uint8_t user_copy_from_fixup[];
extern const uint8_t user_copy_to_start[];
extern const uint8_t user_copy_to_end[];
extern const uint8_t user_copy_to_fixup[];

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

int exception_dispatch(uint64_t vector, uint64_t error, uint64_t code_segment,
                       uint64_t *saved_instruction_pointer)
{
    (void)error;
    uintptr_t instruction = saved_instruction_pointer
        ? (uintptr_t)*saved_instruction_pointer : 0;
    if ((code_segment & 3) == 0 && vector == 14 &&
        instruction >= (uintptr_t)user_copy_from_start &&
        instruction < (uintptr_t)user_copy_from_end) {
        *saved_instruction_pointer = (uintptr_t)user_copy_from_fixup;
        return 1;
    }
    if ((code_segment & 3) == 0 && vector == 14 &&
        instruction >= (uintptr_t)user_copy_to_start &&
        instruction < (uintptr_t)user_copy_to_end) {
        *saved_instruction_pointer = (uintptr_t)user_copy_to_fixup;
        return 1;
    }

    if ((code_segment & 3) == 3) {
        terminal_writeline("[FAULT] User process terminated.");
        scheduler_exit_current();
    }

    terminal_writeline("[FATAL] Kernel exception; system halted.");
    for (;;)
        __asm__ volatile ("cli; hlt" ::: "memory");
}

void interrupts_enable(void)
{
    __asm__ volatile ("sti" ::: "memory");
}

void interrupts_disable(void)
{
    __asm__ volatile ("cli" ::: "memory");
}
