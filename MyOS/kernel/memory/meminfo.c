#include <stdint.h>

#include "meminfo.h"

#define MULTIBOOT2_TAG_END 0
#define MULTIBOOT2_TAG_MEMORY_MAP 6
#define MULTIBOOT2_MEMORY_AVAILABLE 1
#define MULTIBOOT2_MEMORY_MAP_ENTRY_SIZE 24

struct multiboot2_tag
{
    uint32_t type;
    uint32_t size;
} __attribute__((packed));

struct multiboot2_memory_map_tag
{
    uint32_t type;
    uint32_t size;
    uint32_t entry_size;
    uint32_t entry_version;
} __attribute__((packed));

struct multiboot2_memory_map_entry
{
    uint64_t address;
    uint64_t length;
    uint32_t type;
    uint32_t reserved;
} __attribute__((packed));

static uint64_t usable_memory_bytes;
static int memory_info_available;

int meminfo_initialize(uint32_t multiboot_info)
{
    usable_memory_bytes = 0;
    memory_info_available = 0;

    if (multiboot_info == 0)
        return 0;

    const uint8_t *info = (const uint8_t *)(uintptr_t)multiboot_info;
    uint32_t total_size = *(const uint32_t *)info;

    if (total_size < 16)
        return 0;

    uint32_t offset = 8;
    int found_memory_map = 0;

    while (offset <= total_size - sizeof(struct multiboot2_tag))
    {
        const struct multiboot2_tag *tag =
            (const struct multiboot2_tag *)(info + offset);

        if (tag->size < sizeof(struct multiboot2_tag) ||
            tag->size > total_size - offset)
            return 0;

        if (tag->type == MULTIBOOT2_TAG_END)
            break;

        if (tag->type == MULTIBOOT2_TAG_MEMORY_MAP)
        {
            const struct multiboot2_memory_map_tag *map =
                (const struct multiboot2_memory_map_tag *)tag;

            if (tag->size < sizeof(*map) ||
                map->entry_size < MULTIBOOT2_MEMORY_MAP_ENTRY_SIZE)
                return 0;

            uint32_t entries_size = tag->size - sizeof(*map);
            uint32_t entry_offset = 0;

            while (entry_offset < entries_size)
            {
                if (map->entry_size > entries_size - entry_offset)
                    return 0;

                const struct multiboot2_memory_map_entry *entry =
                    (const struct multiboot2_memory_map_entry *)
                    ((const uint8_t *)map + sizeof(*map) + entry_offset);

                if (entry->type == MULTIBOOT2_MEMORY_AVAILABLE)
                {
                    if (UINT64_MAX - usable_memory_bytes < entry->length)
                        return 0;

                    usable_memory_bytes += entry->length;
                }

                entry_offset += map->entry_size;
            }

            found_memory_map = 1;
        }

        uint64_t next_offset =
            ((uint64_t)offset + tag->size + 7) & ~((uint64_t)7);
        if (next_offset > total_size)
            return 0;
        offset = (uint32_t)next_offset;
    }

    memory_info_available = found_memory_map;
    return memory_info_available;
}

int meminfo_is_available(void)
{
    return memory_info_available;
}

uint64_t meminfo_get_usable_bytes(void)
{
    return usable_memory_bytes;
}
