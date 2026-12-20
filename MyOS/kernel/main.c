#include <stdint.h>

#include "terminal/terminal.h"
#include "drivers/keyboard.h"
#include "drivers/timer.h"
#include "memory/meminfo.h"
#include "shell/shell.h"

#include "arch/x86_64/gdt.h"
#include "arch/x86_64/idt.h"
#include "arch/x86_64/pic.h"
#include "arch/x86_64/interrupts.h"

#define MULTIBOOT2_BOOTLOADER_MAGIC 0x36D76289

void kernel_main(uint32_t multiboot_magic, uint32_t multiboot_info)
{
    interrupts_disable();
    terminal_initialize();

    terminal_set_color(
        TERMINAL_COLOR_LIGHT_CYAN,
        TERMINAL_COLOR_BLACK
    );
    terminal_writeline("===================================");
    terminal_writeline("              MyOS                 ");
    terminal_writeline("===================================");
    terminal_set_color(
        TERMINAL_COLOR_LIGHT_GREY,
        TERMINAL_COLOR_BLACK
    );

    if (multiboot_magic != MULTIBOOT2_BOOTLOADER_MAGIC)
    {
        terminal_writeline("ERROR: Invalid Multiboot2 boot magic.");
        terminal_writeline("Kernel halted.");

        for (;;)
            __asm__ volatile ("cli; hlt");
    }

    terminal_writeline("Multiboot2 boot successful.");
    if (!meminfo_initialize(multiboot_info))
        terminal_writeline("Warning: Multiboot2 memory map unavailable.");

    gdt_initialize();
    idt_initialize();
    pic_initialize();
    timer_initialize();
    keyboard_initialize();

    shell_initialize();
    interrupts_enable();

    terminal_writeline("");
    terminal_writeline("MyOS prototype is ready.");
    terminal_writeline("Type 'help' to see available commands.");
    terminal_writeline("");

    shell_run();
}
