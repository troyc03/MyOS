#ifndef SYS_SYSCALL_H
#define SYS_SYSCALL_H

#include <stdint.h>

enum syscall_number {
    SYS_WRITE = 1,
    SYS_GET_TICKS = 2,
    SYS_GET_UPTIME = 3,
    SYS_TERMINAL_CLEAR = 4,
    SYS_EXIT = 5,
    SYS_SLEEP = 6,
    SYS_KEY_POLL = 7,
    SYS_MOUSE_GET = 8,
    SYS_FB_INFO = 9,
    SYS_FB_CLEAR = 10,
    SYS_FB_RECT = 11,
    SYS_FB_TEXT = 12
};

void syscall_initialize(void);
int syscall_is_initialized(void);
int64_t syscall_dispatch(uint64_t number, uint64_t arg1, uint64_t arg2,
                         uint64_t arg3, uint64_t arg4, uint64_t arg5);

#endif
