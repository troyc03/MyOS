#include "syscall.h"

#define SYS_WRITE          1
#define SYS_GET_TICKS      2
#define SYS_GET_UPTIME     3
#define SYS_TERMINAL_CLEAR 4
#define SYS_EXIT           5
#define SYS_SLEEP          6
#define SYS_KEY_POLL       7
#define SYS_MOUSE_GET      8
#define SYS_FB_INFO        9
#define SYS_FB_CLEAR       10
#define SYS_FB_RECT        11
#define SYS_FB_TEXT        12

typedef struct {
    const char *text;
    uint64_t length;
    uint32_t x, y, color, scale;
} framebuffer_text_request_t;

static int64_t syscall5(uint64_t number, uint64_t a1, uint64_t a2,
                        uint64_t a3, uint64_t a4, uint64_t a5)
{
    register uint64_t r10 __asm__("r10") = a4;
    register uint64_t r8 __asm__("r8") = a5;
    int64_t result;
    __asm__ volatile (
        "int $0x80"
        : "=a"(result)
        : "0"(number), "D"(a1), "S"(a2), "d"(a3), "r"(r10), "r"(r8)
        : "rcx", "r11", "memory"
    );
    return result;
}

int64_t myos_write(const char *text, size_t length)
{
    return syscall5(SYS_WRITE, (uint64_t)(uintptr_t)text, length, 0, 0, 0);
}

int64_t myos_get_ticks(void)
{
    return syscall5(SYS_GET_TICKS, 0, 0, 0, 0, 0);
}

int64_t myos_get_uptime(void)
{
    return syscall5(SYS_GET_UPTIME, 0, 0, 0, 0, 0);
}

int64_t myos_terminal_clear(void)
{
    return syscall5(SYS_TERMINAL_CLEAR, 0, 0, 0, 0, 0);
}

int64_t myos_sleep(uint64_t ticks)
{
    return syscall5(SYS_SLEEP, ticks, 0, 0, 0, 0);
}

int64_t myos_key_poll(void)
{
    return syscall5(SYS_KEY_POLL, 0, 0, 0, 0, 0);
}

int64_t myos_mouse_get(myos_mouse_state_t *state)
{
    return syscall5(SYS_MOUSE_GET, (uint64_t)(uintptr_t)state, 0, 0, 0, 0);
}

int64_t myos_framebuffer_info(myos_framebuffer_info_t *info)
{
    return syscall5(SYS_FB_INFO, (uint64_t)(uintptr_t)info, 0, 0, 0, 0);
}

int64_t myos_framebuffer_clear(uint32_t color)
{
    return syscall5(SYS_FB_CLEAR, color, 0, 0, 0, 0);
}

int64_t myos_framebuffer_rect(uint32_t x, uint32_t y,
                              uint32_t width, uint32_t height,
                              uint32_t color)
{
    return syscall5(SYS_FB_RECT, x, y, width, height, color);
}

int64_t myos_framebuffer_text(uint32_t x, uint32_t y, const char *text,
                              uint64_t length, uint32_t color, uint32_t scale)
{
    framebuffer_text_request_t request = { text, length, x, y, color, scale };
    return syscall5(SYS_FB_TEXT, (uint64_t)(uintptr_t)&request, 0, 0, 0, 0);
}

_Noreturn void myos_exit(int status)
{
    (void)syscall5(SYS_EXIT, (uint64_t)(uint32_t)status, 0, 0, 0, 0);
    for (;;) __asm__ volatile ("ud2");
}
