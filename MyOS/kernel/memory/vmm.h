#ifndef VMM_H
#define VMM_H

#include <stdint.h>
#include <stddef.h>

#define VMM_USER_SPACE_MAX_PAGES 64
#define VMM_USER_SPACE_MAX_TABLES 20

#define VMM_PRESENT  0x001ULL
#define VMM_WRITABLE 0x002ULL
#define VMM_USER     0x004ULL
#define VMM_WRITE_THROUGH 0x008ULL
#define VMM_CACHE_DISABLE 0x010ULL
#define VMM_GLOBAL   0x100ULL
#define VMM_NO_EXECUTE (1ULL << 63)

typedef struct {
    uint64_t root;
    uint64_t user_pages[VMM_USER_SPACE_MAX_PAGES];
    size_t user_page_count;
    uint64_t table_pages[VMM_USER_SPACE_MAX_TABLES];
    size_t table_page_count;
} vmm_user_address_space_t;

void vmm_initialize(void);
int vmm_map_page(uint64_t virtual_address, uint64_t physical_address, uint64_t flags);
void vmm_unmap_page(uint64_t virtual_address);
uint64_t vmm_get_physical_address(uint64_t virtual_address);
int vmm_user_range_valid(uint64_t address, size_t length);
int vmm_user_range_writable(uint64_t address, size_t length);
int vmm_user_address_space_range_valid(const vmm_user_address_space_t *space,
                                       uint64_t address, size_t length,
                                       int writable);
int vmm_copy_from_user(void *destination, uint64_t source, size_t length);
int vmm_copy_to_user(uint64_t destination, const void *source, size_t length);
int vmm_user_address_space_create(vmm_user_address_space_t *space);
void *vmm_user_address_space_map_page(vmm_user_address_space_t *space,
                                      uint64_t virtual_address, uint64_t flags);
int vmm_user_address_space_destroy(vmm_user_address_space_t *space);
void vmm_switch_address_space(uint64_t root);

#endif
