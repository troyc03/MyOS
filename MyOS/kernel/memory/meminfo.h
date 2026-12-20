#ifndef MEMINFO_H
#define MEMINFO_H

#include <stdint.h>

int meminfo_initialize(uint32_t multiboot_info);
int meminfo_is_available(void);
uint64_t meminfo_get_usable_bytes(void);

#endif
