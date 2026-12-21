BITS 64

global gdt_load
global tss_load
global idt_load

; Load the Interrupt Descriptor Table.
idt_load:
    lidt [rdi]
    ret

; Load the GDT and reload the active kernel segment registers.
gdt_load:
    lgdt [rdi]

    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov fs, ax
    mov gs, ax

    push qword 0x08
    lea rax, [rel .reload_cs]
    push rax
    retfq

.reload_cs:
    ret

; Load the 64-bit TSS selector into TR.
; SysV AMD64 passes the uint16_t selector in DI.
tss_load:
    mov ax, di
    ltr ax
    ret

section .note.GNU-stack noalloc noexec nowrite progbits
