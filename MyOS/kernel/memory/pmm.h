#ifndef PMM_H
#define PMM_H

#include <stdint.h>

/* The current boot page tables identity-map physical memory below 1 GiB. */
#define PMM_PAGE_SIZE       4096ULL
#define PMM_MANAGED_LIMIT   0x40000000ULL

int pmm_initialize(uint32_t multiboot_info);
uint64_t pmm_allocate_page(void);
void pmm_free_page(uint64_t address);
uint64_t pmm_get_total_memory(void);
uint64_t pmm_get_free_memory(void);

#endif
