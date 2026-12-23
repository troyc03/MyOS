BITS 64

section .rodata.user_demo align=16

global user_demo_start
global user_demo_end

user_demo_start:
    mov eax, 1
    mov rdi, 0x8000003000
    mov esi, 1
    int 0x80
    cmp rax, -1
    jne .pointer_check_failed

    mov eax, 8
    mov rdi, 0x8000003000
    int 0x80
    cmp rax, -1
    jne .pointer_check_failed

    mov eax, 1
    lea rdi, [rel user_demo_success]
    mov esi, user_demo_success_end - user_demo_success
    int 0x80

    mov eax, 5
    int 0x80
    ud2

.pointer_check_failed:
    mov eax, 1
    lea rdi, [rel user_demo_failure]
    mov esi, user_demo_failure_end - user_demo_failure
    int 0x80
    mov eax, 5
    int 0x80
    ud2

user_demo_success:
    db "Ring 3: SYS_WRITE and MOUSE_GET reject bad pointers.", 10
user_demo_success_end:
user_demo_failure:
    db "Ring 3: invalid user pointer was not rejected.", 10
user_demo_failure_end:
user_demo_end:

section .note.GNU-stack noalloc noexec nowrite progbits
