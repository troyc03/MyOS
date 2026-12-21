BITS 64

global gdt_load
global tss_load
global idt_load
global user_mode_enter

idt_load:
    lidt [rdi]
    ret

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

tss_load:
    mov ax, di
    ltr ax
    ret

; Enter a user context. RDI = user RIP, RSI = user RSP.
; This is a one-way transition; a future task/process layer must own return.
user_mode_enter:
    mov ax, 0x1B
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    push qword 0x1B
    push rsi
    push qword 0x202       ; reserved bit 1 + IF, with IOPL/NT/VM clear
    push qword 0x23
    push rdi
    iretq

section .note.GNU-stack noalloc noexec nowrite progbits
