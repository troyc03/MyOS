BITS 64

section .text

global irq0_stub
global irq1_stub
global irq12_stub
global syscall_stub

extern interrupt_dispatch
extern syscall_dispatch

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

    mov rsi, rsp
    mov edi, %2
    and rsp, -16
    cld
    call interrupt_dispatch
    mov rsp, rax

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

; User ABI: RAX=number, RDI,RSI,RDX,R10,R8=arguments.
; The interrupt gate clears IF; all user GPRs are preserved except RAX.
syscall_stub:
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

    mov rdi, [rsp + 112] ; syscall number (saved RAX)
    mov rsi, [rsp + 64]  ; arg1 (saved RDI)
    mov rdx, [rsp + 72]  ; arg2 (saved RSI)
    mov rcx, [rsp + 96]  ; arg3 (saved RDX)
    mov r8,  [rsp + 40]  ; arg4 (saved R10)
    mov r9,  [rsp + 56]  ; arg5 (saved R8)
    cld
    call syscall_dispatch
    mov [rsp + 112], rax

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

section .note.GNU-stack noalloc noexec nowrite progbits
