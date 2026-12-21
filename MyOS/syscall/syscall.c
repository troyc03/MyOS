#include <stdint.h>
#include <stddef.h>

#include "syscall.h"
#include "../kernel/terminal/terminal.h"
#include "../kernel/drivers/timer.h"
#include "../kernel/drivers/keyboard.h"
#include "../kernel/drivers/mouse.h"
#include "../kernel/graphics/framebuffer.h"
#include "../kernel/memory/vmm.h"
#include "../kernel/arch/x86_64/scheduler.h"

static int initialized;

typedef struct {
    uint32_t width, height, pitch;
    uint8_t bpp;
    uint8_t available;
    uint8_t reserved[2];
} user_framebuffer_info_t;

typedef struct {
    const char *text;
    uint64_t length;
    uint32_t x, y, color, scale;
} user_text_request_t;

static int user_range(uint64_t address, size_t length)
{
    return address != 0 && length != 0 &&
           vmm_user_range_valid(address, length);
}

void syscall_initialize(void) { initialized = 1; }
int syscall_is_initialized(void) { return initialized; }

int64_t syscall_dispatch(uint64_t number, uint64_t arg1, uint64_t arg2,
                         uint64_t arg3, uint64_t arg4, uint64_t arg5)
{
    if (!initialized) return -1;

    switch (number) {
    case SYS_WRITE: {
        const char *text = (const char *)(uintptr_t)arg1;
        size_t length = (size_t)arg2;
        if (length > 65536 || (length && !user_range(arg1, length))) return -1;
        for (size_t i = 0; i < length; ++i) terminal_putchar(text[i]);
        return (int64_t)length;
    }
    case SYS_GET_TICKS:
        return (int64_t)timer_get_ticks();
    case SYS_GET_UPTIME:
        return (int64_t)timer_get_uptime();
    case SYS_TERMINAL_CLEAR:
        terminal_clear();
        return 0;
    case SYS_EXIT:
        scheduler_exit_current();
        return 0;
    case SYS_SLEEP:
        if (arg1 > 0 && arg1 <= 3600000) {
            /* int 0x80 is an interrupt gate, so IF is clear on entry. */
            __asm__ volatile ("sti" ::: "memory");
            scheduler_sleep(arg1);
        }
        return 0;
    case SYS_KEY_POLL:
        if (!keyboard_has_input()) return -1;
        return (uint8_t)keyboard_read_char();
    case SYS_MOUSE_GET: {
        if (!user_range(arg1, sizeof(mouse_state_t))) return -1;
        mouse_state_t state;
        mouse_get_state(&state);
        *(mouse_state_t *)(uintptr_t)arg1 = state;
        return 0;
    }
    case SYS_FB_INFO: {
        if (!user_range(arg1, sizeof(user_framebuffer_info_t))) return -1;
        user_framebuffer_info_t info = {
            framebuffer_get_width(), framebuffer_get_height(),
            framebuffer_get_pitch(), framebuffer_get_bpp(),
            (uint8_t)framebuffer_is_available(), {0, 0}
        };
        *(user_framebuffer_info_t *)(uintptr_t)arg1 = info;
        return 0;
    }
    case SYS_FB_CLEAR:
        if (!framebuffer_is_available()) return -1;
        framebuffer_clear((uint32_t)arg1);
        return 0;
    case SYS_FB_RECT:
        if (!framebuffer_is_available() || arg1 > UINT32_MAX ||
            arg2 > UINT32_MAX || arg3 > UINT32_MAX ||
            arg4 > UINT32_MAX || arg5 > UINT32_MAX) return -1;
        framebuffer_draw_rectangle((uint32_t)arg1, (uint32_t)arg2,
            (uint32_t)arg3, (uint32_t)arg4, (uint32_t)arg5);
        return 0;
    case SYS_FB_TEXT: {
        if (!framebuffer_is_available() ||
            !user_range(arg1, sizeof(user_text_request_t))) return -1;
        user_text_request_t request =
            *(const user_text_request_t *)(uintptr_t)arg1;
        if (!request.text || request.length == 0 || request.length > 256 ||
            request.scale == 0 || request.scale > 8 ||
            !user_range((uint64_t)(uintptr_t)request.text, (size_t)request.length))
            return -1;
        char text[257];
        for (size_t i = 0; i < (size_t)request.length; ++i)
            text[i] = request.text[i];
        text[request.length] = '\0';
        framebuffer_draw_text(request.x, request.y, text, request.color, request.scale);
        return (int64_t)request.length;
    }
    default:
        return -1;
    }
}
