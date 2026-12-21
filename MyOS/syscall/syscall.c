#include <stdint.h>
#include <stddef.h>

#include "syscall.h"
#include "../kernel/terminal/terminal.h"
#include "../kernel/drivers/timer.h"
#include "../kernel/memory/vmm.h"
#include "../kernel/arch/x86_64/scheduler.h"

static int initialized;

void syscall_initialize(void) { initialized = 1; }
int syscall_is_initialized(void) { return initialized; }

int64_t syscall_dispatch(uint64_t number, uint64_t arg1, uint64_t arg2,
                         uint64_t arg3, uint64_t arg4, uint64_t arg5)
{
    (void)arg3; (void)arg4; (void)arg5;
    if (!initialized) return -1;

    switch (number) {
    case SYS_WRITE: {
        const char *text = (const char *)(uintptr_t)arg1;
        size_t length = (size_t)arg2;
        if (!text || length > 65536 ||
            !vmm_user_range_valid(arg1, length)) return -1;
        for (size_t i = 0; i < length; ++i) terminal_putchar(text[i]);
        return (int64_t)length;
    }
    case SYS_GET_TICKS:
        return (int64_t)timer_get_ticks();
    case SYS_GET_UPTIME:
        return (int64_t)timer_get_uptime();
    case SYS_TERMINAL_CLEAR:
        terminal_clear();
        return 0;
    case SYS_EXIT:
        scheduler_exit_current();
        return 0;
    default:
        return -1;
    }
}
