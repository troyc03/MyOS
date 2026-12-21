#ifndef SYSCALL_H
#define SYSCALL_H

#include <stdint.h>

/* Initial kernel-internal syscall ABI. This is not yet a user-mode ABI. */
enum syscall_number {
    SYS_WRITE = 1,
    SYS_GET_TICKS = 2,
    SYS_GET_UPTIME = 3,
    SYS_TERMINAL_CLEAR = 4
};

void syscall_initialize(void);
int syscall_is_initialized(void);
int64_t syscall_dispatch(uint64_t number, uint64_t arg1, uint64_t arg2,
                         uint64_t arg3, uint64_t arg4, uint64_t arg5,
                         uint64_t arg6);

#endif
