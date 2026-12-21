#include <stdint.h>
#include <stddef.h>

#include "heap.h"
#include "pmm.h"

#define HEAP_MAGIC 0x4D594F53U
#define BLOCK_FREE 1U
#define ALIGN_UP(v, a) (((v) + ((a) - 1)) & ~((a) - 1))

typedef struct heap_block {
    size_t size;
    struct heap_block *next;
    struct heap_block *previous;
    uint32_t free;
    uint32_t magic;
} heap_block_t;

typedef struct heap_page {
    struct heap_page *next;
    uint32_t magic;
    uint32_t reserved;
    heap_block_t first;
} heap_page_t;

static heap_page_t *heap_pages;
static int heap_ready;

static inline uint64_t irq_save(void)
{
    uint64_t flags;
    __asm__ volatile ("pushfq; popq %0; cli" : "=r"(flags) : : "memory");
    return flags;
}
static inline void irq_restore(uint64_t flags)
{
    if (flags & (1ULL << 9)) __asm__ volatile ("sti" : : : "memory");
}

void heap_initialize(void)
{
    heap_pages = 0;
    heap_ready = 1;
}

static heap_page_t *new_heap_page(void)
{
    uint64_t address = pmm_allocate_page();
    if (!address) return 0;
    heap_page_t *page = (heap_page_t *)(uintptr_t)address;
    page->next = heap_pages;
    page->magic = HEAP_MAGIC;
    page->reserved = 0;
    page->first.size = 4096 - ALIGN_UP(sizeof(heap_page_t), 16);
    page->first.next = 0;
    page->first.previous = 0;
    page->first.free = BLOCK_FREE;
    page->first.magic = HEAP_MAGIC;
    heap_pages = page;
    return page;
}

void *kmalloc(size_t size)
{
    if (!heap_ready || size == 0 || size > 4096 - sizeof(heap_page_t) - sizeof(heap_block_t)) return 0;
    size = ALIGN_UP(size, 16);
    uint64_t irq = irq_save();
    for (;;) {
        for (heap_page_t *page = heap_pages; page; page = page->next) {
            if (page->magic != HEAP_MAGIC) continue;
            for (heap_block_t *block = &page->first; block; block = block->next) {
                if (block->magic != HEAP_MAGIC || !block->free || block->size < size) continue;
                if (block->size >= size + sizeof(heap_block_t) + 16) {
                    heap_block_t *split = (heap_block_t *)((uint8_t *)(block + 1) + size);
                    split->size = block->size - size - sizeof(heap_block_t);
                    split->next = block->next;
                    split->previous = block;
                    split->free = BLOCK_FREE;
                    split->magic = HEAP_MAGIC;
                    if (split->next) split->next->previous = split;
                    block->next = split;
                    block->size = size;
                }
                block->free = 0;
                void *result = block + 1;
                irq_restore(irq);
                return result;
            }
        }
        if (!new_heap_page()) { irq_restore(irq); return 0; }
    }
}

void kfree(void *pointer)
{
    if (!pointer) return;
    uint64_t irq = irq_save();
    uintptr_t page_address = (uintptr_t)pointer & ~(uintptr_t)0xFFF;
    heap_page_t *page = (heap_page_t *)page_address;
    if (page->magic != HEAP_MAGIC) { irq_restore(irq); return; }
    heap_block_t *block = (heap_block_t *)pointer - 1;
    if (block->magic != HEAP_MAGIC || block->free) { irq_restore(irq); return; }
    block->free = BLOCK_FREE;
    if (block->next && block->next->magic == HEAP_MAGIC && block->next->free) {
        heap_block_t *next = block->next;
        block->size += sizeof(heap_block_t) + next->size;
        block->next = next->next;
        if (block->next) block->next->previous = block;
    }
    if (block->previous && block->previous->magic == HEAP_MAGIC && block->previous->free) {
        heap_block_t *previous = block->previous;
        previous->size += sizeof(heap_block_t) + block->size;
        previous->next = block->next;
        if (previous->next) previous->next->previous = previous;
    }
    irq_restore(irq);
}

void *krealloc(void *pointer, size_t size)
{
    if (!pointer) return kmalloc(size);
    if (size == 0) { kfree(pointer); return 0; }
    heap_block_t *block = (heap_block_t *)pointer - 1;
    if (block->magic != HEAP_MAGIC || block->free) return 0;
    if (block->size >= size) return pointer;
    void *replacement = kmalloc(size);
    if (!replacement) return 0;
    uint8_t *dst = (uint8_t *)replacement;
    const uint8_t *src = (const uint8_t *)pointer;
    for (size_t i = 0; i < block->size; ++i) dst[i] = src[i];
    kfree(pointer);
    return replacement;
}
