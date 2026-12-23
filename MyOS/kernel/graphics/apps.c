#include <stdint.h>
#include <stddef.h>

#include "apps.h"
#include "framebuffer.h"
#include "terminal/terminal.h"
#include "drivers/keyboard.h"
#include "drivers/mouse.h"
#include "drivers/timer.h"
#include "arch/x86_64/scheduler.h"
#include "memory/pmm.h"
#include "fs/vfs.h"

static int window_open;
static const char *active_name;
static uint32_t win_x, win_y, win_w, win_h;

#define COLOR(r,g,b) (((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b))
#define BG          COLOR(18, 25, 39)
#define PANEL       COLOR(31, 41, 58)
#define TITLE       COLOR(35, 52, 76)
#define WHITE       COLOR(238, 242, 247)
#define MUTED       COLOR(160, 174, 192)
#define ACCENT      COLOR(65, 150, 235)
#define GREEN       COLOR(65, 190, 125)
#define RED         COLOR(225, 80, 85)
#define BLACK       COLOR(10, 14, 22)

#define SNAKE_COLS 24
#define SNAKE_ROWS 14
#define SNAKE_MAX  (SNAKE_COLS * SNAKE_ROWS)
#define SNAKE_CELL_SIZE 14
#define SNAKE_BOARD_COLOR COLOR(22, 32, 43)
#define SNAKE_HEAD_COLOR COLOR(125, 235, 150)

static void number_string(uint64_t value, char *out)
{
    char tmp[24]; unsigned n = 0;
    if (!value) tmp[n++] = '0';
    while (value && n < sizeof(tmp)) { tmp[n++] = (char)('0' + value % 10); value /= 10; }
    unsigned i = 0;
    while (n) out[i++] = tmp[--n];
    out[i] = '\0';
}

static void draw_base(const char *title)
{
    uint32_t sw = framebuffer_get_width(), sh = framebuffer_get_height();
    framebuffer_clear(BG);
    /* Desktop accent bands. */
    framebuffer_draw_rectangle(0, sh - 34, sw, 34, COLOR(12, 18, 29));
    framebuffer_draw_rectangle(0, sh - 34, sw, 1, COLOR(48, 65, 87));
    framebuffer_draw_text(16, sh - 23, "MYOS DESKTOP", MUTED, 1);

    win_w = sw > 700 ? 560 : sw - 40;
    win_h = sh > 520 ? 390 : sh - 80;
    if (win_w < 360) win_w = sw;
    if (win_h < 250) win_h = sh;
    win_x = (sw - win_w) / 2;
    win_y = (sh - win_h) / 2;

    framebuffer_draw_rectangle(win_x + 5, win_y + 6, win_w, win_h, BLACK);
    framebuffer_draw_rectangle(win_x, win_y, win_w, win_h, PANEL);
    framebuffer_draw_rectangle(win_x, win_y, win_w, 32, TITLE);
    framebuffer_draw_text(win_x + 14, win_y + 12, title, WHITE, 1);
    framebuffer_draw_rectangle(win_x + win_w - 27, win_y + 7, 18, 18, RED);
    framebuffer_draw_text(win_x + win_w - 22, win_y + 12, "X", WHITE, 1);
}

static int close_clicked(const mouse_state_t *m, uint8_t was_down)
{
    return m->left_button && !was_down && m->x >= (int32_t)(win_x + win_w - 30) &&
           m->x < (int32_t)(win_x + win_w - 5) && m->y >= (int32_t)win_y &&
           m->y < (int32_t)(win_y + 32);
}

static void draw_mouse_cursor(void)
{
    mouse_state_t m;
    mouse_get_state(&m);
    if (m.x < 0 || m.y < 0) return;
    framebuffer_draw_rectangle((uint32_t)m.x - (m.x > 0), (uint32_t)m.y, 9, 1, BLACK);
    framebuffer_draw_rectangle((uint32_t)m.x, (uint32_t)m.y - (m.y > 0), 1, 9, BLACK);
    framebuffer_draw_rectangle((uint32_t)m.x + 1, (uint32_t)m.y, 7, 1, WHITE);
    framebuffer_draw_rectangle((uint32_t)m.x, (uint32_t)m.y + 1, 1, 7, WHITE);
}

static void wait_for_tick(uint64_t target)
{
    while (timer_get_ticks() < target) {
        if (keyboard_has_input()) return;
        scheduler_idle_begin();
        __asm__ volatile ("hlt");
        scheduler_idle_end();
    }
}

static void draw_snake_score(uint32_t score)
{
    char buf[24];
    framebuffer_draw_rectangle(win_x + 65, win_y + 46, 50, 12, PANEL);
    number_string(score, buf);
    framebuffer_draw_text(win_x + 65, win_y + 48, buf, WHITE, 1);
}

static void draw_snake_status(int paused, int over)
{
    uint32_t x = win_x + 80;
    uint32_t y = win_y + win_h - 55;
    uint32_t width = win_w - 160;

    framebuffer_draw_rectangle(x, y, width, 30, PANEL);

    if (paused || over)
    {
        const char *message = over
            ? "GAME OVER - R RESTART"
            : "PAUSED - SPACE TO RESUME";
        framebuffer_draw_rectangle(x, y, width, 30, TITLE);
        framebuffer_draw_text(x + 20, y + 10, message, WHITE, 1);
    }
}

static void draw_snake_cell(uint32_t bx, uint32_t by, int x, int y, uint32_t color)
{
    framebuffer_draw_rectangle(
        bx + (uint32_t)x * SNAKE_CELL_SIZE + 1,
        by + (uint32_t)y * SNAKE_CELL_SIZE + 1,
        SNAKE_CELL_SIZE - 2,
        SNAKE_CELL_SIZE - 2,
        color
    );
}

static void draw_snake_board(
    const int16_t sx[SNAKE_MAX],
    const int16_t sy[SNAKE_MAX],
    uint32_t length,
    int food_x,
    int food_y
)
{
    uint32_t board_width = SNAKE_COLS * SNAKE_CELL_SIZE;
    uint32_t board_height = SNAKE_ROWS * SNAKE_CELL_SIZE;
    uint32_t bx = win_x + (win_w - board_width) / 2;
    uint32_t by = win_y + 78;

    framebuffer_draw_rectangle(bx - 2, by - 2, board_width + 4, board_height + 4, BLACK);
    framebuffer_draw_rectangle(bx, by, board_width, board_height, SNAKE_BOARD_COLOR);
    draw_snake_cell(bx, by, food_x, food_y, RED);

    for (uint32_t i = 0; i < length; ++i)
    {
        draw_snake_cell(
            bx,
            by,
            sx[i],
            sy[i],
            i == 0 ? SNAKE_HEAD_COLOR : GREEN
        );
    }
}

static void draw_snake_scene(
    const int16_t sx[SNAKE_MAX],
    const int16_t sy[SNAKE_MAX],
    uint32_t length,
    int food_x,
    int food_y,
    uint32_t score,
    int paused,
    int over
)
{
    draw_snake_score(score);
    draw_snake_board(sx, sy, length, food_x, food_y);
    draw_snake_status(paused, over);
}

static void snake_reset(int16_t sx[SNAKE_MAX], int16_t sy[SNAKE_MAX], uint32_t *length,
                        int *dx, int *dy, int *fx, int *fy, uint32_t *score)
{
    *length = 4; *dx = 1; *dy = 0; *score = 0;
    for (uint32_t i = 0; i < *length; ++i) { sx[i] = (int16_t)(8 - i); sy[i] = 7; }
    uint64_t t = timer_get_ticks(); *fx = (int)((t * 7 + 13) % SNAKE_COLS); *fy = (int)((t * 3 + 5) % SNAKE_ROWS);
}

void apps_launch_snake(void)
{
    if (!framebuffer_is_available()) return;
    int16_t sx[SNAKE_MAX], sy[SNAKE_MAX];
    uint32_t length, score; int dx, dy, fx, fy, paused = 0, over = 0;
    snake_reset(sx, sy, &length, &dx, &dy, &fx, &fy, &score);
    window_open = 1; active_name = "snake";
    draw_base("SNAKE");
    framebuffer_draw_text(win_x + 20, win_y + 48, "SCORE", MUTED, 1);
    framebuffer_draw_text(win_x + 180, win_y + 48, "W A S D MOVE   ESC CLOSE", MUTED, 1);
    draw_snake_scene(sx, sy, length, fx, fy, score, paused, over);
    draw_mouse_cursor();

    uint64_t next = timer_get_ticks(); uint8_t old_left = 0;
    for (;;) {
        mouse_state_t mouse; mouse_get_state(&mouse);
        if (close_clicked(&mouse, old_left)) break;
        old_left = mouse.left_button;
        while (keyboard_has_input()) {
            char c = keyboard_read_char();
            if (c == 27) goto done;
            if (c == 'w' && dy != 1) { dx = 0; dy = -1; }
            else if (c == 's' && dy != -1) { dx = 0; dy = 1; }
            else if (c == 'a' && dx != 1) { dx = -1; dy = 0; }
            else if (c == 'd' && dx != -1) { dx = 1; dy = 0; }
            else if (c == ' ')
            {
                paused = !paused;
                draw_snake_status(paused, over);
            }
            else if ((c == 'r' || c == 'R') && over)
            {
                snake_reset(sx, sy, &length, &dx, &dy, &fx, &fy, &score);
                over = paused = 0;
                draw_snake_scene(sx, sy, length, fx, fy, score, paused, over);
            }
        }
        uint64_t now = timer_get_ticks();
        if (!paused && !over && now >= next) {
            next = now + 10;
            int nx = sx[0] + dx, ny = sy[0] + dy;
            if (nx < 0 || nx >= SNAKE_COLS || ny < 0 || ny >= SNAKE_ROWS) over = 1;
            for (uint32_t i = 0; i < length && !over; ++i)
                if (sx[i] == nx && sy[i] == ny) over = 1;
            if (over)
            {
                draw_snake_status(paused, over);
            }
            else
            {
                int old_head_x = sx[0], old_head_y = sy[0];
                int old_tail_x = sx[length - 1], old_tail_y = sy[length - 1];
                int ate_food = nx == fx && ny == fy;
                int grew = ate_food && length < SNAKE_MAX;

                if (grew) {
                    ++length;
                    score += 10;
                    fx = (int)((now * 13 + score * 3 + 7) % SNAKE_COLS);
                    fy = (int)((now * 5 + score + 2) % SNAKE_ROWS);
                }

                uint32_t board_width = SNAKE_COLS * SNAKE_CELL_SIZE;
                uint32_t bx = win_x + (win_w - board_width) / 2;
                uint32_t by = win_y + 78;
                if (!grew)
                    draw_snake_cell(bx, by, old_tail_x, old_tail_y, SNAKE_BOARD_COLOR);

                for (uint32_t i = length - 1; i > 0; --i) { sx[i] = sx[i - 1]; sy[i] = sy[i - 1]; }
                sx[0] = (int16_t)nx; sy[0] = (int16_t)ny;

                draw_snake_cell(bx, by, old_head_x, old_head_y, GREEN);
                draw_snake_cell(bx, by, nx, ny, SNAKE_HEAD_COLOR);

                if (grew)
                {
                    draw_snake_cell(bx, by, fx, fy, RED);
                    draw_snake_score(score);
                }
            }
            draw_mouse_cursor();
        }
        wait_for_tick(timer_get_ticks() + 1);
    }
done:
    window_open = 0; active_name = 0;
    terminal_redraw();
}

static void draw_stopwatch_controls(int running)
{
    framebuffer_draw_rectangle(win_x + 70, win_y + 230, 110, 34, running ? RED : GREEN);
    framebuffer_draw_rectangle(win_x + 205, win_y + 230, 110, 34, ACCENT);
    framebuffer_draw_text(win_x + 88, win_y + 243, running ? "PAUSE" : "START", WHITE, 1);
    framebuffer_draw_text(win_x + 228, win_y + 243, "RESET", WHITE, 1);
}

static void draw_stopwatch_layout(int running)
{
    draw_base("STOPWATCH");
    framebuffer_draw_text(win_x + 25, win_y + 58, "ELAPSED TIME", MUTED, 1);
    draw_stopwatch_controls(running);
    framebuffer_draw_text(win_x + 75, win_y + win_h - 48, "SPACE START PAUSE   R RESET   ESC CLOSE", MUTED, 1);
}

static void draw_stopwatch_time(uint64_t elapsed)
{
    char h[24], m[24], s[24], cs[24];
    uint64_t centis = elapsed / (TIMER_FREQUENCY / 100 ? TIMER_FREQUENCY / 100 : 1);
    uint64_t seconds = centis / 100;
    number_string(seconds / 3600, h); number_string((seconds / 60) % 60, m);
    number_string(seconds % 60, s); number_string(centis % 100, cs);
    char display[64]; unsigned p = 0;
    const char *parts[4] = {h, m, s, cs};
    for (unsigned k = 0; k < 4; ++k) {
        const char *q = parts[k]; while (*q) display[p++] = *q++;
        if (k == 0 || k == 1) display[p++] = ':';
        else if (k == 2) display[p++] = '.';
    }
    display[p] = '\0';

    framebuffer_draw_rectangle(win_x + 60, win_y + 135, win_w - 120, 40, PANEL);
    framebuffer_draw_text(win_x + 70, win_y + 145, display, WHITE, 3);
}

void apps_launch_stopwatch(void)
{
    if (!framebuffer_is_available()) return;
    window_open = 1; active_name = "stopwatch";
    uint64_t accumulated = 0, started = 0;
    int running = 0; uint8_t old_left = 0;
    uint64_t last_draw = (uint64_t)-1;
    draw_stopwatch_layout(running);
    draw_stopwatch_time(0);
    draw_mouse_cursor();
    for (;;) {
        mouse_state_t mouse; mouse_get_state(&mouse);
        if (close_clicked(&mouse, old_left)) break;
        int was_running = running;
        if (mouse.left_button && !old_left) {
            uint32_t mx = (uint32_t)mouse.x, my = (uint32_t)mouse.y;
            if (my >= win_y + 230 && my < win_y + 264) {
                if (mx >= win_x + 70 && mx < win_x + 180) {
                    if (running) { accumulated += timer_get_ticks() - started; running = 0; }
                    else { started = timer_get_ticks(); running = 1; }
                } else if (mx >= win_x + 205 && mx < win_x + 315) {
                    accumulated = 0; running = 0;
                }
            }
        }
        old_left = mouse.left_button;
        while (keyboard_has_input()) {
            char c = keyboard_read_char();
            if (c == 27) goto done;
            if (c == ' ') {
                if (running) { accumulated += timer_get_ticks() - started; running = 0; }
                else { started = timer_get_ticks(); running = 1; }
            } else if (c == 'r' || c == 'R') { accumulated = 0; running = 0; }
        }
        if (running != was_running)
            draw_stopwatch_controls(running);
        uint64_t now = timer_get_ticks();
        if (last_draw == (uint64_t)-1 || now - last_draw >= 5) {
            uint64_t elapsed = accumulated + (running ? now - started : 0);
            draw_stopwatch_time(elapsed);
            draw_mouse_cursor();
            last_draw = now;
        }
        wait_for_tick(now + 1);
    }
done:
    window_open = 0; active_name = 0;
    terminal_redraw();
}



#define FM_MAX_ENTRIES VFS_MAX_FILES
#define FM_VISIBLE_ROWS 12

static vfs_dirent_t fm_entries[FM_MAX_ENTRIES];
static uint32_t fm_count;
static uint32_t fm_selected;
static char fm_path[VFS_PATH_MAX + 1];

static void fm_copy(char *dst, const char *src, uint32_t cap)
{
    uint32_t i = 0;
    while (i + 1 < cap && src[i]) { dst[i] = src[i]; ++i; }
    dst[i] = '\0';
}

static void fm_join_path(char *out, const char *name)
{
    uint32_t n = 0;
    while (fm_path[n] && n < VFS_PATH_MAX) { out[n] = fm_path[n]; ++n; }
    if (n > 1 && n < VFS_PATH_MAX) out[n++] = '/';
    uint32_t i = 0;
    while (name[i] && n < VFS_PATH_MAX) out[n++] = name[i++];
    out[n] = '\0';
}

static void fm_refresh(void)
{
    fm_count = 0;
    fm_selected = 0;
    int fd = vfs_open(fm_path, VFS_READ);
    if (fd < 0) return;
    while (fm_count < FM_MAX_ENTRIES &&
           vfs_readdir(fd, fm_count, &fm_entries[fm_count]) > 0)
        ++fm_count;
    vfs_close(fd);
}

static void fm_draw(void)
{
    draw_base("MYOS FILE MANAGER");
    framebuffer_draw_text(win_x + 20, win_y + 45, "LOCATION", MUTED, 1);
    framebuffer_draw_text(win_x + 90, win_y + 45, fm_path, WHITE, 1);
    framebuffer_draw_rectangle(win_x + 18, win_y + 65, win_w - 36, 1, TITLE);
    framebuffer_draw_text(win_x + 30, win_y + 75, "NAME", MUTED, 1);
    framebuffer_draw_text(win_x + 370, win_y + 75, "TYPE", MUTED, 1);
    framebuffer_draw_text(win_x + 445, win_y + 75, "SIZE", MUTED, 1);

    uint32_t first = fm_selected >= FM_VISIBLE_ROWS ? fm_selected - FM_VISIBLE_ROWS + 1 : 0;
    for (uint32_t row = 0; row < FM_VISIBLE_ROWS; ++row) {
        uint32_t index = first + row;
        uint32_t y = win_y + 98 + row * 19;
        if (index >= fm_count) break;
        if (index == fm_selected)
            framebuffer_draw_rectangle(win_x + 22, y - 3, win_w - 44, 17, TITLE);
        framebuffer_draw_text(win_x + 30, y, fm_entries[index].name,
                              index == fm_selected ? WHITE : MUTED, 1);
        framebuffer_draw_text(win_x + 370, y,
            fm_entries[index].type == VFS_TYPE_DIRECTORY ? "<DIR>" : "FILE",
            fm_entries[index].type == VFS_TYPE_DIRECTORY ? ACCENT : MUTED, 1);
        char size[24];
        number_string(fm_entries[index].size, size);
        framebuffer_draw_text(win_x + 445, y, size, MUTED, 1);
    }
    if (!fm_count)
        framebuffer_draw_text(win_x + 40, win_y + 112, "This directory is empty.", MUTED, 1);
    framebuffer_draw_rectangle(win_x + 18, win_y + win_h - 53, win_w - 36, 1, TITLE);
    framebuffer_draw_text(win_x + 25, win_y + win_h - 40,
        "UP/DOWN SELECT  ENTER OPEN  BACKSPACE UP  R REFRESH  ESC CLOSE", MUTED, 1);
    draw_mouse_cursor();
}

static void fm_preview_file(const char *path)
{
    char data[VFS_FILE_CAPACITY + 1];
    int fd = vfs_open(path, VFS_READ);
    if (fd < 0) return;
    int32_t count = vfs_read(fd, data, VFS_FILE_CAPACITY);
    vfs_close(fd);
    if (count < 0) return;
    data[count] = '\0';

    draw_base("FILE PREVIEW");
    framebuffer_draw_text(win_x + 20, win_y + 45, path, ACCENT, 1);
    if (!count) {
        framebuffer_draw_text(win_x + 20, win_y + 75, "(empty file)", MUTED, 1);
    } else {
        uint32_t x = win_x + 20, y = win_y + 72;
        for (int32_t i = 0; i < count && y < win_y + win_h - 45; ++i) {
            if (data[i] == '\n' || x > win_x + win_w - 35) {
                x = win_x + 20; y += 12;
                if (data[i] == '\n') continue;
            }
            char one[2] = { data[i], '\0' };
            framebuffer_draw_text(x, y, one, WHITE, 1);
            x += 8;
        }
    }
    framebuffer_draw_text(win_x + 20, win_y + win_h - 30, "ESC OR ENTER TO RETURN", MUTED, 1);
    while (1) {
        if (keyboard_has_input()) {
            char c = keyboard_read_char();
            if (c == 27 || c == '\n') return;
        }
        wait_for_tick(timer_get_ticks() + 1);
    }
}

void apps_launch_file_manager(void)
{
    if (!framebuffer_is_available()) return;
    fm_copy(fm_path, "/", sizeof(fm_path));
    fm_refresh();
    window_open = 1;
    active_name = "file manager";
    uint8_t old_left = 0;
    fm_draw();

    for (;;) {
        mouse_state_t mouse;
        mouse_get_state(&mouse);
        if (close_clicked(&mouse, old_left)) break;
        old_left = mouse.left_button;
        while (keyboard_has_input()) {
            char c = keyboard_read_char();
            if (c == 27) goto fm_done;
            if (c == 'r' || c == 'R') { fm_refresh(); fm_draw(); }
            else if (c == 'w' || c == 'W' || c == 'k') {
                if (fm_selected) --fm_selected;
                fm_draw();
            } else if (c == 's' || c == 'S' || c == 'j') {
                if (fm_selected + 1 < fm_count) ++fm_selected;
                fm_draw();
            } else if (c == '\b') {
                if (fm_path[0] && fm_path[1]) {
                    uint32_t n = 0;
                    while (fm_path[n]) ++n;
                    while (n > 1 && fm_path[n - 1] != '/') --n;
                    if (n > 1) --n;
                    fm_path[n] = '\0';
                    fm_refresh(); fm_draw();
                }
            } else if (c == '\n' && fm_selected < fm_count) {
                char path[VFS_PATH_MAX + 1];
                fm_join_path(path, fm_entries[fm_selected].name);
                if (fm_entries[fm_selected].type == VFS_TYPE_DIRECTORY) {
                    fm_copy(fm_path, path, sizeof(fm_path));
                    fm_refresh(); fm_draw();
                } else {
                    fm_preview_file(path);
                    fm_draw();
                }
            }
        }
        wait_for_tick(timer_get_ticks() + 1);
    }
fm_done:
    window_open = 0;
    active_name = 0;
    terminal_redraw();
}

#define CPU_GRAPH_SAMPLES 32
#define CPU_GRAPH_INTERVAL 10

static void draw_history_graph(const uint16_t samples[CPU_GRAPH_SAMPLES],
                               uint16_t percentage_tenths, uint32_t graph_y,
                               uint32_t graph_height, uint32_t bar_color)
{
    char label[16];
    uint32_t gx = win_x + 34, gy = graph_y;
    uint32_t gw = win_w - 68, gh = graph_height;
    uint32_t bottom = gy + gh;
    framebuffer_draw_rectangle(gx, gy, gw, gh, COLOR(15, 23, 35));
    for (uint32_t level = 25; level <= 100; level += 25)
        framebuffer_draw_rectangle(gx, bottom - (gh * level) / 100, gw, 1, COLOR(48, 61, 78));

    uint32_t slot_width = gw / CPU_GRAPH_SAMPLES;
    if (slot_width < 2) slot_width = 2;
    uint32_t bar_width = slot_width > 3 ? slot_width - 3 : 1;
    for (uint32_t i = 0; i < CPU_GRAPH_SAMPLES; ++i) {
        uint32_t height = ((uint32_t)samples[i] * gh) / 1000;
        if (height == 0 && samples[i]) height = 1;
        if (height > gh) height = gh;
        if (!height) continue;
        framebuffer_draw_rectangle(gx + i * slot_width + 1, bottom - height,
            bar_width, height, samples[i] >= 800 ? RED : bar_color);
    }

    framebuffer_draw_rectangle(gx, bottom, gw, 1, MUTED);
    framebuffer_draw_text(gx, gy - 12, "100%", MUTED, 1);
    framebuffer_draw_text(gx, gy + gh / 2 - 4, "50%", MUTED, 1);
    framebuffer_draw_text(gx, bottom + 2, "0%", MUTED, 1);
    number_string(percentage_tenths / 10, label);
    size_t n = 0;
    while (label[n]) ++n;
    label[n++] = '.';
    label[n++] = (char)('0' + percentage_tenths % 10);
    label[n++] = '%';
    label[n] = '\0';
    framebuffer_draw_rectangle(win_x + win_w - 72, gy - 14, 50, 12, PANEL);
    framebuffer_draw_text(win_x + win_w - 69, gy - 13, label, bar_color, 1);
}

static void dashboard_draw_stats(void)
{
    char value[24];
    uint64_t uptime = timer_get_uptime();
    uint64_t total_mb = pmm_get_total_memory() / (1024 * 1024);
    uint64_t free_mb = pmm_get_free_memory() / (1024 * 1024);
    size_t tasks = scheduler_get_task_count();

    framebuffer_draw_rectangle(win_x + 22, win_y + 48, win_w - 44, 60, PANEL);
    framebuffer_draw_text(win_x + 28, win_y + 53, "UPTIME", MUTED, 1);
    number_string(uptime / 3600, value);
    framebuffer_draw_text(win_x + 28, win_y + 72, value, WHITE, 1);
    framebuffer_draw_text(win_x + 28, win_y + 84, "HOURS", MUTED, 1);

    framebuffer_draw_text(win_x + 150, win_y + 53, "MEMORY FREE", MUTED, 1);
    number_string(free_mb, value);
    framebuffer_draw_text(win_x + 150, win_y + 72, value, WHITE, 1);
    framebuffer_draw_text(win_x + 150, win_y + 84, "OF", MUTED, 1);
    number_string(total_mb, value);
    framebuffer_draw_text(win_x + 174, win_y + 84, value, MUTED, 1);
    framebuffer_draw_text(win_x + 205, win_y + 84, "MB", MUTED, 1);

    framebuffer_draw_text(win_x + 330, win_y + 53, "KERNEL TASKS", MUTED, 1);
    number_string(tasks, value);
    framebuffer_draw_text(win_x + 330, win_y + 72, value, WHITE, 1);
}

void apps_launch_dashboard(void)
{
    if (!framebuffer_is_available()) return;

    uint16_t cpu_samples[CPU_GRAPH_SAMPLES] = {0};
    uint16_t memory_samples[CPU_GRAPH_SAMPLES] = {0};
    uint64_t previous_busy = 0, previous_total = 0;
    uint64_t last_sample = timer_get_ticks();
    uint64_t last_stats = last_sample;
    uint16_t usage_tenths = 0;
    uint8_t old_left = 0;
    uint8_t sample_indicator = 0;

    scheduler_get_cpu_counters(&previous_busy, &previous_total);
    window_open = 1;
    active_name = "dashboard";

    draw_base("MYOS LIVE DASHBOARD");
    dashboard_draw_stats();
    uint64_t mem_total = pmm_get_total_memory();
    uint64_t mem_free = pmm_get_free_memory();
    uint16_t memory_usage_tenths = mem_total ? (uint16_t)(((mem_total - mem_free) * 1000) / mem_total) : 0;
    if (memory_usage_tenths > 1000) memory_usage_tenths = 1000;
    framebuffer_draw_text(win_x + 24, win_y + 115, "CPU USAGE", MUTED, 1);
    draw_history_graph(cpu_samples, usage_tenths, win_y + 143, 65, GREEN);
    framebuffer_draw_text(win_x + 24, win_y + 224, "PHYSICAL MEMORY USED", MUTED, 1);
    draw_history_graph(memory_samples, memory_usage_tenths, win_y + 252, 65, ACCENT);
    framebuffer_draw_text(win_x + 35, win_y + win_h - 43,
                          "ESC CLOSE   |   RED BARS: 80-100% LOAD", MUTED, 1);
    draw_mouse_cursor();

    for (;;) {
        mouse_state_t mouse;
        mouse_get_state(&mouse);
        if (close_clicked(&mouse, old_left)) break;
        old_left = mouse.left_button;

        while (keyboard_has_input()) {
            char c = keyboard_read_char();
            if (c == 27) goto cpu_done;
        }

        uint64_t now = timer_get_ticks();
        if (now - last_sample >= CPU_GRAPH_INTERVAL) {
            uint64_t busy = 0, total = 0;
            scheduler_get_cpu_counters(&busy, &total);

            uint64_t busy_delta = busy - previous_busy;
            uint64_t total_delta = total - previous_total;
            if (total_delta != 0) {
                usage_tenths = (uint16_t)((busy_delta * 1000) / total_delta);
                if (usage_tenths > 1000) usage_tenths = 1000;
            }

            previous_busy = busy;
            previous_total = total;
            last_sample = now;

            mem_total = pmm_get_total_memory();
            mem_free = pmm_get_free_memory();
            memory_usage_tenths = mem_total ? (uint16_t)(((mem_total - mem_free) * 1000) / mem_total) : 0;
            if (memory_usage_tenths > 1000) memory_usage_tenths = 1000;

            for (uint32_t i = 1; i < CPU_GRAPH_SAMPLES; ++i) {
                cpu_samples[i - 1] = cpu_samples[i];
                memory_samples[i - 1] = memory_samples[i];
            }
            cpu_samples[CPU_GRAPH_SAMPLES - 1] = usage_tenths;
            memory_samples[CPU_GRAPH_SAMPLES - 1] = memory_usage_tenths;

            framebuffer_draw_rectangle(win_x + 18, win_y + 112, win_w - 36, win_h - 172, PANEL);
            framebuffer_draw_rectangle(win_x + win_w - 88, win_y + 10, 48, 14, TITLE);
            framebuffer_draw_rectangle(win_x + win_w - 83, win_y + 15, 5, 5,
                                       sample_indicator ? GREEN : MUTED);
            framebuffer_draw_text(win_x + win_w - 74, win_y + 13, "LIVE", WHITE, 1);
            sample_indicator ^= 1;
            framebuffer_draw_text(win_x + 24, win_y + 115, "CPU USAGE", MUTED, 1);
            draw_history_graph(cpu_samples, usage_tenths, win_y + 143, 65, GREEN);
            framebuffer_draw_text(win_x + 24, win_y + 224, "PHYSICAL MEMORY USED", MUTED, 1);
            draw_history_graph(memory_samples, memory_usage_tenths, win_y + 252, 65, ACCENT);
            if (now - last_stats >= TIMER_FREQUENCY) {
                dashboard_draw_stats();
                last_stats = now;
            }
            draw_mouse_cursor();
        }

        wait_for_tick(timer_get_ticks() + 1);
    }

cpu_done:
    window_open = 0;
    active_name = 0;
    terminal_redraw();
}

void apps_launch_cpugraph(void) { apps_launch_dashboard(); }

int apps_window_is_open(void) { return window_open; }
const char *apps_window_name(void) { return active_name ? active_name : "none"; }
