
#include <stdint.h>

#include "terminal/terminal.h"

#include "drivers/keyboard.h"
#include "drivers/mouse.h"
#include "drivers/timer.h"

#include "memory/meminfo.h"
#include "memory/pmm.h"
#include "memory/vmm.h"
#include "memory/heap.h"
#include "graphics/framebuffer.h"
#include "../syscall/syscall.h"
#include "fs/vfs.h"
#include "shell/shell.h"

#include "arch/x86_64/gdt.h"
#include "arch/x86_64/idt.h"
#include "arch/x86_64/pic.h"
#include "arch/x86_64/interrupts.h"
#include "arch/x86_64/scheduler.h"

#include "lib/printf.h"
#include "lib/string.h"

#define MULTIBOOT2_BOOTLOADER_MAGIC 0x36D76289

static volatile uint64_t background_work_count;

static void background_worker(void *argument)
{
    (void)argument;
    for (;;) {
        ++background_work_count;
        scheduler_sleep(TIMER_FREQUENCY);
    }
}

void kernel_main(uint32_t multiboot_magic, uint32_t multiboot_info)
{
    interrupts_disable();

    /* Validate Multiboot2 boot information. */
    if (multiboot_magic != MULTIBOOT2_BOOTLOADER_MAGIC)
    {
        terminal_initialize();
        terminal_writeline("[ERROR] Invalid Multiboot2 boot magic.");
        terminal_writeline("Kernel halted.");

        for (;;)
        {
            __asm__ volatile ("cli; hlt");
        }
    }

    int framebuffer_ready = framebuffer_initialize(multiboot_info);
    if (framebuffer_ready)
    {
        mouse_set_bounds(
            framebuffer_get_width(),
            framebuffer_get_height()
        );
    }

    terminal_initialize();

    terminal_set_color(
        TERMINAL_COLOR_LIGHT_CYAN,
        TERMINAL_COLOR_BLACK
    );

    terminal_writeline("===================================");
    terminal_writeline("              MyOS v0.5            ");
    terminal_writeline("===================================");

    terminal_set_color(
        TERMINAL_COLOR_LIGHT_GREY,
        TERMINAL_COLOR_BLACK
    );

    terminal_writeline("[OK] Multiboot2 boot successful.");

    /* Initialize memory information. */
    if (meminfo_initialize(multiboot_info))
    {
        terminal_writeline("[OK] Memory information initialized.");
    }
    else
    {
        terminal_writeline("[WARNING] Memory map unavailable.");
    }

    /* Initialize physical and virtual memory management. */
    if (pmm_initialize(multiboot_info))
        terminal_writeline("[OK] Physical memory manager initialized.");
    else
        terminal_writeline("[WARNING] Physical memory manager unavailable.");

    vmm_initialize();
    terminal_writeline("[OK] Virtual memory manager initialized.");

    heap_initialize();
    terminal_writeline("[OK] Kernel heap initialized.");

    if (framebuffer_ready)
        terminal_writeline("[OK] Framebuffer initialized.");
    else
        terminal_writeline("[INFO] Framebuffer unavailable; using VGA text mode.");

    syscall_initialize();
    terminal_writeline("[OK] Kernel syscall dispatcher initialized.");

    /* Initialize virtual file system. */
    vfs_initialize();
    terminal_writeline("[OK] VFS initialized (RAM-backed).");

    /* Initialize CPU descriptor tables. */
    gdt_initialize();
    terminal_writeline("[OK] GDT initialized.");

    idt_initialize();
    terminal_writeline("[OK] IDT initialized.");

    /* Initialize interrupt controller. */
    pic_initialize();
    terminal_writeline("[OK] PIC initialized.");

    /* Initialize timer. */
    timer_initialize();
    terminal_writeline("[OK] Timer initialized.");

    /* Start the preemptive kernel scheduler before enabling IRQs. */
    scheduler_initialize();
    if (scheduler_start_task("worker", background_worker, 0) >= 0)
        terminal_writeline("[OK] Scheduler initialized; worker task created.");
    else
        terminal_writeline("[WARNING] Scheduler worker creation failed.");

    /* Initialize keyboard. */
    keyboard_initialize();
    terminal_writeline("[OK] Keyboard initialized.");

    /* Initialize PS/2 mouse. */
    mouse_initialize();
    terminal_writeline("[OK] Mouse initialization attempted.");

    /* Initialize shell. */
    shell_initialize();
    terminal_writeline("[OK] Shell initialized.");

    /* Enable hardware interrupts. */
    interrupts_enable();

    terminal_writeline("");

    terminal_set_color(
        TERMINAL_COLOR_LIGHT_GREEN,
        TERMINAL_COLOR_BLACK
    );

    terminal_writeline("Welcome to MyOS (v0.5)!");

    terminal_set_color(
        TERMINAL_COLOR_LIGHT_GREY,
        TERMINAL_COLOR_BLACK
    );

    terminal_writeline("Keyboard and mouse support enabled.");
    terminal_writeline("NOTE: MyOS is still a work in progress.");
    terminal_writeline("Type 'help' to see available commands.");

    terminal_writeline("");

    /* Start the shell. */
    shell_run();

    /* Halt if the shell ever returns. */
    for (;;)
    {
        __asm__ volatile ("hlt");
    }
}
