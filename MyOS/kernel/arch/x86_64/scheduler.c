#include <stdint.h>
#include <stddef.h>

#include "scheduler.h"
#include "drivers/timer.h"
#include "gdt.h"
#include "memory/vmm.h"
#include "process/user_process.h"
#include "terminal/terminal.h"

#define MAX_TASKS 16
#define TASK_STACK_SIZE 16384
#define KERNEL_CS 0x08
#define INITIAL_RFLAGS 0x202

struct task {
    uint32_t pid;
    task_state_t state;
    uint64_t saved_stack;
    uint64_t wake_tick;
    task_entry_t entry;
    void *argument;
    uint64_t address_space;
    user_process_t *process;
    char name[16];
};

static struct task tasks[MAX_TASKS];
static uint8_t task_stacks[MAX_TASKS][TASK_STACK_SIZE] __attribute__((aligned(16)));
static size_t task_slots;
static size_t current_task;
static uint32_t next_pid;
static int scheduler_ready;
static volatile int kernel_idle_waiting;
static volatile uint64_t cpu_busy_ticks;
static volatile uint64_t cpu_total_ticks;

static inline uint64_t irq_save(void)
{
    uint64_t flags;
    __asm__ volatile ("pushfq; popq %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static inline void irq_restore(uint64_t flags)
{
    if (flags & (1ULL << 9))
        __asm__ volatile ("sti" ::: "memory");
}

static uint64_t task_stack_top(size_t slot)
{
    return ((uint64_t)(uintptr_t)&task_stacks[slot][TASK_STACK_SIZE]) & ~0xFULL;
}

static void copy_name(char dst[16], const char *src)
{
    size_t i = 0;
    if (src) {
        while (i < 15 && src[i]) { dst[i] = src[i]; ++i; }
    }
    dst[i] = '\0';
}

static void task_trampoline(void)
{
    struct task *task = &tasks[current_task];
    task_entry_t entry = task->entry;
    void *argument = task->argument;
    entry(argument);

    uint64_t flags = irq_save();
    task->state = TASK_DEAD;
    irq_restore(flags);
    for (;;) __asm__ volatile ("sti; hlt" ::: "memory");
}

void scheduler_initialize(void)
{
    uint64_t flags = irq_save();
    for (size_t i = 0; i < MAX_TASKS; ++i) {
        tasks[i].pid = 0;
        tasks[i].state = TASK_UNUSED;
        tasks[i].saved_stack = 0;
        tasks[i].wake_tick = 0;
        tasks[i].entry = 0;
        tasks[i].argument = 0;
        tasks[i].address_space = 0;
        tasks[i].process = 0;
        tasks[i].name[0] = '\0';
    }

    tasks[0].pid = 0;
    tasks[0].state = TASK_RUNNING;
    copy_name(tasks[0].name, "kernel");
    task_slots = 1;
    current_task = 0;
    next_pid = 1;
    kernel_idle_waiting = 0;
    cpu_busy_ticks = 0;
    cpu_total_ticks = 0;
    scheduler_ready = 1;
    gdt_reset_kernel_stack();
    irq_restore(flags);
}

int scheduler_start_task(const char *name, task_entry_t entry, void *argument)
{
    if (!scheduler_ready || !entry) return -1;

    uint64_t flags = irq_save();
    size_t slot;
    for (slot = 1; slot < MAX_TASKS; ++slot)
        if (tasks[slot].state == TASK_UNUSED || tasks[slot].state == TASK_DEAD)
            break;
    if (slot == MAX_TASKS) { irq_restore(flags); return -1; }

    struct task *task = &tasks[slot];
    uintptr_t stack_top = (uintptr_t)task_stack_top(slot);
    /* Long-mode IRET frames include SS:RSP even for same-privilege returns. */
    uintptr_t *frame = (uintptr_t *)(stack_top - 21 * sizeof(uint64_t));
    for (size_t i = 0; i < 15; ++i) frame[i] = 0;
    frame[15] = (uintptr_t)task_trampoline;
    frame[16] = KERNEL_CS;
    frame[17] = INITIAL_RFLAGS;
    frame[18] = stack_top - sizeof(uint64_t);
    frame[19] = GDT_KERNEL_DATA_SELECTOR;

    task->pid = next_pid++;
    task->state = TASK_READY;
    task->saved_stack = (uint64_t)(uintptr_t)frame;
    task->wake_tick = 0;
    task->entry = entry;
    task->argument = argument;
    task->address_space = 0;
    task->process = 0;
    copy_name(task->name, name);
    if (slot >= task_slots) task_slots = slot + 1;

    int pid = (int)task->pid;
    irq_restore(flags);
    return pid;
}

int scheduler_start_user_process(user_process_t *process, const char *name,
                                 uint64_t entry_point, uint64_t user_stack)
{
    if (!scheduler_ready || !process || !process->address_space.root ||
        !entry_point || user_stack < sizeof(uint64_t))
        return -1;

    uint64_t flags = irq_save();
    if (process->state != USER_PROCESS_LOADING ||
        !vmm_user_address_space_range_valid(&process->address_space,
                                            entry_point, 1, 0) ||
        !vmm_user_address_space_range_valid(&process->address_space,
                                            user_stack - sizeof(uint64_t),
                                            sizeof(uint64_t), 1)) {
        irq_restore(flags);
        return -1;
    }

    size_t slot;
    for (slot = 1; slot < MAX_TASKS; ++slot)
        if (tasks[slot].state == TASK_UNUSED || tasks[slot].state == TASK_DEAD)
            break;
    if (slot == MAX_TASKS) {
        irq_restore(flags);
        return -1;
    }

    struct task *task = &tasks[slot];
    uintptr_t stack_top = (uintptr_t)task_stack_top(slot);
    uintptr_t *frame = (uintptr_t *)(stack_top - 21 * sizeof(uint64_t));
    for (size_t i = 0; i < 15; ++i) frame[i] = 0;
    frame[15] = (uintptr_t)entry_point;
    frame[16] = GDT_USER_CODE_SELECTOR;
    frame[17] = INITIAL_RFLAGS;
    frame[18] = (uintptr_t)user_stack;
    frame[19] = GDT_USER_DATA_SELECTOR;

    task->pid = next_pid++;
    task->state = TASK_READY;
    task->saved_stack = (uint64_t)(uintptr_t)frame;
    task->wake_tick = 0;
    task->entry = 0;
    task->argument = 0;
    task->address_space = process->address_space.root;
    task->process = process;
    process->pid = task->pid;
    process->state = USER_PROCESS_READY;
    copy_name(task->name, name);
    if (slot >= task_slots) task_slots = slot + 1;

    int pid = (int)task->pid;
    irq_restore(flags);
    return pid;
}

void scheduler_sleep(uint64_t ticks)
{
    if (!scheduler_ready || ticks == 0) return;

    uint64_t flags = irq_save();
    if (!(flags & (1ULL << 9))) {
        irq_restore(flags);
        return;
    }
    size_t sleeping_slot = current_task;
    tasks[sleeping_slot].wake_tick = timer_get_ticks() + ticks;
    tasks[sleeping_slot].state = TASK_SLEEPING;
    if (tasks[sleeping_slot].process)
        tasks[sleeping_slot].process->state = USER_PROCESS_SLEEPING;
    while (tasks[sleeping_slot].state == TASK_SLEEPING)
        __asm__ volatile ("sti; hlt" ::: "memory");
    irq_restore(flags);
}

void scheduler_exit_current(void)
{
    uint64_t flags = irq_save();
    if (current_task != 0) {
        tasks[current_task].state = TASK_DEAD;
        if (tasks[current_task].process)
            tasks[current_task].process->state = USER_PROCESS_DEAD;
    }
    irq_restore(flags);
    for (;;) __asm__ volatile ("sti; hlt" ::: "memory");
}

uint64_t scheduler_on_timer(uint64_t saved_stack)
{
    if (!scheduler_ready) return saved_stack;

    /* Account for the interval that just elapsed. */
    ++cpu_total_ticks;
    if (!(current_task == 0 && kernel_idle_waiting) &&
        tasks[current_task].state != TASK_SLEEPING)
        ++cpu_busy_ticks;

    uint64_t now = timer_get_ticks();
    for (size_t i = 0; i < task_slots; ++i) {
        if (tasks[i].state == TASK_SLEEPING && tasks[i].wake_tick <= now) {
            tasks[i].state = TASK_READY;
            if (tasks[i].process)
                tasks[i].process->state = USER_PROCESS_READY;
        }
    }

    struct task *current = &tasks[current_task];
    current->saved_stack = saved_stack;
    if (current->state == TASK_RUNNING) {
        current->state = TASK_READY;
        if (current->process)
            current->process->state = USER_PROCESS_READY;
    }

    user_process_t *dead_process =
        current->state == TASK_DEAD ? current->process : 0;

    for (size_t step = 1; step <= MAX_TASKS; ++step) {
        size_t candidate = (current_task + step) % MAX_TASKS;
        if (tasks[candidate].state == TASK_READY && tasks[candidate].saved_stack) {
            current_task = candidate;
            tasks[candidate].state = TASK_RUNNING;
            if (tasks[candidate].process)
                tasks[candidate].process->state = USER_PROCESS_RUNNING;
            vmm_switch_address_space(tasks[candidate].address_space);
            if (candidate == 0) gdt_reset_kernel_stack();
            else gdt_set_kernel_stack(task_stack_top(candidate));
            if (dead_process) {
                if (!user_process_release(dead_process)) {
                    terminal_writeline("[FATAL] Could not release exited user process.");
                    for (;;)
                        __asm__ volatile ("cli; hlt" ::: "memory");
                }
                current->process = 0;
                current->address_space = 0;
            }
            return tasks[candidate].saved_stack;
        }
    }

    if (current->state == TASK_READY)
        current->state = TASK_RUNNING;
    if (current_task == 0) gdt_reset_kernel_stack();
    else gdt_set_kernel_stack(task_stack_top(current_task));
    return saved_stack;
}

size_t scheduler_get_task_count(void)
{
    return task_slots;
}

int scheduler_get_task_info(size_t index, task_info_t *info)
{
    if (!info || index >= task_slots) return 0;
    uint64_t flags = irq_save();
    info->pid = tasks[index].pid;
    info->state = tasks[index].state;
    copy_name(info->name, tasks[index].name);
    int present = tasks[index].state != TASK_UNUSED;
    irq_restore(flags);
    return present;
}

void scheduler_idle_begin(void)
{
    kernel_idle_waiting = 1;
}

void scheduler_idle_end(void)
{
    kernel_idle_waiting = 0;
}

void scheduler_get_cpu_counters(uint64_t *busy_ticks, uint64_t *total_ticks)
{
    uint64_t flags = irq_save();
    if (busy_ticks) *busy_ticks = cpu_busy_ticks;
    if (total_ticks) *total_ticks = cpu_total_ticks;
    irq_restore(flags);
}
