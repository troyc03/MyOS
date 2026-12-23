#include <stdint.h>
#include "lib/syscall.h"

#define TIMER_HZ 100U
#define RGB(r,g,b) (((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b))
#define BG RGB(18,25,39)
#define PANEL RGB(31,41,58)
#define WHITE RGB(238,242,247)
#define MUTED RGB(160,174,192)
#define GREEN RGB(65,190,125)
#define RED RGB(225,80,85)
#define BLUE RGB(65,150,235)

static void two_digits(char *out, uint64_t value)
{
    out[0] = (char)('0' + (value / 10) % 10);
    out[1] = (char)('0' + value % 10);
}

static void draw(uint32_t width, uint32_t height, uint64_t elapsed, int running)
{
    uint64_t centis = elapsed * 100 / TIMER_HZ;
    uint64_t seconds = centis / 100;
    char display[24];
    two_digits(display, seconds / 3600);
    display[2] = ':';
    two_digits(display + 3, (seconds / 60) % 60);
    display[5] = ':';
    two_digits(display + 6, seconds % 60);
    display[8] = '.';
    two_digits(display + 9, centis % 100);
    display[11] = 0;

    myos_framebuffer_clear(BG);
    myos_framebuffer_rect(0, height - 30, width, 30, RGB(12,18,29));
    myos_framebuffer_text(16, height - 20, "MYOS  |  STOPWATCH", 18, MUTED, 1);
    myos_framebuffer_text(30, 55, "ELAPSED TIME", 12, MUTED, 1);
    myos_framebuffer_rect(24, height / 2 - 52, width - 48, 100, PANEL);
    myos_framebuffer_text(width / 2 - 105, height / 2 - 8,
                          display, 11, WHITE, 3);

    uint32_t button_y = height / 2 + 75;
    myos_framebuffer_rect(width / 2 - 145, button_y, 120, 42,
                          running ? RED : GREEN);
    myos_framebuffer_rect(width / 2 + 25, button_y, 120, 42, BLUE);
    myos_framebuffer_text(width / 2 - 117, button_y + 16,
                          running ? "PAUSE" : "START", running ? 5 : 5, WHITE, 1);
    myos_framebuffer_text(width / 2 + 62, button_y + 16, "RESET", 5, WHITE, 1);
    myos_framebuffer_text(24, height - 55,
                          "SPACE START/PAUSE   R RESET   ESC EXIT", 39, MUTED, 1);
}

int main(void)
{
    myos_framebuffer_info_t info;
    if (myos_framebuffer_info(&info) < 0 || !info.available ||
        info.width < 320 || info.height < 240) {
        myos_write("Stopwatch: framebuffer unavailable or too small.\n", 50);
        return 1;
    }

    uint64_t accumulated = 0, started = 0, last_draw = (uint64_t)-1;
    int running = 0;
    myos_mouse_state_t mouse, previous = {0};
    draw(info.width, info.height, 0, running);

    for (;;) {
        int64_t key;
        while ((key = myos_key_poll()) >= 0) {
            char c = (char)key;
            if (c == 27) return 0;
            if (c == ' ') {
                uint64_t now = (uint64_t)myos_get_ticks();
                if (running) { accumulated += now - started; running = 0; }
                else { started = now; running = 1; }
            } else if (c == 'r' || c == 'R') {
                accumulated = 0; running = 0;
            }
        }

        if (myos_mouse_get(&mouse) == 0 && mouse.left_button && !previous.left_button) {
            uint32_t y = info.height / 2 + 75;
            uint32_t x = (uint32_t)(mouse.x < 0 ? 0 : mouse.x);
            uint32_t py = (uint32_t)(mouse.y < 0 ? 0 : mouse.y);
            if (py >= y && py < y + 42) {
                uint64_t now = (uint64_t)myos_get_ticks();
                if (x >= info.width / 2 - 145 && x < info.width / 2 - 25) {
                    if (running) { accumulated += now - started; running = 0; }
                    else { started = now; running = 1; }
                } else if (x >= info.width / 2 + 25 && x < info.width / 2 + 145) {
                    accumulated = 0; running = 0;
                }
            }
        }
        previous = mouse;

        uint64_t now = (uint64_t)myos_get_ticks();
        if (last_draw == (uint64_t)-1 || now - last_draw >= 5) {
            draw(info.width, info.height,
                 accumulated + (running ? now - started : 0), running);
            last_draw = now;
        }
        myos_sleep(1);
    }
}
