#ifndef MYOS_USER_SYSCALL_H
#define MYOS_USER_SYSCALL_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    int32_t x;
    int32_t y;
    int32_t scroll;
    uint8_t left_button;
    uint8_t right_button;
    uint8_t middle_button;
} myos_mouse_state_t;

typedef struct {
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    uint8_t bpp;
    uint8_t available;
    uint8_t reserved[2];
} myos_framebuffer_info_t;

int64_t myos_write(const char *text, size_t length);
int64_t myos_get_ticks(void);
int64_t myos_get_uptime(void);
int64_t myos_terminal_clear(void);
int64_t myos_sleep(uint64_t ticks);
int64_t myos_key_poll(void);
int64_t myos_mouse_get(myos_mouse_state_t *state);
int64_t myos_framebuffer_info(myos_framebuffer_info_t *info);
int64_t myos_framebuffer_clear(uint32_t color);
int64_t myos_framebuffer_rect(uint32_t x, uint32_t y,
                              uint32_t width, uint32_t height,
                              uint32_t color);
int64_t myos_framebuffer_text(uint32_t x, uint32_t y, const char *text,
                              uint64_t length, uint32_t color, uint32_t scale);
_Noreturn void myos_exit(int status);

#endif
