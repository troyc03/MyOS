#ifndef MYOS_USER_API_H
#define MYOS_USER_API_H

#include <stdint.h>
#include <stddef.h>

/* Ring 3 ABI: RAX syscall number; RDI, RSI, RDX, R10, R8 arguments. */
enum {
    MYOS_SYS_WRITE = 1, MYOS_SYS_TICKS = 2, MYOS_SYS_UPTIME = 3,
    MYOS_SYS_CLEAR_TERMINAL = 4, MYOS_SYS_EXIT = 5, MYOS_SYS_SLEEP = 6,
    MYOS_SYS_KEY_POLL = 7, MYOS_SYS_MOUSE_GET = 8, MYOS_SYS_FB_INFO = 9,
    MYOS_SYS_FB_CLEAR = 10, MYOS_SYS_FB_RECT = 11, MYOS_SYS_FB_TEXT = 12
};

typedef struct {
    int32_t x, y, scroll;
    uint8_t left_button, right_button, middle_button;
} myos_mouse_state_t;

typedef struct {
    uint32_t width, height, pitch;
    uint8_t bpp, available, reserved[2];
} myos_framebuffer_info_t;

typedef struct {
    const char *text;
    uint64_t length;
    uint32_t x, y, color, scale;
} myos_text_request_t;

static inline int64_t myos_syscall5(uint64_t number, uint64_t a1, uint64_t a2,
                                    uint64_t a3, uint64_t a4, uint64_t a5)
{
    register uint64_t r10 __asm__("r10") = a4;
    register uint64_t r8 __asm__("r8") = a5;
    register uint64_t rax __asm__("rax") = number;
    __asm__ volatile ("int $0x80"
        : "+a"(rax)
        : "D"(a1), "S"(a2), "d"(a3), "r"(r10), "r"(r8)
        : "rcx", "r11", "memory", "cc");
    return (int64_t)rax;
}

static inline int64_t myos_write(const char *s, size_t n)
{ return myos_syscall5(MYOS_SYS_WRITE, (uintptr_t)s, n, 0, 0, 0); }
static inline uint64_t myos_ticks(void)
{ return (uint64_t)myos_syscall5(MYOS_SYS_TICKS, 0, 0, 0, 0, 0); }
static inline void myos_sleep(uint64_t ticks)
{ (void)myos_syscall5(MYOS_SYS_SLEEP, ticks, 0, 0, 0, 0); }
static inline int myos_key_poll(void)
{ return (int)myos_syscall5(MYOS_SYS_KEY_POLL, 0, 0, 0, 0, 0); }
static inline int myos_mouse_get(myos_mouse_state_t *state)
{ return (int)myos_syscall5(MYOS_SYS_MOUSE_GET, (uintptr_t)state, 0, 0, 0, 0); }
static inline int myos_framebuffer_info(myos_framebuffer_info_t *info)
{ return (int)myos_syscall5(MYOS_SYS_FB_INFO, (uintptr_t)info, 0, 0, 0, 0); }
static inline int myos_fb_clear(uint32_t color)
{ return (int)myos_syscall5(MYOS_SYS_FB_CLEAR, color, 0, 0, 0, 0); }
static inline int myos_fb_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color)
{ return (int)myos_syscall5(MYOS_SYS_FB_RECT, x, y, w, h, color); }
static inline int myos_fb_text(const myos_text_request_t *request)
{ return (int)myos_syscall5(MYOS_SYS_FB_TEXT, (uintptr_t)request, 0, 0, 0, 0); }
static inline void myos_exit(void)
{ (void)myos_syscall5(MYOS_SYS_EXIT, 0, 0, 0, 0, 0); for (;;) __asm__ volatile ("pause"); }

#endif
