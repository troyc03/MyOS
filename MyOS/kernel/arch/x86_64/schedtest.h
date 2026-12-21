#ifndef SCHEDTEST_H
#define SCHEDTEST_H

#include <stdint.h>

int schedtest_start(void);
uint64_t schedtest_get_counter(unsigned int index);
int schedtest_is_running(void);

#endif
