#include "elf64.h"

/* Replace these externs with your actual PMM / VMM / memory functions */
extern uintptr_t pmm_alloc_page(void);
extern void      pmm_free_page(uintptr_t phys);
extern uintptr_t vmm_create_user_pml4(void);
extern int       vmm_map_page(uintptr_t pml4_phys, uintptr_t virt, uintptr_t phys, uint64_t flags);
extern void     *kmemcpy(void *dst, const void *src, size_t n);
extern void     *kmemset(void *dst, int c, size_t n);

/* Page table flags matching your VMM */
#define VMM_PRESENT  (1ULL << 0)
#define VMM_WRITABLE (1ULL << 1)
#define VMM_USER     (1ULL << 2)
#define VMM_NX       (1ULL << 63)

#define PAGE_SIZE        0x1000ULL
#define USER_STACK_TOP   0x00007FFFFFFFE000ULL
#define USER_STACK_PAGES 4

static int elf64_validate(const Elf64_Ehdr *ehdr, size_t size) {
    if (size < sizeof(Elf64_Ehdr)) return -1;

    if (ehdr->e_ident[EI_MAG0] != 0x7F ||
        ehdr->e_ident[EI_MAG1] != 'E'  ||
        ehdr->e_ident[EI_MAG2] != 'L'  ||
        ehdr->e_ident[EI_MAG3] != 'F') {
        return -2;
    }

    if (ehdr->e_ident[EI_CLASS] != ELFCLASS64)  return -3;
    if (ehdr->e_ident[EI_DATA]  != ELFDATA2LSB) return -4;
    if (ehdr->e_type            != ET_EXEC)     return -5;
    if (ehdr->e_machine         != EM_X86_64)   return -6;

    if (ehdr->e_phoff + (uint64_t)ehdr->e_phnum * ehdr->e_phentsize > size) {
        return -7;
    }

    return 0;
}

int elf64_load_user_image(const void *image_buf, size_t image_size, elf_load_result_t *out) {
    const uint8_t *raw = (const uint8_t *)image_buf;
    const Elf64_Ehdr *ehdr = (const Elf64_Ehdr *)raw;

    int err = elf64_validate(ehdr, image_size);
    if (err != 0) return err;

    /* Clone higher-half kernel mappings into a private user PML4 */
    uintptr_t user_pml4 = vmm_create_user_pml4();
    if (!user_pml4) return -8;

    const Elf64_Phdr *phdrs = (const Elf64_Phdr *)(raw + ehdr->e_phoff);

    for (uint16_t i = 0; i < ehdr->e_phnum; i++) {
        const Elf64_Phdr *ph = &phdrs[i];
        if (ph->p_type != PT_LOAD || ph->p_memsz == 0) {
            continue;
        }

        /* Ensure segment stays strictly in canonical user space */
        if (ph->p_vaddr >= 0x0000800000000000ULL ||
            ph->p_vaddr + ph->p_memsz >= 0x0000800000000000ULL ||
            ph->p_offset + ph->p_filesz > image_size ||
            ph->p_filesz > ph->p_memsz) {
            return -9;
        }

        uint64_t page_flags = VMM_PRESENT | VMM_USER;
        if (ph->p_flags & PF_W) {
            page_flags |= VMM_WRITABLE;
        }
        /* Optional: enable NX if EFER.NXE is turned on in your kernel */
        /* if (!(ph->p_flags & PF_X)) page_flags |= VMM_NX; */

        uintptr_t seg_start = ph->p_vaddr & ~(PAGE_SIZE - 1);
        uintptr_t seg_end   = (ph->p_vaddr + ph->p_memsz + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

        for (uintptr_t vaddr = seg_start; vaddr < seg_end; vaddr += PAGE_SIZE) {
            uintptr_t phys = pmm_alloc_page();
            if (!phys) return -10;

            /* Zero the physical page first (handles .bss and unaligned edges) */
            kmemset((void *)phys, 0, PAGE_SIZE);

            if (vmm_map_page(user_pml4, vaddr, phys, page_flags) != 0) {
                pmm_free_page(phys);
                return -11;
            }

            /* Calculate overlap between this page and the file-backed region */
            uintptr_t file_vstart = ph->p_vaddr;
            uintptr_t file_vend   = ph->p_vaddr + ph->p_filesz;

            uintptr_t copy_start = (vaddr > file_vstart) ? vaddr : file_vstart;
            uintptr_t copy_end   = ((vaddr + PAGE_SIZE) < file_vend) ? (vaddr + PAGE_SIZE) : file_vend;

            if (copy_end > copy_start) {
                size_t page_off = copy_start - vaddr;
                size_t file_off = ph->p_offset + (copy_start - file_vstart);
                size_t bytes    = copy_end - copy_start;

                kmemcpy((uint8_t *)phys + page_off, raw + file_off, bytes);
            }
        }
    }

    /* Map user stack (4 pages = 16 KiB) */
    uintptr_t stack_bottom = USER_STACK_TOP - (USER_STACK_PAGES * PAGE_SIZE);
    for (size_t i = 0; i < USER_STACK_PAGES; i++) {
        uintptr_t phys = pmm_alloc_page();
        if (!phys) return -12;

        kmemset((void *)phys, 0, PAGE_SIZE);
        if (vmm_map_page(user_pml4, stack_bottom + i * PAGE_SIZE, phys,
                         VMM_PRESENT | VMM_WRITABLE | VMM_USER) != 0) {
            pmm_free_page(phys);
            return -13;
        }
    }

    out->pml4_phys = user_pml4;
    out->entry_rip = ehdr->e_entry;
    out->user_rsp  = USER_STACK_TOP;
    return 0;
}
