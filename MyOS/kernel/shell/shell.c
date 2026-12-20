
#include <stdint.h>

#include "shell.h"
#include "terminal/terminal.h"
#include "drivers/keyboard.h"
#include "drivers/timer.h"
#include "memory/meminfo.h"

#define INPUT_BUFFER_SIZE 128

static char input_buffer[INPUT_BUFFER_SIZE];

/* String utilities */

static int string_equals(const char *a, const char *b)
{
    while (*a && *b)
    {
        if (*a != *b)
            return 0;

        a++;
        b++;
    }

    return *a == '\0' && *b == '\0';
}

static const char *skip_spaces(const char *text)
{
    while (*text == ' ')
        text++;

    return text;
}

static void print_number(uint64_t number)
{
    char buffer[21];
    int index = 0;

    if (number == 0)
    {
        terminal_putchar('0');
        return;
    }

    while (number > 0)
    {
        buffer[index++] = '0' + (char)(number % 10);
        number /= 10;
    }

    while (index > 0)
        terminal_putchar(buffer[--index]);
}

static void cpuid(
    uint32_t leaf,
    uint32_t subleaf,
    uint32_t *eax,
    uint32_t *ebx,
    uint32_t *ecx,
    uint32_t *edx
)
{
    __asm__ volatile (
        "cpuid"
        : "=a"(*eax), "=b"(*ebx), "=c"(*ecx), "=d"(*edx)
        : "a"(leaf), "c"(subleaf)
    );
}

/* Built-in commands */

static void command_help(void)
{
    terminal_writeline("Available commands:");
    terminal_writeline("  help     - Show available commands");
    terminal_writeline("  clear    - Clear the screen");
    terminal_writeline("  echo     - Print text");
    terminal_writeline("  about    - About MyOS");
    terminal_writeline("  version  - Show OS version");
    terminal_writeline("  uptime   - Show system uptime");
    terminal_writeline("  timer    - Show timer information");
    terminal_writeline("  cpuinfo  - Show processor information");
    terminal_writeline("  meminfo  - Show usable physical memory");
    terminal_writeline("  whoami   - Show the current user");
    terminal_writeline("  reboot   - Reboot the system");
    terminal_writeline("  exit     - Shut down the system");
}

static void command_about(void)
{
    terminal_writeline("MyOS");
    terminal_writeline("A hobby operating system.");
    terminal_writeline("Architecture: x86_64");
    terminal_writeline("Bootloader: GRUB 2 / Multiboot2");
    terminal_writeline("Kernel language: C and Assembly");
}

static void command_version(void)
{
    terminal_writeline("MyOS version 0.1");
}

static void command_whoami(void)
{
    terminal_writeline("MyOS/root");
}

static void command_reboot(void)
{
    uint8_t status;

    __asm__ volatile ("cli");

    do
    {
        __asm__ volatile (
            "inb %1, %0"
            : "=a"(status)
            : "Nd"((uint16_t)0x64)
        );
    }
    while (status & 0x02);

    __asm__ volatile (
        "outb %0, %1"
        :
        : "a"((uint8_t)0xFE), "Nd"((uint16_t)0x64)
    );

    for (;;)
        __asm__ volatile ("hlt");
}

static void command_exit(void)
{
    terminal_writeline("Shutting down...");

    __asm__ volatile ("cli");

    /* ISA/ACPI poweroff ports used by QEMU and Bochs. */
    __asm__ volatile (
        "outw %0, %1"
        :
        : "a"((uint16_t)0x2000), "Nd"((uint16_t)0x604)
    );

    __asm__ volatile (
        "outw %0, %1"
        :
        : "a"((uint16_t)0x2000), "Nd"((uint16_t)0xB004)
    );

    for (;;)
        __asm__ volatile ("hlt");
}

static void command_echo(const char *arguments)
{
    terminal_writeline(arguments);
}

static void command_uptime(void)
{
    uint64_t seconds = timer_get_uptime();

    terminal_write("System uptime: ");
    print_number(seconds);
    terminal_writeline(" seconds");
}

static void command_timer(void)
{
    terminal_writeline("Timer information:");
    terminal_writeline("  Device: Programmable Interval Timer");
    terminal_writeline("  Channel: 0");

    terminal_write("  Frequency: ");
    print_number(TIMER_FREQUENCY);
    terminal_writeline(" Hz");

    terminal_write("  Ticks: ");
    print_number(timer_get_ticks());
    terminal_putchar('\n');

    terminal_write("  Uptime: ");
    print_number(timer_get_uptime());
    terminal_writeline(" seconds");
}

static void command_cpuinfo(void)
{
    uint32_t eax, ebx, ecx, edx;
    char vendor[13];

    cpuid(0, 0, &eax, &ebx, &ecx, &edx);

    for (int i = 0; i < 4; i++)
    {
        vendor[i] = (char)(ebx >> (i * 8));
        vendor[i + 4] = (char)(edx >> (i * 8));
        vendor[i + 8] = (char)(ecx >> (i * 8));
    }
    vendor[12] = '\0';

    terminal_writeline("Processor information:");
    terminal_write("  Architecture: x86_64\n");
    terminal_write("  Vendor: ");
    terminal_writeline(vendor);

    cpuid(0x80000000, 0, &eax, &ebx, &ecx, &edx);
    if (eax >= 0x80000004)
    {
        uint32_t brand[13] = {0};

        for (uint32_t leaf = 0x80000002; leaf <= 0x80000004; leaf++)
        {
            uint32_t index = (leaf - 0x80000002) * 4;
            cpuid(
                leaf,
                0,
                &brand[index],
                &brand[index + 1],
                &brand[index + 2],
                &brand[index + 3]
            );
        }

        terminal_write("  Model: ");
        const char *model = (const char *)brand;
        while (*model == ' ')
            model++;
        terminal_writeline(model);
    }
}

static void command_meminfo(void)
{
    if (!meminfo_is_available())
    {
        terminal_writeline("Memory information is unavailable.");
        return;
    }

    uint64_t usable_bytes = meminfo_get_usable_bytes();
    terminal_writeline("Physical memory:");
    terminal_write("  Usable (Multiboot2 map): ");
    print_number(usable_bytes / (1024 * 1024));
    terminal_writeline(" MiB");
    terminal_write("  Usable bytes: ");
    print_number(usable_bytes);
    terminal_writeline("");
    terminal_writeline("Free memory is not tracked yet.");
}

/* Command interpreter */

void shell_execute(const char *command)
{
    command = skip_spaces(command);

    if (*command == '\0')
        return;

    if (string_equals(command, "help"))
    {
        command_help();
    }
    else if (string_equals(command, "clear"))
    {
        terminal_clear();
    }
    else if (string_equals(command, "about"))
    {
        command_about();
    }
    else if (string_equals(command, "version"))
    {
        command_version();
    }
    else if (string_equals(command, "whoami"))
    {
        command_whoami();
    }
    else if (string_equals(command, "reboot"))
    {
        command_reboot();
    }
    else if (string_equals(command, "exit"))
    {
        command_exit();
    }
    else if (string_equals(command, "uptime"))
    {
        command_uptime();
    }
    else if (string_equals(command, "timer"))
    {
        command_timer();
    }
    else if (string_equals(command, "cpuinfo"))
    {
        command_cpuinfo();
    }
    else if (string_equals(command, "meminfo"))
    {
        command_meminfo();
    }
    else if (
        command[0] == 'e' &&
        command[1] == 'c' &&
        command[2] == 'h' &&
        command[3] == 'o' &&
        (command[4] == ' ' || command[4] == '\0')
    )
    {
        command_echo(skip_spaces(command + 4));
    }
    else
    {
        terminal_write("Unknown command: ");
        terminal_writeline(command);
        terminal_writeline("Type 'help' for commands.");
    }
}

/* Shell prompt */

static void shell_prompt(void)
{
    terminal_set_color(
        TERMINAL_COLOR_LIGHT_GREEN,
        TERMINAL_COLOR_BLACK
    );

    terminal_write("MyOS");

    terminal_set_color(
        TERMINAL_COLOR_WHITE,
        TERMINAL_COLOR_BLACK
    );

    terminal_write("> ");
}

/* Shell initialization */

void shell_initialize(void)
{
    input_buffer[0] = '\0';
}

/* Main shell loop */

void shell_run(void)
{
    while (1)
    {
        int index = 0;

        shell_prompt();

        while (1)
        {
            char character = keyboard_read_char();

            if (character == '\0')
                continue;

            if (character == '\n')
            {
                terminal_putchar('\n');
                break;
            }

            if (character == '\b')
            {
                if (index > 0)
                {
                    index--;
                    terminal_putchar('\b');
                }

                continue;
            }

            if (index < INPUT_BUFFER_SIZE - 1)
            {
                input_buffer[index++] = character;
                terminal_putchar(character);
            }
        }

        input_buffer[index] = '\0';
        shell_execute(input_buffer);
    }
}
