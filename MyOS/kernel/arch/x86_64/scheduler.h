#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stddef.h>
#include <stdint.h>

struct user_process;

typedef void (*task_entry_t)(void *argument);

typedef enum {
    TASK_UNUSED = 0,
    TASK_READY,
    TASK_RUNNING,
    TASK_SLEEPING,
    TASK_DEAD
} task_state_t;

typedef struct {
    uint32_t pid;
    task_state_t state;
    char name[16];
} task_info_t;

void scheduler_initialize(void);
int scheduler_start_task(const char *name, task_entry_t entry, void *argument);
int scheduler_start_user_process(struct user_process *process, const char *name,
                                uint64_t entry_point, uint64_t user_stack);
void scheduler_sleep(uint64_t ticks);
void scheduler_exit_current(void) __attribute__((noreturn));
uint64_t scheduler_on_timer(uint64_t saved_stack);
size_t scheduler_get_task_count(void);
int scheduler_get_task_info(size_t index, task_info_t *info);

/* CPU time is measured in PIT ticks; idle ticks are excluded from busy time. */
void scheduler_idle_begin(void);
void scheduler_idle_end(void);
void scheduler_get_cpu_counters(uint64_t *busy_ticks, uint64_t *total_ticks);

#endif
