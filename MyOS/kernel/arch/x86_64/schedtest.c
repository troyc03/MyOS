#include <stdint.h>

#include "schedtest.h"
#include "scheduler.h"

#define SCHEDTEST_WORKERS 3

static volatile uint64_t worker_counters[SCHEDTEST_WORKERS];
static volatile int test_started;

static void schedtest_worker(void *argument)
{
    unsigned int index = (unsigned int)(uintptr_t)argument;
    uint64_t delay = (uint64_t)(index + 1);

    if (index >= SCHEDTEST_WORKERS)
        return;

    for (;;) {
        ++worker_counters[index];
        scheduler_sleep(delay);
    }
}

int schedtest_start(void)
{
    if (test_started)
        return 0;

    for (unsigned int i = 0; i < SCHEDTEST_WORKERS; ++i) {
        worker_counters[i] = 0;
        if (scheduler_start_task(i == 0 ? "test-fast" :
                                 i == 1 ? "test-medium" : "test-slow",
                                 schedtest_worker, (void *)(uintptr_t)i) < 0) {
            return -1;
        }
    }

    test_started = 1;
    return 1;
}

uint64_t schedtest_get_counter(unsigned int index)
{
    if (index >= SCHEDTEST_WORKERS)
        return 0;
    return worker_counters[index];
}

int schedtest_is_running(void)
{
    return test_started;
}
