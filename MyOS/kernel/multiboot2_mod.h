#ifndef MULTIBOOT2_MOD_H
#define MULTIBOOT2_MOD_H

#include <stdint.h>
#include <stddef.h>

#define MULTIBOOT_TAG_TYPE_END    0
#define MULTIBOOT_TAG_TYPE_MODULE 3

struct multiboot_tag {
    uint32_t type;
    uint32_t size;
};

struct multiboot_tag_module {
    uint32_t type;
    uint32_t size;
    uint32_t mod_start;
    uint32_t mod_end;
    char cmdline[];
};

typedef struct {
    uintptr_t phys_start;
    uintptr_t phys_end;
    size_t size;
    const char *cmdline;
} boot_module_t;

/* Call early during boot (right after PMM init) */
void mb2_init_modules(uintptr_t mb2_info_phys);

/* Retrieve a loaded module by its command-line name (e.g., "hello") */
const boot_module_t *mb2_find_module(const char *name);

#endif