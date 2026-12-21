
BITS 64

section .text

global irq0_stub
global irq1_stub
global irq12_stub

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

    mov rsi, rsp          ; saved register/iret frame for this task
    mov edi, %2            ; interrupt vector
    and rsp, -16           ; SysV AMD64 call alignment
    cld
    call interrupt_dispatch

    mov rsp, rax           ; dispatcher may select another task stack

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
IRQ_STUB irq12_stub, 44

section .note.GNU-stack noalloc noexec nowrite progbits
