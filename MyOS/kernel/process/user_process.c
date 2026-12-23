#include <stddef.h>
#include <stdint.h>

#include "user_process.h"
#include "arch/x86_64/scheduler.h"

#define MAX_USER_PROCESSES 4
#define USER_CODE_ADDRESS  0x0000008000000000ULL
#define USER_STACK_ADDRESS 0x0000008000001000ULL
#define USER_PAGE_SIZE     4096

static user_process_t processes[MAX_USER_PROCESSES];

extern const uint8_t user_demo_start[];
extern const uint8_t user_demo_end[];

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

static void copy_bytes(uint8_t *destination, const uint8_t *source, size_t length)
{
    for (size_t i = 0; i < length; ++i)
        destination[i] = source[i];
}

int user_process_start_demo(void)
{
    uint64_t flags = irq_save();
    user_process_t *process = 0;
    for (size_t i = 0; i < MAX_USER_PROCESSES; ++i) {
        if (processes[i].state == USER_PROCESS_UNUSED) {
            process = &processes[i];
            break;
        }
    }
    if (!process) {
        irq_restore(flags);
        return -1;
    }

    process->state = USER_PROCESS_LOADING;
    uintptr_t code_start = (uintptr_t)user_demo_start;
    uintptr_t code_end = (uintptr_t)user_demo_end;
    size_t code_size = code_end - code_start;
    if (code_size == 0 || code_size > USER_PAGE_SIZE ||
        !vmm_user_address_space_create(&process->address_space)) {
        process->state = USER_PROCESS_UNUSED;
        irq_restore(flags);
        return -1;
    }

    uint8_t *code_page = (uint8_t *)vmm_user_address_space_map_page(
        &process->address_space, USER_CODE_ADDRESS, VMM_PRESENT | VMM_USER);
    uint8_t *stack_page = (uint8_t *)vmm_user_address_space_map_page(
        &process->address_space, USER_STACK_ADDRESS,
        VMM_PRESENT | VMM_WRITABLE | VMM_USER | VMM_NO_EXECUTE);
    if (!code_page || !stack_page) {
        vmm_user_address_space_destroy(&process->address_space);
        process->state = USER_PROCESS_UNUSED;
        irq_restore(flags);
        return -1;
    }

    copy_bytes(code_page, user_demo_start, code_size);
    process->entry_point = USER_CODE_ADDRESS;
    process->user_stack = USER_STACK_ADDRESS + USER_PAGE_SIZE - sizeof(uint64_t);
    int pid = scheduler_start_user_process(process, "ring3-demo",
                                           process->entry_point,
                                           process->user_stack);
    if (pid < 0) {
        vmm_user_address_space_destroy(&process->address_space);
        process->state = USER_PROCESS_UNUSED;
        process->entry_point = 0;
        process->user_stack = 0;
        irq_restore(flags);
        return -1;
    }

    irq_restore(flags);
    return pid;
}

int user_process_release(user_process_t *process)
{
    if (!process || process->state != USER_PROCESS_DEAD)
        return 0;
    if (!vmm_user_address_space_destroy(&process->address_space))
        return 0;

    process->pid = 0;
    process->state = USER_PROCESS_UNUSED;
    process->entry_point = 0;
    process->user_stack = 0;
    return 1;
}
