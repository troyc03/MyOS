BITS 64

section .text

global irq0_stub
global irq1_stub
global irq12_stub
global syscall_stub
global exception_stub_table

extern interrupt_dispatch
extern syscall_dispatch
extern exception_dispatch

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

%macro EXCEPTION_NO_ERROR 2
global %1
%1:
    push qword 0
    push qword %2
    jmp exception_common
%endmacro

%macro EXCEPTION_ERROR 2
global %1
%1:
    push qword %2
    jmp exception_common
%endmacro

EXCEPTION_NO_ERROR exception_stub_0, 0
EXCEPTION_NO_ERROR exception_stub_1, 1
EXCEPTION_NO_ERROR exception_stub_2, 2
EXCEPTION_NO_ERROR exception_stub_3, 3
EXCEPTION_NO_ERROR exception_stub_4, 4
EXCEPTION_NO_ERROR exception_stub_5, 5
EXCEPTION_NO_ERROR exception_stub_6, 6
EXCEPTION_NO_ERROR exception_stub_7, 7
EXCEPTION_ERROR     exception_stub_8, 8
EXCEPTION_NO_ERROR exception_stub_9, 9
EXCEPTION_ERROR    exception_stub_10, 10
EXCEPTION_ERROR    exception_stub_11, 11
EXCEPTION_ERROR    exception_stub_12, 12
EXCEPTION_ERROR    exception_stub_13, 13
EXCEPTION_ERROR    exception_stub_14, 14
EXCEPTION_NO_ERROR exception_stub_15, 15
EXCEPTION_NO_ERROR exception_stub_16, 16
EXCEPTION_ERROR    exception_stub_17, 17
EXCEPTION_NO_ERROR exception_stub_18, 18
EXCEPTION_NO_ERROR exception_stub_19, 19
EXCEPTION_NO_ERROR exception_stub_20, 20
EXCEPTION_ERROR    exception_stub_21, 21
EXCEPTION_NO_ERROR exception_stub_22, 22
EXCEPTION_NO_ERROR exception_stub_23, 23
EXCEPTION_NO_ERROR exception_stub_24, 24
EXCEPTION_NO_ERROR exception_stub_25, 25
EXCEPTION_NO_ERROR exception_stub_26, 26
EXCEPTION_NO_ERROR exception_stub_27, 27
EXCEPTION_NO_ERROR exception_stub_28, 28
EXCEPTION_ERROR    exception_stub_29, 29
EXCEPTION_ERROR    exception_stub_30, 30
EXCEPTION_NO_ERROR exception_stub_31, 31

exception_common:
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
    mov rdi, [r12 + 120]
    mov rsi, [r12 + 128]
    mov rdx, [r12 + 144]
    lea rcx, [r12 + 136]
    and rsp, -16
    cld
    call exception_dispatch
    test eax, eax
    jnz .resume
.halt:
    cli
    hlt
    jmp .halt
.resume:
    mov rsp, r12
    add rsp, 16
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

section .rodata
align 8
exception_stub_table:
    dq exception_stub_0, exception_stub_1, exception_stub_2, exception_stub_3
    dq exception_stub_4, exception_stub_5, exception_stub_6, exception_stub_7
    dq exception_stub_8, exception_stub_9, exception_stub_10, exception_stub_11
    dq exception_stub_12, exception_stub_13, exception_stub_14, exception_stub_15
    dq exception_stub_16, exception_stub_17, exception_stub_18, exception_stub_19
    dq exception_stub_20, exception_stub_21, exception_stub_22, exception_stub_23
    dq exception_stub_24, exception_stub_25, exception_stub_26, exception_stub_27
    dq exception_stub_28, exception_stub_29, exception_stub_30, exception_stub_31

section .note.GNU-stack noalloc noexec nowrite progbits
