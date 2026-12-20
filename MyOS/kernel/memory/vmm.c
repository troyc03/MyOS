
#ifndef VMM_H
#define VMM_H

#include <stdint.h>

void vmm_initialize(void);

int vmm_map_page(
    uint64_t virtual_address,
    uint64_t physical_address,
    uint64_t flags
);

void vmm_unmap_page(uint64_t virtual_address);

#endif
