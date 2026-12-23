BITS 64

section .text.startup
global _start
extern main

_start:
    xor rbp, rbp
    call main
    mov edi, eax
    mov eax, 5
    int 0x80

.hang:
    ud2
    jmp .hang

section .note.GNU-stack noalloc noexec nowrite progbits
