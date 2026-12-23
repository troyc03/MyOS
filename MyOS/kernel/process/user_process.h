#ifndef USER_PROCESS_H
#define USER_PROCESS_H

#include <stdint.h>

#include "memory/vmm.h"

typedef enum {
    USER_PROCESS_UNUSED = 0,
    USER_PROCESS_LOADING,
    USER_PROCESS_READY,
    USER_PROCESS_RUNNING,
    USER_PROCESS_SLEEPING,
    USER_PROCESS_DEAD
} user_process_state_t;

typedef struct user_process {
    uint32_t pid;
    user_process_state_t state;
    uint64_t entry_point;
    uint64_t user_stack;
    uint8_t graphical_app;
    vmm_user_address_space_t address_space;
} user_process_t;

int user_process_start_demo(void);
int user_process_start_snake(void);
int user_process_start_stopwatch(void);
int user_process_release(user_process_t *process);

#endif
