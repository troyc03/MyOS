
#include <stdint.h>

#include "shell.h"
#include "terminal/terminal.h"

#include "drivers/keyboard.h"
#include "drivers/mouse.h"
#include "drivers/timer.h"
#include "graphics/framebuffer.h"
#include "graphics/apps.h"
#include "fs/vfs.h"

#include "memory/meminfo.h"
#include "memory/pmm.h"
#include "memory/vmm.h"
#include "arch/x86_64/scheduler.h"
#include "arch/x86_64/schedtest.h"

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

static int parse_task_pid(const char *text, uint32_t *pid)
{
    uint32_t value = 0;
    if (!text || !*text || !pid)
        return 0;

    while (*text)
    {
        if (*text < '0' || *text > '9')
            return 0;

        uint32_t digit = (uint32_t)(*text - '0');
        if (value > (UINT32_MAX - digit) / 10)
            return 0;

        value = value * 10 + digit;
        text++;
    }

    if (value == 0)
        return 0;

    *pid = value;
    return 1;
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

/* Mouse input */

static void shell_check_mouse_scroll(void)
{
    static int32_t previous_scroll = 0;

    mouse_state_t state;
    mouse_get_state(&state);

    if (state.scroll == previous_scroll)
        return;

    int64_t wheel_delta = (int64_t)state.scroll - previous_scroll;
    terminal_scroll_view(-wheel_delta * 3);

    previous_scroll = state.scroll;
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
    terminal_writeline("  pmm      - Show physical page allocator statistics");
    terminal_writeline("  pmmtest  - Test physical page allocation and freeing");
    terminal_writeline("  vmmtest  - Test virtual page mapping and translation");
    terminal_writeline("  threads  - List kernel tasks");
    terminal_writeline("  threadkill <pid> - Destroy an inactive kernel thread");
    terminal_writeline("  schedtest - Start three scheduler test workers");
    terminal_writeline("  schedreport - Show scheduler worker counters");
    terminal_writeline("  sysinfo  - Display a detailed system summary");
    terminal_writeline("  neofetch - Display MyOS system information and logo");
    terminal_writeline("  snake    - Open the Snake game window");
    terminal_writeline("  stopwatch - Open the stopwatch window");
    terminal_writeline("  dashboard - Open the live system dashboard");
    terminal_writeline("  files    - Open the graphical file manager");
    terminal_writeline("  windows  - List graphical application windows");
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
    terminal_writeline("MyOS version 0.5");
}

static void command_whoami(void)
{
    terminal_writeline("MyOS");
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

        for (uint32_t leaf = 0x80000002;
             leaf <= 0x80000004;
             leaf++)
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

static void print_two_digits(uint64_t value)
{
    terminal_putchar((char)('0' + (value / 10) % 10));
    terminal_putchar((char)('0' + value % 10));
}

static void print_formatted_uptime(void)
{
    uint64_t total = timer_get_uptime();
    uint64_t hours = total / 3600;
    uint64_t minutes = (total / 60) % 60;
    uint64_t seconds = total % 60;

    print_number(hours);
    terminal_putchar(':');
    print_two_digits(minutes);
    terminal_putchar(':');
    print_two_digits(seconds);
}

static void get_cpu_vendor(char vendor[13])
{
    uint32_t eax, ebx, ecx, edx;
    cpuid(0, 0, &eax, &ebx, &ecx, &edx);

    for (int i = 0; i < 4; i++)
    {
        vendor[i] = (char)(ebx >> (i * 8));
        vendor[i + 4] = (char)(edx >> (i * 8));
        vendor[i + 8] = (char)(ecx >> (i * 8));
    }
    vendor[12] = '\0';
}

static void command_sysinfo(void)
{
    char vendor[13];
    get_cpu_vendor(vendor);

    terminal_set_color(TERMINAL_COLOR_LIGHT_CYAN, TERMINAL_COLOR_BLACK);
    terminal_writeline("========================================");
    terminal_writeline("             MyOS System Info           ");
    terminal_writeline("========================================");
    terminal_set_color(TERMINAL_COLOR_LIGHT_GREY, TERMINAL_COLOR_BLACK);

    terminal_write("Operating System : MyOS\n");
    terminal_write("Version          : 0.5\n");
    terminal_write("Architecture     : x86_64\n");
    terminal_write("Boot Protocol    : Multiboot2\n");
    terminal_write("Bootloader       : GRUB 2\n");
    terminal_write("CPU Vendor       : ");
    terminal_writeline(vendor);

    terminal_write("Uptime           : ");
    print_formatted_uptime();
    terminal_putchar('\n');
    terminal_write("Timer Ticks      : ");
    print_number(timer_get_ticks());
    terminal_putchar('\n');
    terminal_write("Timer Frequency  : ");
    print_number(TIMER_FREQUENCY);
    terminal_writeline(" Hz");

    terminal_writeline("");
    terminal_set_color(TERMINAL_COLOR_LIGHT_CYAN, TERMINAL_COLOR_BLACK);
    terminal_writeline("Memory");
    terminal_writeline("----------------------------------------");
    terminal_set_color(TERMINAL_COLOR_LIGHT_GREY, TERMINAL_COLOR_BLACK);

    if (meminfo_is_available())
    {
        uint64_t bytes = meminfo_get_usable_bytes();
        terminal_write("Usable Physical  : ");
        print_number(bytes / (1024 * 1024));
        terminal_writeline(" MiB");
        terminal_write("Usable Bytes     : ");
        print_number(bytes);
        terminal_putchar('\n');
    }
    else
    {
        terminal_writeline("Memory Map       : Unavailable");
    }

    if (pmm_get_total_memory() != 0)
    {
        terminal_write("PMM Free Memory  : ");
        print_number(pmm_get_free_memory() / (1024 * 1024));
        terminal_writeline(" MiB");
    }
    else
    {
        terminal_writeline("PMM Free Memory  : Unavailable");
    }
    terminal_writeline("");
    terminal_set_color(TERMINAL_COLOR_LIGHT_CYAN, TERMINAL_COLOR_BLACK);
    terminal_writeline("Devices");
    terminal_writeline("----------------------------------------");
    terminal_set_color(TERMINAL_COLOR_LIGHT_GREY, TERMINAL_COLOR_BLACK);
    terminal_writeline("Keyboard         : PS/2 driver");
    terminal_writeline("Mouse            : PS/2 driver (if detected)");
    terminal_writeline("Timer            : Programmable Interval Timer");
    terminal_writeline("Display          : VGA text mode");

    terminal_set_color(TERMINAL_COLOR_LIGHT_CYAN, TERMINAL_COLOR_BLACK);
    terminal_writeline("========================================");
    terminal_set_color(TERMINAL_COLOR_LIGHT_GREY, TERMINAL_COLOR_BLACK);
}

static void command_neofetch(void)
{
    char vendor[13];
    get_cpu_vendor(vendor);

    /* Keep the logo to printable ASCII characters supported by VGA text mode. */
    terminal_set_color(TERMINAL_COLOR_LIGHT_CYAN, TERMINAL_COLOR_BLACK);
    terminal_writeline("\n");
    terminal_writeline("==========================");
    terminal_writeline(" M   M  Y   Y  OOOO  SSSS       MyOS");
    terminal_writeline(" MM MM   Y Y  O    O S          ------------------------");
    terminal_writeline(" M M M    Y   O    O  SSS       OS: MyOS v0.5");
    terminal_writeline(" M   M    Y   O    O     S      Host: x86_64 PC");
    terminal_writeline(" M   M    Y   O    O     S      Kernel: MyOS-v2.0.2.6-generic");
    terminal_writeline(" M   M    Y    OOOO  SSSS       Boot: GRUB 2 / Multiboot2");
    terminal_writeline("==========================");
    terminal_writeline("\n");
    terminal_set_color(TERMINAL_COLOR_LIGHT_GREY, TERMINAL_COLOR_BLACK);
    terminal_write("                               CPU: ");
    terminal_writeline(vendor);
    terminal_write("                               Uptime: ");
    print_formatted_uptime();
    terminal_putchar('\n');

    terminal_write("                               Memory: ");
    if (meminfo_is_available())
    {
        print_number(meminfo_get_usable_bytes() / (1024 * 1024));
        terminal_writeline(" MiB usable");
    }
    else
    {
        terminal_writeline("Unavailable");
    }

    terminal_write("                               Timer: ");
    print_number(TIMER_FREQUENCY);
    terminal_writeline(" Hz PIT");
    terminal_writeline("                               Shell: MyOS-bash 0.5.0");
    terminal_writeline("                               Display: VGA text mode");
}

static void command_pmm(void)
{
    uint64_t total = pmm_get_total_memory();
    uint64_t free_bytes = pmm_get_free_memory();
    if (total == 0) {
        terminal_writeline("Physical Memory Manager is unavailable.");
        return;
    }

    terminal_writeline("Physical Memory Manager:");
    terminal_write("  Managed usable: ");
    print_number(total / (1024 * 1024));
    terminal_writeline(" MiB");
    terminal_write("  Free pages:     ");
    print_number(free_bytes / 4096);
    terminal_putchar('\n');
    terminal_write("  Free memory:    ");
    print_number(free_bytes / (1024 * 1024));
    terminal_writeline(" MiB");
}

static void command_pmmtest(void)
{
    enum { TEST_PAGES = 4 };
    uint64_t pages[TEST_PAGES] = {0};
    uint64_t before = pmm_get_free_memory();
    uint64_t flags;
    int passed = 1;

    if (before == 0) {
        terminal_writeline("PMM test: allocator unavailable.");
        return;
    }

    /* Keep this short test atomic against the timer-driven scheduler. */
    __asm__ volatile ("pushfq; popq %0; cli" : "=r"(flags) : : "memory");

    for (unsigned int i = 0; i < TEST_PAGES; ++i) {
        pages[i] = pmm_allocate_page();
        if (!pages[i] || (pages[i] & 0xFFFULL)) {
            passed = 0;
            break;
        }
        for (unsigned int j = 0; j < i; ++j) {
            if (pages[i] == pages[j])
                passed = 0;
        }
    }

    if (passed) {
        for (unsigned int i = 0; i < TEST_PAGES; ++i) {
            volatile uint64_t *words = (volatile uint64_t *)(uintptr_t)pages[i];
            for (unsigned int j = 0; j < 512; ++j)
                words[j] = 0x4D594F53504D4D00ULL ^
                           ((uint64_t)i << 32) ^ (uint64_t)j;
        }

        for (unsigned int i = 0; i < TEST_PAGES; ++i) {
            volatile uint64_t *words = (volatile uint64_t *)(uintptr_t)pages[i];
            for (unsigned int j = 0; j < 512; ++j) {
                uint64_t expected = 0x4D594F53504D4D00ULL ^
                                    ((uint64_t)i << 32) ^ (uint64_t)j;
                if (words[j] != expected)
                    passed = 0;
            }
        }
    }

    for (unsigned int i = 0; i < TEST_PAGES; ++i) {
        if (pages[i])
            pmm_free_page(pages[i]);
    }

    /* Invalid and duplicate frees must not change the free-page count. */
    uint64_t after_free = pmm_get_free_memory();
    pmm_free_page(1); /* Unaligned address. */
    pmm_free_page(0); /* Reserved low memory. */
    pmm_free_page(PMM_MANAGED_LIMIT); /* Outside the managed range. */
    if (pages[0])
        pmm_free_page(pages[0]); /* Duplicate free. */

    uint64_t after_invalid = pmm_get_free_memory();
    if (after_free != before || after_invalid != after_free)
        passed = 0;

    if (flags & (1ULL << 9))
        __asm__ volatile ("sti" ::: "memory");

    if (passed)
        terminal_writeline("PMM TEST: PASS (allocate, align, isolate, read/write, free, reject invalid frees).");
    else
        terminal_writeline("PMM TEST: FAIL (see allocator state and rerun after reboot).");
}
 
static void command_vmmtest(void)
{
    enum { REPEAT = 32 };
    const uint64_t test_virtual = 0x0000000100000000ULL;
    uint64_t pages[REPEAT] = {0};
    uint64_t free_before = pmm_get_free_memory();
    uint64_t flags;
    int passed = 1;

    /* Prevent timer-driven task switches while shared page tables are edited. */
    __asm__ volatile ("pushfq; popq %0; cli" : "=r"(flags) : : "memory");

    for (unsigned int i = 0; i < REPEAT; ++i) {
        pages[i] = pmm_allocate_page();
        if (!pages[i] ||
            !vmm_map_page(test_virtual + (uint64_t)i * PMM_PAGE_SIZE,
                          pages[i], VMM_PRESENT | VMM_WRITABLE | VMM_USER)) {
            passed = 0;
            break;
        }
        volatile uint64_t *word =
            (volatile uint64_t *)(uintptr_t)(test_virtual + (uint64_t)i * PMM_PAGE_SIZE);
        *word = 0x564D4D5245430000ULL | i;
        if (*word != (0x564D4D5245430000ULL | i))
            passed = 0;
        if (vmm_get_physical_address(test_virtual + (uint64_t)i * PMM_PAGE_SIZE) != pages[i])
            passed = 0;
    }

    for (unsigned int i = 0; i < REPEAT; ++i) {
        if (pages[i]) {
            vmm_unmap_page(test_virtual + (uint64_t)i * PMM_PAGE_SIZE);
            if (vmm_get_physical_address(test_virtual + (uint64_t)i * PMM_PAGE_SIZE) != 0)
                passed = 0;
            pmm_free_page(pages[i]);
        }
    }

    /* Repeat the whole sequence to expose leaks across reuse cycles. */
    for (unsigned int cycle = 0; cycle < 8 && passed; ++cycle) {
        uint64_t backing = pmm_allocate_page();
        if (!backing) { passed = 0; break; }
        uint64_t address = test_virtual + 0x200000ULL;
        if (!vmm_map_page(address, backing, VMM_PRESENT | VMM_WRITABLE)) {
            pmm_free_page(backing);
            passed = 0;
            break;
        }
        vmm_unmap_page(address);
        if (vmm_get_physical_address(address) != 0)
            passed = 0;
        pmm_free_page(backing);
        if (pmm_get_free_memory() != free_before)
            passed = 0;
    }

    if (pmm_get_free_memory() != free_before)
        passed = 0;

    if (flags & (1ULL << 9))
        __asm__ volatile ("sti" ::: "memory");

    if (passed)
        terminal_writeline("VMM TEST: PASS (mapping, translation, access, unmap, 32-page batch, 8 reuse cycles, page-table reclamation).");
    else
        terminal_writeline("VMM TEST: FAIL (reboot before rerunning; inspect PMM free-page count).");
}

static void command_threads(void)
{
    size_t count = scheduler_get_task_count();
    terminal_writeline("PID    STATE      NAME");

    for (size_t i = 0; i < count; ++i)
    {
        task_info_t info;
        if (!scheduler_get_task_info(i, &info))
            continue;

        print_number(info.pid);
        terminal_write("      ");
        if (info.state == TASK_RUNNING) terminal_write("RUNNING    ");
        else if (info.state == TASK_READY) terminal_write("READY      ");
        else if (info.state == TASK_SLEEPING) terminal_write("SLEEPING   ");
        else if (info.state == TASK_DEAD) terminal_write("DEAD       ");
        else terminal_write("UNUSED     ");
        terminal_writeline(info.name);
    }
}

static void command_threadkill(const char *arguments)
{
    uint32_t pid;
    if (!parse_task_pid(skip_spaces(arguments), &pid))
    {
        terminal_writeline("Usage: threadkill <pid>");
        return;
    }

    if (scheduler_destroy_task(pid))
        terminal_writeline("Kernel thread destroyed.");
    else
        terminal_writeline("Thread not found or currently running.");
}

static void command_schedtest(void)
{
    int result = schedtest_start();
    if (result > 0)
        terminal_writeline("Started three scheduler test workers.");
    else if (result == 0)
        terminal_writeline("Scheduler test workers are already running.");
    else
        terminal_writeline("Could not start all test workers; task slots may be full.");
}

static void command_schedreport(void)
{
    if (!schedtest_is_running()) {
        terminal_writeline("Run 'schedtest' first.");
        return;
    }

    terminal_writeline("Scheduler worker iterations:");
    terminal_write("  test-fast:   ");
    print_number(schedtest_get_counter(0));
    terminal_putchar('\n');
    terminal_write("  test-medium: ");
    print_number(schedtest_get_counter(1));
    terminal_putchar('\n');
    terminal_write("  test-slow:   ");
    print_number(schedtest_get_counter(2));
    terminal_putchar('\n');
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

    if (pmm_get_total_memory() != 0) {
        terminal_write("  PMM free memory: ");
        print_number(pmm_get_free_memory() / (1024 * 1024));
        terminal_writeline(" MiB");
    } else {
        terminal_writeline("  PMM free memory: unavailable");
    }
}

/* Command interpreter */

void shell_execute(const char *command)
{
    command = skip_spaces(command);

    if (*command == '\0')
        return;

    if (string_equals(command, "help"))
        command_help();

    else if (string_equals(command, "clear"))
        terminal_clear();

    else if (string_equals(command, "about"))
        command_about();

    else if (string_equals(command, "version"))
        command_version();

    else if (string_equals(command, "whoami"))
        command_whoami();

    else if (string_equals(command, "reboot"))
        command_reboot();

    else if (string_equals(command, "exit"))
        command_exit();

    else if (string_equals(command, "uptime"))
        command_uptime();

    else if (string_equals(command, "timer"))
        command_timer();

    else if (string_equals(command, "cpuinfo"))
        command_cpuinfo();

    else if (string_equals(command, "meminfo"))
        command_meminfo();

    else if (string_equals(command, "threads"))
        command_threads();

    else if (command[0] == 't' && command[1] == 'h' &&
             command[2] == 'r' && command[3] == 'e' &&
             command[4] == 'a' && command[5] == 'd' &&
             command[6] == 'k' && command[7] == 'i' &&
             command[8] == 'l' && command[9] == 'l' &&
             (command[10] == ' ' || command[10] == '\0'))
        command_threadkill(command + 10);

    else if (string_equals(command, "schedtest"))
        command_schedtest();

    else if (string_equals(command, "schedreport"))
        command_schedreport();

    else if (string_equals(command, "pmm"))
        command_pmm();

    else if (string_equals(command, "pmmtest"))
        command_pmmtest();

    else if (string_equals(command, "vmmtest"))
        command_vmmtest();

    else if (string_equals(command, "sysinfo"))
        command_sysinfo();

    else if (string_equals(command, "neofetch"))
        command_neofetch();

    else if (string_equals(command, "snake"))
    {
        if (!framebuffer_is_available())
            terminal_writeline("Snake requires a framebuffer. Check GRUB gfxpayload settings.");
        else
            apps_launch_snake();
    }

    else if (string_equals(command, "stopwatch"))
    {
        if (!framebuffer_is_available())
            terminal_writeline("Stopwatch requires a framebuffer. Check GRUB gfxpayload settings.");
        else
            apps_launch_stopwatch();
    }

    else if (string_equals(command, "dashboard") || string_equals(command, "cpugraph"))
    {
        if (!framebuffer_is_available())
            terminal_writeline("Dashboard requires a framebuffer.");
        else
            apps_launch_dashboard();
    }

    else if (string_equals(command, "files") || string_equals(command, "fileman"))
    {
        if (!framebuffer_is_available())
            terminal_writeline("File manager requires a framebuffer.");
        else
            apps_launch_file_manager();
    }

    else if (string_equals(command, "windows"))
    {
        terminal_write("Open graphical window: ");
        terminal_writeline(apps_window_name());
    }

    else if (string_equals(command, "close"))
        terminal_writeline("Close the active application with ESC or its red X button.");

    else if (command[0] == 'e' && command[1] == 'c' &&
             command[2] == 'h' && command[3] == 'o' &&
             (command[4] == ' ' || command[4] == '\0'))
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

static void shell_wait_for_event(void)
{
    __asm__ volatile ("cli" ::: "memory");

    if (!keyboard_has_input()) {
        scheduler_idle_begin();
        __asm__ volatile ("sti; hlt" ::: "memory");
        scheduler_idle_end();
    }
    else
        __asm__ volatile ("sti" ::: "memory");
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
            /* Check the mouse before processing keyboard input. */
            shell_check_mouse_scroll();

            /* Sleep until an interrupt arrives when no key is queued. */
            if (!keyboard_has_input())
            {
                shell_wait_for_event();
                continue;
            }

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
