#include "multiboot2_mod.h"

/* Hook these into your existing PMM / string helpers */
extern void pmm_mark_used_range(uintptr_t phys_start, uintptr_t phys_end);
extern int kstrcmp(const char *a, const char *b);

#define MAX_BOOT_MODULES 8
static boot_module_t modules[MAX_BOOT_MODULES];
static size_t module_count = 0;

void mb2_init_modules(uintptr_t mb2_info_phys) {
    /* Assuming first 4 GiB is identity-mapped (or add your HHDM offset) */
    uint8_t *base = (uint8_t *)mb2_info_phys;
    uint32_t total_size = *(uint32_t *)base;
    uintptr_t end_addr = mb2_info_phys + total_size;

    /* Reserve the Multiboot2 info structure itself */
    pmm_mark_used_range(mb2_info_phys, end_addr);

    struct multiboot_tag *tag = (struct multiboot_tag *)(base + 8);
    while ((uintptr_t)tag < end_addr && tag->type != MULTIBOOT_TAG_TYPE_END) {
        if (tag->type == MULTIBOOT_TAG_TYPE_MODULE && module_count < MAX_BOOT_MODULES) {
            struct multiboot_tag_module *mod = (struct multiboot_tag_module *)tag;

            modules[module_count].phys_start = mod->mod_start;
            modules[module_count].phys_end   = mod->mod_end;
            modules[module_count].size       = mod->mod_end - mod->mod_start;
            modules[module_count].cmdline    = mod->cmdline;
            module_count++;

            /* Protect the module's physical pages from being allocated */
            pmm_mark_used_range(mod->mod_start, mod->mod_end);
        }

        /* Tags are padded to 8-byte alignment */
        uintptr_t next = (uintptr_t)tag + ((tag->size + 7) & ~((uintptr_t)7));
        tag = (struct multiboot_tag *)next;
    }
}

const boot_module_t *mb2_find_module(const char *name) {
    for (size_t i = 0; i < module_count; i++) {
        if (kstrcmp(modules[i].cmdline, name) == 0) {
            return &modules[i];
        }
    }
    return NULL;
}
