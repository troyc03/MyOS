#include <stdint.h>
#include <stddef.h>
#include "arch/x86_64/scheduler.h"
#include "arch/x86_64/gdt.h"
#include "memory/pmm.h"
#include "memory/vmm.h"

#define USER_CODE_BASE  0x0000000100000000ULL
#define USER_DATA_BASE  (USER_CODE_BASE + 0x1000ULL)
#define USER_STACK_BASE (USER_CODE_BASE + 0x2000ULL)
#define USER_STACK_TOP  (USER_STACK_BASE + 0x1000ULL)

static const char user_message[] = "[Ring 3] User code ran and wrote through int 0x80.\n";
static struct { uint64_t entry, stack; } user_context;
static int test_started;

static void zero_page(uint64_t physical)
{
    volatile uint64_t *p = (volatile uint64_t *)(uintptr_t)physical;
    for (size_t i = 0; i < 512; ++i) p[i] = 0;
}
static void put_u32(uint8_t *dst, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) dst[i] = (uint8_t)(value >> (i * 8));
}
static void put_u64(uint8_t *dst, uint64_t value)
{
    for (unsigned i = 0; i < 8; ++i) dst[i] = (uint8_t)(value >> (i * 8));
}
static void ring3_user_task(void *argument)
{
    (void)argument;
    user_mode_enter(user_context.entry, user_context.stack);
}

int ring3_test_start(void)
{
    if (test_started) return 0;
    uint64_t code_page = pmm_allocate_page();
    uint64_t data_page = pmm_allocate_page();
    uint64_t stack_page = pmm_allocate_page();
    if (!code_page || !data_page || !stack_page) {
        if (code_page) pmm_free_page(code_page);
        if (data_page) pmm_free_page(data_page);
        if (stack_page) pmm_free_page(stack_page);
        return -1;
    }
    zero_page(code_page); zero_page(data_page); zero_page(stack_page);
    if (!vmm_map_page(USER_CODE_BASE, code_page, VMM_USER | VMM_WRITABLE) ||
        !vmm_map_page(USER_DATA_BASE, data_page, VMM_USER | VMM_WRITABLE) ||
        !vmm_map_page(USER_STACK_BASE, stack_page, VMM_USER | VMM_WRITABLE)) {
        vmm_unmap_page(USER_CODE_BASE);
        vmm_unmap_page(USER_DATA_BASE);
        vmm_unmap_page(USER_STACK_BASE);
        pmm_free_page(code_page); pmm_free_page(data_page); pmm_free_page(stack_page);
        return -1;
    }

    uint8_t *code = (uint8_t *)(uintptr_t)code_page;
    size_t at = 0;
    code[at++] = 0xB8; put_u32(&code[at], 1); at += 4;
    code[at++] = 0x48; code[at++] = 0xBF;
    put_u64(&code[at], USER_DATA_BASE); at += 8;
    code[at++] = 0xBE; put_u32(&code[at], sizeof(user_message) - 1); at += 4;
    code[at++] = 0xCD; code[at++] = 0x80;
    code[at++] = 0xB8; put_u32(&code[at], 5); at += 4;
    code[at++] = 0x31; code[at++] = 0xFF;
    code[at++] = 0xCD; code[at++] = 0x80;
    code[at++] = 0xF4;

    uint8_t *data = (uint8_t *)(uintptr_t)data_page;
    for (size_t i = 0; i < sizeof(user_message) - 1; ++i)
        data[i] = (uint8_t)user_message[i];

    user_context.entry = USER_CODE_BASE;
    user_context.stack = USER_STACK_TOP & ~0xFULL;
    int pid = scheduler_start_task("ring3-test", ring3_user_task, 0);
    if (pid < 0) {
        vmm_unmap_page(USER_CODE_BASE); vmm_unmap_page(USER_DATA_BASE);
        vmm_unmap_page(USER_STACK_BASE);
        pmm_free_page(code_page); pmm_free_page(data_page); pmm_free_page(stack_page);
        return -1;
    }
    test_started = 1;
    return pid;
}
