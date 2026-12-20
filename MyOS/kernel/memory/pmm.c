
#ifndef PMM_H
#define PMM_H

#include <stdint.h>

void pmm_initialize(void);

uint64_t pmm_allocate_page(void);
void pmm_free_page(uint64_t address);

uint64_t pmm_get_total_memory(void);
uint64_t pmm_get_free_memory(void);

#endif
