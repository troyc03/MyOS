
BITS 64

section .text

global irq0_stub
global irq1_stub

extern interrupt_dispatch

%macro IRQ_STUB 2
%1:
    push rax
    push rcx
    push rdx
    push rbx
    push rbp
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    mov r12, rsp
    and rsp, -16

    mov edi, %2
    cld
    call interrupt_dispatch

    mov rsp, r12

    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    pop rdx
    pop rcx
    pop rax

    iretq
%endmacro

IRQ_STUB irq0_stub, 32
IRQ_STUB irq1_stub, 33

section .note.GNU-stack noalloc noexec nowrite progbits
