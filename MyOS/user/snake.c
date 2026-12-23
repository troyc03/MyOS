#include <stdint.h>
#include "lib/syscall.h"

#define COLS 24
#define ROWS 14
#define MAX_CELLS (COLS * ROWS)
#define TIMER_HZ 100U

#define RGB(r,g,b) (((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b))
#define BG RGB(18,25,39)
#define PANEL RGB(31,41,58)
#define BOARD RGB(22,32,43)
#define WHITE RGB(238,242,247)
#define MUTED RGB(160,174,192)
#define GREEN RGB(65,190,125)
#define HEAD RGB(125,235,150)
#define RED RGB(225,80,85)
#define BLUE RGB(65,150,235)

static void draw_cell(uint32_t bx, uint32_t by, uint32_t cell,
                      int x, int y, uint32_t color)
{
    myos_framebuffer_rect(bx + (uint32_t)x * cell + 1,
                          by + (uint32_t)y * cell + 1,
                          cell - 2, cell - 2, color);
}

static void draw_scene(const int16_t sx[MAX_CELLS],
                       const int16_t sy[MAX_CELLS], uint32_t length,
                       int fx, int fy, uint32_t score, int paused, int over,
                       uint32_t sw, uint32_t sh, uint32_t cell)
{
    uint32_t bw = COLS * cell, bh = ROWS * cell;
    uint32_t bx = (sw - bw) / 2, by = 76;
    char score_text[24];
    unsigned n = 0;
    uint32_t value = score;
    if (!value) score_text[n++] = '0';
    while (value && n < sizeof(score_text) - 1) {
        score_text[n++] = (char)('0' + value % 10);
        value /= 10;
    }
    for (unsigned i = 0; i < n / 2; ++i) {
        char t = score_text[i]; score_text[i] = score_text[n - i - 1];
        score_text[n - i - 1] = t;
    }
    score_text[n] = 0;

    myos_framebuffer_clear(BG);
    myos_framebuffer_rect(0, sh - 30, sw, 30, RGB(12,18,29));
    myos_framebuffer_text(16, sh - 20, "MYOS  |  SNAKE", 14, MUTED, 1);
    myos_framebuffer_text(24, 25, "SCORE", 5, MUTED, 1);
    myos_framebuffer_text(80, 25, score_text, n, WHITE, 1);
    myos_framebuffer_text(sw > 400 ? sw - 240 : 150, 25,
                          "WASD MOVE  SPACE PAUSE  ESC EXIT", 31, MUTED, 1);
    myos_framebuffer_rect(bx - 3, by - 3, bw + 6, bh + 6, RGB(8,12,19));
    myos_framebuffer_rect(bx, by, bw, bh, BOARD);
    draw_cell(bx, by, cell, fx, fy, RED);
    for (uint32_t i = 0; i < length; ++i)
        draw_cell(bx, by, cell, sx[i], sy[i], i ? GREEN : HEAD);

    if (paused || over) {
        const char *message = over ? "GAME OVER - R RESTART" : "PAUSED - SPACE RESUME";
        myos_framebuffer_rect(bx + 12, by + bh / 2 - 18, bw - 24, 36, PANEL);
        myos_framebuffer_text(bx + 22, by + bh / 2 - 5, message,
                              over ? 21 : 21, WHITE, 1);
    }
}

static void reset_game(int16_t sx[MAX_CELLS], int16_t sy[MAX_CELLS],
                       uint32_t *length, int *dx, int *dy, int *fx, int *fy,
                       uint32_t *score, uint64_t seed)
{
    *length = 4; *dx = 1; *dy = 0; *score = 0;
    for (uint32_t i = 0; i < *length; ++i) {
        sx[i] = (int16_t)(8 - i); sy[i] = 7;
    }
    *fx = (int)((seed * 7 + 13) % COLS);
    *fy = (int)((seed * 3 + 5) % ROWS);
}

int main(void)
{
    myos_framebuffer_info_t info;
    if (myos_framebuffer_info(&info) < 0 || !info.available || info.width < 320 || info.height < 240) {
        myos_write("Snake: framebuffer unavailable or too small.\n", 45);
        return 1;
    }

    uint32_t cell = (info.width - 60) / COLS;
    uint32_t vertical = (info.height - 110) / ROWS;
    if (cell > vertical) cell = vertical;
    if (cell > 20) cell = 20;
    if (cell < 8) cell = 8;

    int16_t sx[MAX_CELLS], sy[MAX_CELLS];
    uint32_t length, score;
    int dx, dy, fx, fy, paused = 0, over = 0;
    reset_game(sx, sy, &length, &dx, &dy, &fx, &fy, &score,
               (uint64_t)myos_get_ticks());
    uint64_t next = (uint64_t)myos_get_ticks();
    draw_scene(sx, sy, length, fx, fy, score, paused, over,
               info.width, info.height, cell);

    for (;;) {
        int64_t key;
        while ((key = myos_key_poll()) >= 0) {
            char c = (char)key;
            if (c == 27) return 0;
            if ((c == 'w' || c == 'W') && dy != 1) { dx = 0; dy = -1; }
            else if ((c == 's' || c == 'S') && dy != -1) { dx = 0; dy = 1; }
            else if ((c == 'a' || c == 'A') && dx != 1) { dx = -1; dy = 0; }
            else if ((c == 'd' || c == 'D') && dx != -1) { dx = 1; dy = 0; }
            else if (c == ' ') paused = !paused;
            else if ((c == 'r' || c == 'R') && over) {
                reset_game(sx, sy, &length, &dx, &dy, &fx, &fy, &score,
                           (uint64_t)myos_get_ticks());
                paused = over = 0;
                next = (uint64_t)myos_get_ticks();
            }
        }

        uint64_t now = (uint64_t)myos_get_ticks();
        if (!paused && !over && now >= next) {
            next = now + 10;
            int nx = sx[0] + dx, ny = sy[0] + dy;
            if (nx < 0 || nx >= COLS || ny < 0 || ny >= ROWS) over = 1;
            for (uint32_t i = 0; i < length && !over; ++i)
                if (sx[i] == nx && sy[i] == ny) over = 1;

            if (!over) {
                int ate = nx == fx && ny == fy;
                if (ate && length < MAX_CELLS) { ++length; score += 10; }
                for (uint32_t i = length - 1; i > 0; --i) {
                    sx[i] = sx[i - 1]; sy[i] = sy[i - 1];
                }
                sx[0] = (int16_t)nx; sy[0] = (int16_t)ny;
                if (ate) {
                    fx = (int)((now * 13 + score * 3 + 7) % COLS);
                    fy = (int)((now * 5 + score + 2) % ROWS);
                }
            }
            draw_scene(sx, sy, length, fx, fy, score, paused, over,
                       info.width, info.height, cell);
        } else if (paused || over) {
            draw_scene(sx, sy, length, fx, fy, score, paused, over,
                       info.width, info.height, cell);
        }
        myos_sleep(1);
    }
}
