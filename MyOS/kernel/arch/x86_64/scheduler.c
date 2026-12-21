#include <stdint.h>
#include <stddef.h>

#include "scheduler.h"
#include "drivers/timer.h"

#define MAX_TASKS 16
#define TASK_STACK_SIZE 16384
#define KERNEL_CS 0x08
#define KERNEL_DS 0x10
#define INITIAL_RFLAGS 0x202

struct task {
    uint32_t pid;
    task_state_t state;
    uint64_t saved_stack;
    uint64_t wake_tick;
    task_entry_t entry;
    void *argument;
    char name[16];
};

static struct task tasks[MAX_TASKS];
static uint8_t task_stacks[MAX_TASKS][TASK_STACK_SIZE] __attribute__((aligned(16)));
static size_t task_slots;
static size_t current_task;
static uint32_t next_pid;
static int scheduler_ready;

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

    /* A returned task is retired on the next timer interrupt. */
    uint64_t flags = irq_save();
    task->state = TASK_DEAD;
    irq_restore(flags);
    for (;;) __asm__ volatile ("hlt");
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
        tasks[i].name[0] = '\0';
    }

    /* Task zero represents the boot-time kernel thread running the shell. */
    tasks[0].pid = 0;
    tasks[0].state = TASK_RUNNING;
    copy_name(tasks[0].name, "kernel");
    task_slots = 1;
    current_task = 0;
    next_pid = 1;
    scheduler_ready = 1;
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
    uintptr_t top = (uintptr_t)&task_stacks[slot][TASK_STACK_SIZE];
    top &= ~(uintptr_t)0xF;
    top -= 16;
    uintptr_t *frame = (uintptr_t *)(top - 19 * sizeof(uint64_t));

    /* Fifteen saved registers, then the five-slot long-mode iretq frame. */
    for (size_t i = 0; i < 15; ++i) frame[i] = 0;
    frame[15] = (uintptr_t)task_trampoline; /* RIP */
    frame[16] = KERNEL_CS;                  /* CS */
    frame[17] = INITIAL_RFLAGS;             /* RFLAGS */
    frame[18] = top - sizeof(uint64_t);     /* initial RSP */
    frame[19] = KERNEL_DS;                  /* SS */

    task->pid = next_pid++;
    task->state = TASK_READY;
    task->saved_stack = (uint64_t)(uintptr_t)frame;
    task->wake_tick = 0;
    task->entry = entry;
    task->argument = argument;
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

    /* STI followed by HLT avoids losing the timer wake-up between the test and halt. */
    while (tasks[sleeping_slot].state == TASK_SLEEPING)
        __asm__ volatile ("sti; hlt" ::: "memory");

    irq_restore(flags);
}

uint64_t scheduler_on_timer(uint64_t saved_stack)
{
    if (!scheduler_ready) return saved_stack;

    uint64_t now = timer_get_ticks();
    for (size_t i = 0; i < task_slots; ++i) {
        if (tasks[i].state == TASK_SLEEPING && tasks[i].wake_tick <= now)
            tasks[i].state = TASK_READY;
    }

    struct task *current = &tasks[current_task];
    current->saved_stack = saved_stack;
    if (current->state == TASK_RUNNING)
        current->state = TASK_READY;

    for (size_t step = 1; step <= MAX_TASKS; ++step) {
        size_t candidate = (current_task + step) % MAX_TASKS;
        if (tasks[candidate].state == TASK_READY && tasks[candidate].saved_stack) {
            current_task = candidate;
            tasks[candidate].state = TASK_RUNNING;
            return tasks[candidate].saved_stack;
        }
    }

    current->state = TASK_RUNNING;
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
