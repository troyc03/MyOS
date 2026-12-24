#include <stdint.h>
#include <stddef.h>

#define SYS_WRITE 1
#define SYS_EXIT 2

static inline int64_t syscall3(uint64_t num, uint64_t a1, uint64_t a2, uint64_t a3) {
    int64_t ret;
    __asm__ volatile (
        "int $0x80" /* Replace with 'syscall' if you use MSR_LSTAR */
        : "=a"(ret)
        : "a"(num), "D"(a1), "S"(a2), "d"(a3)
        : "rcx", "r11", "memory"
    );
    return ret;
}

static size_t strlen(const char *s) {
    size_t len = 0;
    while (s[len]) len++;
    return len;
}

void _start(void) {
    const char *msg = "Hello from a real ELF64 binary loaded via Multiboot2!\n";
    syscall3(SYS_WRITE, 1, (uint64_t)msg, strlen(msg));
    syscall3(SYS_EXIT, 0, 0, 0);
    for (;;) {}
}