
#ifndef TERMINAL_H
#define TERMINAL_H
#include <stdint.h>

// Available VGA terminal colors.
enum terminal_color
{
    TERMINAL_COLOR_BLACK = 0,
    TERMINAL_COLOR_BLUE = 1,
    TERMINAL_COLOR_GREEN = 2,
    TERMINAL_COLOR_CYAN = 3,
    TERMINAL_COLOR_RED = 4,
    TERMINAL_COLOR_MAGENTA = 5,
    TERMINAL_COLOR_BROWN = 6,
    TERMINAL_COLOR_LIGHT_GREY = 7,
    TERMINAL_COLOR_DARK_GREY = 8,
    TERMINAL_COLOR_LIGHT_BLUE = 9,
    TERMINAL_COLOR_LIGHT_GREEN = 10,
    TERMINAL_COLOR_LIGHT_CYAN = 11,
    TERMINAL_COLOR_LIGHT_RED = 12,
    TERMINAL_COLOR_LIGHT_MAGENTA = 13,
    TERMINAL_COLOR_YELLOW = 14,
    TERMINAL_COLOR_WHITE = 15
};

// Change the terminal foreground and background colors.
void terminal_set_color(
    enum terminal_color foreground,
    enum terminal_color background
);

// Initialize the terminal.
void terminal_initialize(void);

// Clear the terminal screen.
void terminal_clear(void);

void terminal_redraw(void);

// Scroll the terminal viewport by a number of lines.
void terminal_scroll_view(int64_t lines);

// Print one character.
void terminal_putchar(char character);

// Print a string.
void terminal_write(const char *string);

// Print a string followed by a newline.
void terminal_writeline(const char *string);

#endif
