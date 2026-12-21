
BITS 64

global gdt_load


; Load the Interrupt Descriptor Table
BITS 64

global idt_load

idt_load:
    lidt [rdi]
    ret

gdt_load:
    lgdt [rdi]

    ; Reload data segment registers.
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov fs, ax
    mov gs, ax

    ; Reload CS using a far return.
    push qword 0x08
    lea rax, [rel .reload_cs]
    push rax
    retfq

.reload_cs:
    ret

section .note.GNU-stack noalloc noexec nowrite progbits
