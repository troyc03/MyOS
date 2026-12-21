#include <stdint.h>
#include <stddef.h>

#include "pmm.h"

#define MB2_TAG_END       0
#define MB2_TAG_MMAP      6
#define MB2_MEMORY_AVAIL  1
#define PAGE_COUNT        (PMM_MANAGED_LIMIT / PMM_PAGE_SIZE)
#define BITMAP_BYTES      (PAGE_COUNT / 8)

struct mb2_tag { uint32_t type, size; } __attribute__((packed));
struct mb2_mmap_tag {
    uint32_t type, size, entry_size, entry_version;
} __attribute__((packed));
struct mb2_mmap_entry {
    uint64_t address, length;
    uint32_t type, reserved;
} __attribute__((packed));

static uint8_t page_bitmap[BITMAP_BYTES];
static uint8_t reserved_bitmap[BITMAP_BYTES];
static uint64_t free_pages;
static uint64_t available_pages;
static int initialized;

extern uint8_t __kernel_start;
extern uint8_t __kernel_end;

static void mark_used(uint64_t page)
{
    if (page >= PAGE_COUNT) return;
    uint8_t mask = (uint8_t)(1U << (page & 7));
    if ((page_bitmap[page >> 3] & mask) == 0) {
        page_bitmap[page >> 3] |= mask;
        if (free_pages) --free_pages;
    }
}

static void mark_free(uint64_t page)
{
    if (page >= PAGE_COUNT) return;
    uint8_t mask = (uint8_t)(1U << (page & 7));
    if (page_bitmap[page >> 3] & mask) {
        page_bitmap[page >> 3] &= (uint8_t)~mask;
        ++free_pages;
    }
}

static void mark_available(uint64_t page)
{
    if (page >= PAGE_COUNT) return;
    uint8_t mask = (uint8_t)(1U << (page & 7));
    if (page_bitmap[page >> 3] & mask) {
        ++available_pages;
        mark_free(page);
    }
}

static void reserve_range(uint64_t start, uint64_t length)
{
    if (length == 0 || start >= PMM_MANAGED_LIMIT) return;
    uint64_t end = start + length;
    if (end < start || end > PMM_MANAGED_LIMIT) end = PMM_MANAGED_LIMIT;
    uint64_t first = start / PMM_PAGE_SIZE;
    uint64_t last = (end + PMM_PAGE_SIZE - 1) / PMM_PAGE_SIZE;
    for (uint64_t p = first; p < last && p < PAGE_COUNT; ++p) {
        reserved_bitmap[p >> 3] |= (uint8_t)(1U << (p & 7));
        mark_used(p);
    }
}

int pmm_initialize(uint32_t multiboot_info)
{
    for (size_t i = 0; i < BITMAP_BYTES; ++i) {
        page_bitmap[i] = 0xFF;
        reserved_bitmap[i] = 0;
    }
    free_pages = 0;
    available_pages = 0;
    initialized = 0;
    if (!multiboot_info) return 0;

    const uint8_t *info = (const uint8_t *)(uintptr_t)multiboot_info;
    uint32_t total_size = *(const uint32_t *)info;
    if (total_size < 16) return 0;

    int found_map = 0;
    uint32_t offset = 8;
    while (offset <= total_size - 8) {
        const struct mb2_tag *tag = (const struct mb2_tag *)(info + offset);
        if (tag->size < 8 || tag->size > total_size - offset) return 0;
        if (tag->type == MB2_TAG_END) break;
        if (tag->type == MB2_TAG_MMAP) {
            const struct mb2_mmap_tag *map = (const struct mb2_mmap_tag *)tag;
            if (tag->size < sizeof(*map) || map->entry_size < sizeof(struct mb2_mmap_entry)) return 0;
            uint32_t bytes = tag->size - (uint32_t)sizeof(*map);
            for (uint32_t pos = 0; pos < bytes; pos += map->entry_size) {
                if (map->entry_size > bytes - pos) return 0;
                const struct mb2_mmap_entry *entry = (const struct mb2_mmap_entry *)
                    ((const uint8_t *)map + sizeof(*map) + pos);
                if (entry->type != MB2_MEMORY_AVAIL || entry->length == 0) continue;
                uint64_t begin = entry->address;
                uint64_t end = begin + entry->length;
                if (end < begin) end = UINT64_MAX;
                if (begin >= PMM_MANAGED_LIMIT) continue;
                if (end > PMM_MANAGED_LIMIT) end = PMM_MANAGED_LIMIT;
                uint64_t first = (begin + PMM_PAGE_SIZE - 1) / PMM_PAGE_SIZE;
                uint64_t last = end / PMM_PAGE_SIZE;
                for (uint64_t p = first; p < last; ++p) mark_available(p);
            }
            found_map = 1;
        }
        uint64_t next = ((uint64_t)offset + tag->size + 7U) & ~7ULL;
        if (next > total_size) return 0;
        offset = (uint32_t)next;
    }
    if (!found_map) return 0;

    /* Keep low memory, the loaded kernel, and Multiboot data unavailable. */
    reserve_range(0, 0x100000);
    reserve_range((uint64_t)(uintptr_t)&__kernel_start,
                  (uint64_t)(uintptr_t)&__kernel_end - (uint64_t)(uintptr_t)&__kernel_start);
    reserve_range((uint64_t)multiboot_info, total_size);
    initialized = 1;
    return 1;
}

uint64_t pmm_allocate_page(void)
{
    if (!initialized || free_pages == 0) return 0;
    for (uint64_t p = 256; p < PAGE_COUNT; ++p) {
        uint8_t mask = (uint8_t)(1U << (p & 7));
        if ((page_bitmap[p >> 3] & mask) == 0) {
            mark_used(p);
            return p * PMM_PAGE_SIZE;
        }
    }
    return 0;
}

void pmm_free_page(uint64_t address)
{
    if (!initialized || (address & (PMM_PAGE_SIZE - 1)) != 0 || address >= PMM_MANAGED_LIMIT)
        return;
    uint64_t page = address / PMM_PAGE_SIZE;
    if (page < 256) return;
    if (reserved_bitmap[page >> 3] & (uint8_t)(1U << (page & 7))) return;
    mark_free(page);
}

uint64_t pmm_get_total_memory(void) { return available_pages * PMM_PAGE_SIZE; }
uint64_t pmm_get_free_memory(void) { return free_pages * PMM_PAGE_SIZE; }
