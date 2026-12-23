#include <stdint.h>
#include <stddef.h>

#include "vmm.h"
#include "pmm.h"

#define PAGE_MASK 0x000FFFFFFFFFF000ULL
#define ENTRY_PRESENT 0x001ULL
#define ENTRY_WRITE 0x002ULL
#define ENTRY_USER 0x004ULL
#define ENTRY_HUGE 0x080ULL
#define ENTRY_NX (1ULL << 63)

extern int copy_from_user_asm(void *destination, const void *source, size_t length);
extern int copy_to_user_asm(void *destination, const void *source, size_t length);

static int vmm_ready;
static int nx_enabled;
static uint64_t kernel_root;

/* Only page-table pages allocated by this VMM may be reclaimed. Boot tables
 * live inside the kernel image and are deliberately never entered here. */
#define VMM_OWNED_TABLE_LIMIT 1024
static uint64_t owned_table_pages[VMM_OWNED_TABLE_LIMIT];
static size_t owned_table_count;

static int owns_table_page(uint64_t address)
{
    for (size_t i = 0; i < owned_table_count; ++i)
        if (owned_table_pages[i] == address) return 1;
    return 0;
}

static uint64_t allocate_table_page(void)
{
    if (owned_table_count >= VMM_OWNED_TABLE_LIMIT) return 0;
    uint64_t page = pmm_allocate_page();
    if (!page) return 0;
    owned_table_pages[owned_table_count++] = page;
    return page;
}

static void release_table_page(uint64_t address)
{
    for (size_t i = 0; i < owned_table_count; ++i) {
        if (owned_table_pages[i] == address) {
            owned_table_pages[i] = owned_table_pages[--owned_table_count];
            pmm_free_page(address);
            return;
        }
    }
}

static int table_is_empty(const uint64_t *table)
{
    for (size_t i = 0; i < 512; ++i)
        if (table[i] & ENTRY_PRESENT) return 0;
    return 1;
}

static inline uint64_t read_cr3(void)
{
    uint64_t value;
    __asm__ volatile ("mov %%cr3, %0" : "=r"(value));
    return value;
}

static inline void write_cr3(uint64_t value)
{
    __asm__ volatile ("mov %0, %%cr3" : : "r"(value) : "memory");
}

static inline uint64_t irq_save(void)
{
    uint64_t flags;
    __asm__ volatile ("pushfq; popq %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static inline void irq_restore(uint64_t flags)
{
    if (flags & (1ULL << 9))
        __asm__ volatile ("sti" ::: "memory");
}

static inline void invalidate(uint64_t address)
{
    __asm__ volatile ("invlpg (%0)" : : "r"((uintptr_t)address) : "memory");
}

static void zero_page(uint64_t address)
{
    volatile uint64_t *p = (volatile uint64_t *)(uintptr_t)address;
    for (size_t i = 0; i < 512; ++i) p[i] = 0;
}

static uint64_t *table_from_entry(uint64_t entry)
{
    return (uint64_t *)(uintptr_t)(entry & PAGE_MASK);
}

static int is_canonical(uint64_t address)
{
    uint64_t upper = address >> 48;
    return ((address & (1ULL << 47)) == 0) ? (upper == 0) : (upper == 0xFFFF);
}

/* Convert an existing 2 MiB identity-map leaf into a 4 KiB page table. */
static int split_large_page(uint64_t *directory, unsigned index)
{
    uint64_t old = directory[index];
    if (!(old & ENTRY_HUGE)) return 1;
    uint64_t table_phys = allocate_table_page();
    if (!table_phys) return 0;
    zero_page(table_phys);
    uint64_t base = old & 0x000FFFFFFFE00000ULL;
    uint64_t leaf_flags = old & (0xFFFULL | ENTRY_NX);
    leaf_flags &= ~ENTRY_HUGE;
    uint64_t *pt = (uint64_t *)(uintptr_t)table_phys;
    for (unsigned i = 0; i < 512; ++i)
        pt[i] = (base + (uint64_t)i * 4096ULL) | leaf_flags | ENTRY_PRESENT;
    directory[index] = table_phys | ENTRY_PRESENT | ENTRY_WRITE | (old & ENTRY_USER);
    return 1;
}

void vmm_initialize(void)
{
    uint32_t low, high;
    __asm__ volatile ("rdmsr" : "=a"(low), "=d"(high) : "c"(0xC0000080));
    nx_enabled = (low & (1U << 11)) != 0;
    owned_table_count = 0;
    kernel_root = read_cr3() & PAGE_MASK;
    vmm_ready = kernel_root != 0;
}

int vmm_map_page(uint64_t virtual_address, uint64_t physical_address, uint64_t flags)
{
    if (!vmm_ready || !is_canonical(virtual_address) ||
        (virtual_address & 0xFFF) || (physical_address & 0xFFF)) return 0;
    if (physical_address >= PMM_MANAGED_LIMIT) return 0;
    if ((flags & VMM_NO_EXECUTE) && !nx_enabled) return 0;

    uint64_t *pml4 = (uint64_t *)(uintptr_t)(read_cr3() & PAGE_MASK);
    unsigned i4 = (unsigned)((virtual_address >> 39) & 0x1FF);
    unsigned i3 = (unsigned)((virtual_address >> 30) & 0x1FF);
    unsigned i2 = (unsigned)((virtual_address >> 21) & 0x1FF);
    unsigned i1 = (unsigned)((virtual_address >> 12) & 0x1FF);
    uint64_t *tables[3];
    uint64_t *parent = pml4;
    unsigned indices[3] = { i4, i3, i2 };

    for (unsigned level = 0; level < 3; ++level) {
        unsigned index = indices[level];
        if (!(parent[index] & ENTRY_PRESENT)) {
            uint64_t page = allocate_table_page();
            if (!page) return 0;
            zero_page(page);
            parent[index] = page | ENTRY_PRESENT | ENTRY_WRITE | (flags & VMM_USER);
        } else if (level == 2 && (parent[index] & ENTRY_HUGE)) {
            if (!split_large_page(parent, index)) return 0;
        }
        if (flags & VMM_USER) parent[index] |= ENTRY_USER;
        tables[level] = table_from_entry(parent[index]);
        parent = tables[level];
    }

    uint64_t *pt = tables[2];
    if (pt[i1] & ENTRY_PRESENT) return 0;
    pt[i1] = (physical_address & PAGE_MASK) |
             (flags & (0xFFFULL | ENTRY_NX)) | ENTRY_PRESENT;
    invalidate(virtual_address);
    return 1;
}

void vmm_unmap_page(uint64_t virtual_address)
{
    if (!vmm_ready || !is_canonical(virtual_address) ||
        (virtual_address & 0xFFFULL)) return;

    uint64_t *tables[4];
    uint64_t *parents[3];
    uint64_t entries[3];
    unsigned indices[4] = {
        (unsigned)((virtual_address >> 39) & 0x1FF),
        (unsigned)((virtual_address >> 30) & 0x1FF),
        (unsigned)((virtual_address >> 21) & 0x1FF),
        (unsigned)((virtual_address >> 12) & 0x1FF)
    };

    tables[0] = (uint64_t *)(uintptr_t)(read_cr3() & PAGE_MASK);
    for (unsigned level = 0; level < 3; ++level) {
        parents[level] = tables[level];
        entries[level] = parents[level][indices[level]];
        if (!(entries[level] & ENTRY_PRESENT)) return;
        if (level == 2 && (entries[level] & ENTRY_HUGE)) {
            if (!split_large_page(parents[level], indices[level])) return;
            entries[level] = parents[level][indices[level]];
        }
        tables[level + 1] = table_from_entry(entries[level]);
    }

    uint64_t *pt = tables[3];
    if (!(pt[indices[3]] & ENTRY_PRESENT)) return;
    pt[indices[3]] = 0;
    invalidate(virtual_address);

    /* Walk upward, reclaiming only empty tables owned by this VMM. The
     * boot-time PML4/PDPT/PD structures are not in the ownership registry. */
    for (int level = 2; level >= 0; --level) {
        uint64_t child_phys = entries[level] & PAGE_MASK;
        uint64_t *child = tables[level + 1];
        if (!owns_table_page(child_phys) || !table_is_empty(child))
            break;
        parents[level][indices[level]] = 0;
        release_table_page(child_phys);
    }
}

uint64_t vmm_get_physical_address(uint64_t virtual_address)
{
    if (!vmm_ready || !is_canonical(virtual_address)) return 0;
    uint64_t *table = (uint64_t *)(uintptr_t)(read_cr3() & PAGE_MASK);
    unsigned indices[4] = {
        (unsigned)((virtual_address >> 39) & 0x1FF),
        (unsigned)((virtual_address >> 30) & 0x1FF),
        (unsigned)((virtual_address >> 21) & 0x1FF),
        (unsigned)((virtual_address >> 12) & 0x1FF)
    };
    for (unsigned level = 0; level < 3; ++level) {
        uint64_t entry = table[indices[level]];
        if (!(entry & ENTRY_PRESENT)) return 0;
        if (level == 2 && (entry & ENTRY_HUGE))
            return (entry & 0x000FFFFFFFE00000ULL) + (virtual_address & 0x1FFFFFULL);
        table = table_from_entry(entry);
    }
    uint64_t leaf = table[indices[3]];
    if (!(leaf & ENTRY_PRESENT)) return 0;
    return (leaf & PAGE_MASK) | (virtual_address & 0xFFFULL);
}

static int user_range_valid_in_root(uint64_t root, uint64_t address,
                                    size_t length, int writable)
{
    if (length == 0) return 1;
    if (!vmm_ready || !root || !is_canonical(address) ||
        length - 1 > UINT64_MAX - address) return 0;
    uint64_t end = address + (uint64_t)length - 1;
    if (!is_canonical(end)) return 0;

    uint64_t *pml4 = (uint64_t *)(uintptr_t)(root & PAGE_MASK);
    uint64_t page = address & ~0xFFFULL;
    uint64_t last = end & ~0xFFFULL;
    for (;;) {
        unsigned i4 = (unsigned)((page >> 39) & 0x1FF);
        unsigned i3 = (unsigned)((page >> 30) & 0x1FF);
        unsigned i2 = (unsigned)((page >> 21) & 0x1FF);
        unsigned i1 = (unsigned)((page >> 12) & 0x1FF);
        uint64_t e4 = pml4[i4];
        if (!(e4 & ENTRY_PRESENT) || !(e4 & ENTRY_USER) ||
            (writable && !(e4 & ENTRY_WRITE))) return 0;
        uint64_t e3 = table_from_entry(e4)[i3];
        if (!(e3 & ENTRY_PRESENT) || !(e3 & ENTRY_USER) ||
            (writable && !(e3 & ENTRY_WRITE))) return 0;
        if (e3 & ENTRY_HUGE) return 0;
        uint64_t e2 = table_from_entry(e3)[i2];
        if (!(e2 & ENTRY_PRESENT) || !(e2 & ENTRY_USER) ||
            (writable && !(e2 & ENTRY_WRITE))) return 0;
        if (e2 & ENTRY_HUGE) return 0;
        uint64_t e1 = table_from_entry(e2)[i1];
        if (!(e1 & ENTRY_PRESENT) || !(e1 & ENTRY_USER) ||
            (writable && !(e1 & ENTRY_WRITE))) return 0;
        if (page == last) break;
        page += 0x1000ULL;
    }
    return 1;
}

/* Validate that every page in a range is present and user-accessible. */
int vmm_user_range_valid(uint64_t address, size_t length)
{
    return user_range_valid_in_root(read_cr3() & PAGE_MASK, address, length, 0);
}

int vmm_user_range_writable(uint64_t address, size_t length)
{
    return user_range_valid_in_root(read_cr3() & PAGE_MASK, address, length, 1);
}

int vmm_user_address_space_range_valid(const vmm_user_address_space_t *space,
                                       uint64_t address, size_t length,
                                       int writable)
{
    if (!space)
        return 0;
    return user_range_valid_in_root(space->root, address, length, writable);
}

int vmm_copy_from_user(void *destination, uint64_t source, size_t length)
{
    if (length == 0) return 1;
    if (!destination) return 0;

    uint64_t flags = irq_save();
    if (!vmm_user_range_valid(source, length)) {
        irq_restore(flags);
        return 0;
    }

    int copied = copy_from_user_asm(destination,
                                    (const void *)(uintptr_t)source, length);
    irq_restore(flags);
    return copied;
}

int vmm_copy_to_user(uint64_t destination, const void *source, size_t length)
{
    if (length == 0) return 1;
    if (!source) return 0;

    uint64_t flags = irq_save();
    if (!vmm_user_range_writable(destination, length)) {
        irq_restore(flags);
        return 0;
    }

    int copied = copy_to_user_asm((void *)(uintptr_t)destination, source, length);
    irq_restore(flags);
    return copied;
}

static uint64_t *space_allocate_table(vmm_user_address_space_t *space)
{
    if (space->table_page_count >= VMM_USER_SPACE_MAX_TABLES)
        return 0;
    uint64_t page = allocate_table_page();
    if (!page)
        return 0;
    space->table_pages[space->table_page_count++] = page;
    zero_page(page);
    return (uint64_t *)(uintptr_t)page;
}

int vmm_user_address_space_create(vmm_user_address_space_t *space)
{
    if (!vmm_ready || !space)
        return 0;

    uint64_t flags = irq_save();
    for (size_t i = 0; i < sizeof(*space); ++i)
        ((uint8_t *)space)[i] = 0;

    uint64_t *root = space_allocate_table(space);
    if (!root) {
        irq_restore(flags);
        return 0;
    }
    space->root = (uint64_t)(uintptr_t)root;

    const uint64_t *kernel = (const uint64_t *)(uintptr_t)kernel_root;
    for (size_t i = 0; i < 512; ++i)
        root[i] = kernel[i];

    if (root[1] & ENTRY_PRESENT) {
        for (size_t i = space->table_page_count; i > 0; --i)
            release_table_page(space->table_pages[i - 1]);
        for (size_t i = 0; i < sizeof(*space); ++i)
            ((uint8_t *)space)[i] = 0;
        irq_restore(flags);
        return 0;
    }

    irq_restore(flags);
    return 1;
}

void *vmm_user_address_space_map_page(vmm_user_address_space_t *space,
                                      uint64_t virtual_address, uint64_t flags)
{
    if (!vmm_ready || !space || !space->root ||
        (virtual_address & 0xFFFULL) ||
        ((virtual_address >> 39) & 0x1FF) != 1 ||
        !is_canonical(virtual_address) ||
        !(flags & VMM_USER) || (flags & VMM_NO_EXECUTE && !nx_enabled) ||
        space->user_page_count >= VMM_USER_SPACE_MAX_PAGES)
        return 0;

    uint64_t irq = irq_save();
    uint64_t *parent = (uint64_t *)(uintptr_t)space->root;
    const unsigned indices[3] = {
        (unsigned)((virtual_address >> 39) & 0x1FF),
        (unsigned)((virtual_address >> 30) & 0x1FF),
        (unsigned)((virtual_address >> 21) & 0x1FF)
    };

    for (unsigned level = 0; level < 3; ++level) {
        uint64_t entry = parent[indices[level]];
        if (!(entry & ENTRY_PRESENT)) {
            uint64_t *child = space_allocate_table(space);
            if (!child) {
                irq_restore(irq);
                return 0;
            }
            parent[indices[level]] = (uint64_t)(uintptr_t)child |
                                    ENTRY_PRESENT | ENTRY_WRITE | ENTRY_USER;
            parent = child;
        } else {
            if (entry & ENTRY_HUGE) {
                irq_restore(irq);
                return 0;
            }
            parent[indices[level]] = entry | ENTRY_WRITE | ENTRY_USER;
            parent = table_from_entry(entry);
        }
    }

    unsigned leaf_index = (unsigned)((virtual_address >> 12) & 0x1FF);
    if (parent[leaf_index] & ENTRY_PRESENT) {
        irq_restore(irq);
        return 0;
    }

    uint64_t page = pmm_allocate_page();
    if (!page) {
        irq_restore(irq);
        return 0;
    }
    zero_page(page);
    parent[leaf_index] = page | (flags & (0xFFFULL | ENTRY_NX)) | ENTRY_PRESENT;
    space->user_pages[space->user_page_count++] = page;
    if (read_cr3() == space->root)
        invalidate(virtual_address);
    irq_restore(irq);
    return (void *)(uintptr_t)page;
}

int vmm_user_address_space_destroy(vmm_user_address_space_t *space)
{
    if (!space || !space->root || read_cr3() == space->root)
        return 0;

    uint64_t flags = irq_save();
    if (read_cr3() == space->root) {
        irq_restore(flags);
        return 0;
    }

    for (size_t i = 0; i < space->user_page_count; ++i)
        pmm_free_page(space->user_pages[i]);
    for (size_t i = space->table_page_count; i > 0; --i)
        release_table_page(space->table_pages[i - 1]);
    for (size_t i = 0; i < sizeof(*space); ++i)
        ((uint8_t *)space)[i] = 0;

    irq_restore(flags);
    return 1;
}

void vmm_switch_address_space(uint64_t root)
{
    if (!vmm_ready)
        return;
    if (root == 0)
        root = kernel_root;
    if ((root & ~PAGE_MASK) != 0 || root >= PMM_MANAGED_LIMIT)
        return;
    write_cr3(root);
}
