#ifndef VMM_H
#define VMM_H

#include <stdint.h>
#include <stddef.h>

#define VMM_PRESENT  0x001ULL
#define VMM_WRITABLE 0x002ULL
#define VMM_USER     0x004ULL
#define VMM_WRITE_THROUGH 0x008ULL
#define VMM_CACHE_DISABLE 0x010ULL
#define VMM_GLOBAL   0x100ULL
#define VMM_NO_EXECUTE (1ULL << 63)

void vmm_initialize(void);
int vmm_map_page(uint64_t virtual_address, uint64_t physical_address, uint64_t flags);
void vmm_unmap_page(uint64_t virtual_address);
uint64_t vmm_get_physical_address(uint64_t virtual_address);
int vmm_user_range_valid(uint64_t address, size_t length);

#endif
