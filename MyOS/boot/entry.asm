
; ============================================================
; MyOS - Multiboot2 Boot Entry
; Architecture: x86-64
; Bootloader: GRUB 2
; ============================================================

bits 32

; Export the kernel entry point.
global _start

; Import the C kernel entry point.
extern kernel_main

; ============================================================
; MULTIBOOT2 HEADER
; ============================================================

section .multiboot
align 8

mb2_header_start:

    ; Multiboot2 magic number.
    dd 0xE85250D6

    ; Architecture: i386 protected mode.
    dd 0

    ; Header length.
    dd mb2_header_end - mb2_header_start

    ; Header checksum.
    dd -(0xE85250D6 + 0 + (mb2_header_end - mb2_header_start))

    ; Request a 1024x768x32 framebuffer from GRUB.
    dw 5                   ; framebuffer header tag
    dw 0                   ; optional
    dd 20                  ; tag size
    dd 1024                ; preferred width
    dd 768                 ; preferred height
    dd 32                  ; preferred depth
    dd 0                   ; align the next header tag to 8 bytes

    ; End tag.
    dw 0
    dw 0
    dd 8

mb2_header_end:

; ============================================================
; 32-BIT BOOT ENTRY
; ============================================================

section .text
align 16

_start:

    ; Disable interrupts.
    cli

    ; Save Multiboot2 magic number.
    mov [boot_magic], eax

    ; Save Multiboot2 information pointer.
    mov [boot_info], ebx

    ; Load the Global Descriptor Table.
    lgdt [gdt_pointer]

    ; ========================================================
    ; CLEAR PAGE DIRECTORY
    ; ========================================================

    mov edi, pd_table
    xor eax, eax
    mov ecx, 2048
    rep stosd

    ; ========================================================
    ; IDENTITY MAP FIRST 4 GIB WITH 2 MiB PAGES
    ; ========================================================

    mov edi, pd_table
    mov eax, 0x00000083
    mov ecx, 2048

.map_pages:

    ; Store the current 2 MiB page entry.
    mov [edi], eax

    ; Clear the upper 32 bits.
    mov dword [edi + 4], 0

    ; Advance by 2 MiB.
    add eax, 0x00200000

    ; Advance to the next entry.
    add edi, 8

    loop .map_pages

    ; ========================================================
    ; CONNECT PML4 TO PDPT
    ; ========================================================

    ; Load the PDPT address.
    mov eax, pdpt_table

    ; Set present and writable flags.
    or eax, 3

    ; Store the PML4 entry.
    mov [pml4_table], eax

    ; Clear upper 32 bits.
    mov dword [pml4_table + 4], 0

    ; ========================================================
    ; CONNECT THE FOUR PAGE DIRECTORIES TO THE PDPT
    ; Each directory maps one GiB using 512 x 2 MiB pages.
    ; ========================================================

    mov eax, pd_table
    or eax, 3
    mov [pdpt_table], eax
    mov dword [pdpt_table + 4], 0

    mov eax, pd_table + 4096
    or eax, 3
    mov [pdpt_table + 8], eax
    mov dword [pdpt_table + 12], 0

    mov eax, pd_table + 8192
    or eax, 3
    mov [pdpt_table + 16], eax
    mov dword [pdpt_table + 20], 0

    mov eax, pd_table + 12288
    or eax, 3
    mov [pdpt_table + 24], eax
    mov dword [pdpt_table + 28], 0

    ; ========================================================
    ; ENABLE PAE AND SSE
    ; ========================================================

    mov eax, cr4
    or eax, (1 << 5) | (1 << 9) | (1 << 10)
    mov cr4, eax

    ; ========================================================
    ; LOAD PAGE TABLE ADDRESS
    ; ========================================================

    mov eax, pml4_table
    mov cr3, eax

    ; ========================================================
    ; ENABLE LONG MODE
    ; ========================================================

    mov ecx, 0xC0000080
    rdmsr

    ; Set EFER.LME.
    or eax, 1 << 8
    wrmsr

    ; Enable EFER.NXE only when the processor advertises NX support.
    mov eax, 0x80000000
    cpuid
    cmp eax, 0x80000001
    jb .nx_done
    mov eax, 0x80000001
    xor ecx, ecx
    cpuid
    bt edx, 20
    jnc .nx_done
    mov ecx, 0xC0000080
    rdmsr
    or eax, 1 << 11
    wrmsr
.nx_done:

    ; ========================================================
    ; ENABLE PAGING AND SSE STATE
    ; ========================================================

    mov eax, cr0
    and eax, 0xFFFFFFF3
    or eax, (1 << 1) | (1 << 31)
    mov cr0, eax

    ; ========================================================
    ; ENTER 64-BIT MODE
    ; ========================================================

    jmp 0x08:long_mode_start

; ============================================================
; 64-BIT KERNEL ENTRY
; ============================================================

bits 64

long_mode_start:

    ; Initialize data segment registers.
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov fs, ax
    mov gs, ax

    ; Initialize kernel stack.
    lea rsp, [rel stack_top]

    ; Align stack to 16 bytes.
    and rsp, -16

    ; Clear direction flag.
    cld

    ; Pass Multiboot2 magic number.
    mov edi, [rel boot_magic]

    ; Pass Multiboot2 information address.
    mov esi, [rel boot_info]

    ; Call the C kernel.
    call kernel_main

.halt:

    ; Disable interrupts.
    cli

    ; Halt the processor.
    hlt

    ; Continue halting.
    jmp .halt

; ============================================================
; GLOBAL DESCRIPTOR TABLE
; ============================================================

section .rodata
align 8

gdt_start:

    ; Null descriptor.
    dq 0

    ; 64-bit kernel code segment.
    dq 0x00AF9A000000FFFF

    ; Kernel data segment.
    dq 0x00CF92000000FFFF

gdt_end:

gdt_pointer:

    ; GDT size.
    dw gdt_end - gdt_start - 1

    ; GDT address.
    dd gdt_start

; ============================================================
; UNINITIALIZED MEMORY
; ============================================================

section .bss nobits
alignb 4096

; Saved Multiboot2 magic number.
boot_magic:
    resd 1

; Saved Multiboot2 information address.
boot_info:
    resd 1

; PML4 page table.
alignb 4096
pml4_table:
    resb 4096

; Page directory pointer table.
alignb 4096
pdpt_table:
    resb 4096

; Four page directories map the first 4 GiB.
alignb 4096
pd_table:
    resb 16384

; 64 KiB kernel stack.
alignb 16
stack_bottom:
    resb 65536

stack_top:

; ============================================================
; NON-EXECUTABLE STACK MARKER
; ============================================================

section .note.GNU-stack noalloc noexec nowrite progbits
