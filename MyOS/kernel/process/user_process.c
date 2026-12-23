#include <stddef.h>
#include <stdint.h>

#include "user_process.h"
#include "arch/x86_64/scheduler.h"

#define MAX_USER_PROCESSES 4
#define USER_STACK_TOP     0x0000008000100000ULL
#define USER_STACK_PAGE    (USER_STACK_TOP - 4096ULL)
#define USER_PAGE_SIZE     4096ULL
#define ELF_MAX_PROGRAM_HEADERS 16

#define ELF_PT_LOAD 1
#define ELF_PF_X 1
#define ELF_PF_W 2
#define ELF_PF_R 4

typedef struct __attribute__((packed)) {
    uint8_t ident[16];
    uint16_t type;
    uint16_t machine;
    uint32_t version;
    uint64_t entry;
    uint64_t program_header_offset;
    uint64_t section_header_offset;
    uint32_t flags;
    uint16_t header_size;
    uint16_t program_header_entry_size;
    uint16_t program_header_count;
    uint16_t section_header_entry_size;
    uint16_t section_header_count;
    uint16_t section_name_index;
} elf64_header_t;

typedef struct __attribute__((packed)) {
    uint32_t type;
    uint32_t flags;
    uint64_t offset;
    uint64_t virtual_address;
    uint64_t physical_address;
    uint64_t file_size;
    uint64_t memory_size;
    uint64_t alignment;
} elf64_program_header_t;

static user_process_t processes[MAX_USER_PROCESSES];
static int graphical_app_active;

extern const uint8_t _binary_user_demo_elf_start[];
extern const uint8_t _binary_user_demo_elf_end[];
extern const uint8_t _binary_user_snake_elf_start[];
extern const uint8_t _binary_user_snake_elf_end[];
extern const uint8_t _binary_user_stopwatch_elf_start[];
extern const uint8_t _binary_user_stopwatch_elf_end[];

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

static void copy_bytes(uint8_t *destination, const uint8_t *source, size_t length)
{
    for (size_t i = 0; i < length; ++i)
        destination[i] = source[i];
}

static int range_in_user_region(uint64_t address, uint64_t length)
{
    if (length == 0 || length - 1 > UINT64_MAX - address)
        return 0;
    uint64_t end = address + length - 1;
    return ((address >> 39) & 0x1FFULL) == 1 &&
           ((end >> 39) & 0x1FFULL) == 1 &&
           (address >> 47) == 0 && (end >> 47) == 0;
}

static int load_elf64(user_process_t *process, const uint8_t *image, size_t image_size)
{
    if (!process || !image || image_size < sizeof(elf64_header_t))
        return 0;

    const elf64_header_t *header = (const elf64_header_t *)image;
    if (header->ident[0] != 0x7F || header->ident[1] != 'E' ||
        header->ident[2] != 'L' || header->ident[3] != 'F' ||
        header->ident[4] != 2 || header->ident[5] != 1 ||
        header->ident[6] != 1 || header->type != 2 ||
        header->machine != 62 || header->version != 1 ||
        header->header_size != sizeof(elf64_header_t) ||
        header->program_header_entry_size != sizeof(elf64_program_header_t) ||
        header->program_header_count == 0 ||
        header->program_header_count > ELF_MAX_PROGRAM_HEADERS)
        return 0;

    uint64_t table_size = (uint64_t)header->program_header_count *
                         sizeof(elf64_program_header_t);
    if (header->program_header_offset > image_size ||
        table_size > image_size - header->program_header_offset)
        return 0;

    const elf64_program_header_t *programs =
        (const elf64_program_header_t *)(image + header->program_header_offset);
    int entry_is_executable = 0;
    unsigned loaded_segments = 0;

    for (uint16_t i = 0; i < header->program_header_count; ++i) {
        const elf64_program_header_t *program = &programs[i];
        if (program->type != ELF_PT_LOAD || program->memory_size == 0)
            continue;

        if (program->file_size > program->memory_size ||
            program->offset > image_size ||
            program->file_size > image_size - program->offset ||
            !range_in_user_region(program->virtual_address, program->memory_size) ||
            ((program->flags & (ELF_PF_W | ELF_PF_X)) == (ELF_PF_W | ELF_PF_X)))
            return 0;

        if (program->alignment > 1) {
            uint64_t alignment = program->alignment;
            if ((alignment & (alignment - 1)) != 0 ||
                (program->virtual_address % alignment) != (program->offset % alignment))
                return 0;
        }

        uint64_t segment_end = program->virtual_address + program->memory_size;
        uint64_t file_end = program->virtual_address + program->file_size;
        uint64_t page = program->virtual_address & ~(USER_PAGE_SIZE - 1);
        uint64_t page_end = (segment_end + USER_PAGE_SIZE - 1) &
                            ~(USER_PAGE_SIZE - 1);
        uint64_t page_flags = VMM_PRESENT | VMM_USER;
        if (program->flags & ELF_PF_W)
            page_flags |= VMM_WRITABLE;
        if (!(program->flags & ELF_PF_X))
            page_flags |= VMM_NO_EXECUTE;

        while (page < page_end) {
            uint8_t *physical_page = (uint8_t *)vmm_user_address_space_map_page(
                &process->address_space, page, page_flags);
            if (!physical_page)
                return 0;

            uint64_t copy_begin = page > program->virtual_address
                ? page : program->virtual_address;
            uint64_t page_limit = page + USER_PAGE_SIZE;
            uint64_t copy_end = page_limit < file_end ? page_limit : file_end;
            if (copy_end > copy_begin) {
                size_t count = (size_t)(copy_end - copy_begin);
                copy_bytes(physical_page + (copy_begin - page),
                           image + program->offset +
                               (copy_begin - program->virtual_address),
                           count);
            }
            page += USER_PAGE_SIZE;
        }

        if ((program->flags & ELF_PF_X) &&
            header->entry >= program->virtual_address &&
            header->entry < segment_end)
            entry_is_executable = 1;
        ++loaded_segments;
    }

    if (loaded_segments == 0 || !entry_is_executable)
        return 0;

    if (!vmm_user_address_space_map_page(
            &process->address_space, USER_STACK_PAGE,
            VMM_PRESENT | VMM_WRITABLE | VMM_USER | VMM_NO_EXECUTE))
        return 0;

    process->entry_point = header->entry;
    process->user_stack = USER_STACK_TOP;
    return 1;
}

static int start_embedded_program(const uint8_t *image, size_t image_size,
                                   const char *name, int graphical_app)
{
    uint64_t flags = irq_save();
    if (graphical_app && graphical_app_active) {
        irq_restore(flags);
        return -1;
    }
    user_process_t *process = 0;
    for (size_t i = 0; i < MAX_USER_PROCESSES; ++i) {
        if (processes[i].state == USER_PROCESS_UNUSED) {
            process = &processes[i];
            break;
        }
    }
    if (!process) {
        irq_restore(flags);
        return -1;
    }

    process->state = USER_PROCESS_LOADING;
    if (!vmm_user_address_space_create(&process->address_space) ||
        !load_elf64(process, image, image_size)) {
        if (process->address_space.root)
            (void)vmm_user_address_space_destroy(&process->address_space);
        process->state = USER_PROCESS_UNUSED;
        process->entry_point = 0;
        process->user_stack = 0;
        irq_restore(flags);
        return -1;
    }

    int pid = scheduler_start_user_process(process, name,
                                           process->entry_point,
                                           process->user_stack);
    if (pid < 0) {
        (void)vmm_user_address_space_destroy(&process->address_space);
        process->state = USER_PROCESS_UNUSED;
        process->entry_point = 0;
        process->user_stack = 0;
        irq_restore(flags);
        return -1;
    }

    process->graphical_app = (uint8_t)(graphical_app != 0);
    if (graphical_app)
        graphical_app_active = 1;
    irq_restore(flags);
    return pid;
}

int user_process_start_demo(void)
{
    return start_embedded_program(_binary_user_demo_elf_start,
        (size_t)(_binary_user_demo_elf_end - _binary_user_demo_elf_start),
        "user-demo", 0);
}

int user_process_start_snake(void)
{
    return start_embedded_program(_binary_user_snake_elf_start,
        (size_t)(_binary_user_snake_elf_end - _binary_user_snake_elf_start),
        "snake", 1);
}

int user_process_start_stopwatch(void)
{
    return start_embedded_program(_binary_user_stopwatch_elf_start,
        (size_t)(_binary_user_stopwatch_elf_end - _binary_user_stopwatch_elf_start),
        "stopwatch", 1);
}

int user_process_release(user_process_t *process)
{
    if (!process || process->state != USER_PROCESS_DEAD)
        return 0;
    if (!vmm_user_address_space_destroy(&process->address_space))
        return 0;

    process->pid = 0;
    if (process->graphical_app)
        graphical_app_active = 0;
    process->graphical_app = 0;
    process->state = USER_PROCESS_UNUSED;
    process->entry_point = 0;
    process->user_stack = 0;
    return 1;
}
