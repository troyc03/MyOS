
#include <stdint.h>
#include <stddef.h>
#include "terminal.h"

// VGA screen dimensions.
#define VGA_WIDTH 80
#define VGA_HEIGHT 25
#define TERMINAL_HISTORY_LINES 256

// VGA text memory address.
#define VGA_MEMORY ((volatile uint16_t *)0xB8000)

// Current terminal position.
static uint64_t terminal_row = 0;
static size_t terminal_column = 0;
static uint64_t terminal_view_top = 0;
static int terminal_follow_output = 1;
static uint16_t terminal_history[TERMINAL_HISTORY_LINES][VGA_WIDTH];

// Default terminal color.
static uint8_t terminal_color = 0x0F;

// Write one byte to a hardware I/O port.
static void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile (
        "outb %0, %1"
        :
        : "a"(value), "Nd"(port)
    );
}

// Combine foreground and background colors.
static uint8_t make_color(
    enum terminal_color foreground,
    enum terminal_color background
)
{
    return (uint8_t)(foreground | (background << 4));
}

// Create a VGA character entry.
static uint16_t make_entry(char character, uint8_t color)
{
    return (uint16_t)character | ((uint16_t)color << 8);
}

static uint64_t terminal_oldest_line(void)
{
    if (terminal_row < TERMINAL_HISTORY_LINES)
        return 0;

    return terminal_row - TERMINAL_HISTORY_LINES + 1;
}

static uint64_t terminal_bottom_view(void)
{
    if (terminal_row < VGA_HEIGHT - 1)
        return 0;

    return terminal_row - (VGA_HEIGHT - 1);
}

static void render_screen(void)
{
    for (size_t row = 0; row < VGA_HEIGHT; row++)
    {
        uint64_t line = terminal_view_top + row;

        for (size_t column = 0; column < VGA_WIDTH; column++)
        {
            uint16_t entry = make_entry(' ', terminal_color);

            if (line <= terminal_row)
                entry = terminal_history[line % TERMINAL_HISTORY_LINES][column];

            VGA_MEMORY[row * VGA_WIDTH + column] = entry;
        }
    }
}

static void update_cell(uint64_t line, size_t column)
{
    if (line < terminal_view_top ||
        line >= terminal_view_top + VGA_HEIGHT)
    {
        return;
    }

    size_t screen_row = (size_t)(line - terminal_view_top);
    VGA_MEMORY[screen_row * VGA_WIDTH + column] =
        terminal_history[line % TERMINAL_HISTORY_LINES][column];
}

// Update the hardware cursor.
static void update_cursor(void)
{
    if (terminal_row < terminal_view_top ||
        terminal_row >= terminal_view_top + VGA_HEIGHT)
    {
        outb(0x3D4, 0x0A);
        outb(0x3D5, 0x20);
        return;
    }

    outb(0x3D4, 0x0A);
    outb(0x3D5, 0x0E);

    uint16_t screen_row = (uint16_t)(terminal_row - terminal_view_top);
    uint16_t position =
        (uint16_t)(screen_row * VGA_WIDTH + terminal_column);

    // Set the cursor's low byte.
    outb(0x3D4, 0x0F);
    outb(0x3D5, (uint8_t)(position & 0xFF));

    // Set the cursor's high byte.
    outb(0x3D4, 0x0E);
    outb(0x3D5, (uint8_t)(position >> 8));
}

// Set the terminal colors.
void terminal_set_color(
    enum terminal_color foreground,
    enum terminal_color background
)
{
    terminal_color = make_color(foreground, background);
}

// Clear the terminal and its scrollback history.
void terminal_clear(void)
{
    uint16_t blank = make_entry(' ', terminal_color);

    for (size_t row = 0; row < TERMINAL_HISTORY_LINES; row++)
    {
        for (size_t column = 0; column < VGA_WIDTH; column++)
        {
            terminal_history[row][column] = blank;
        }
    }

    terminal_row = 0;
    terminal_column = 0;
    terminal_view_top = 0;
    terminal_follow_output = 1;

    render_screen();
    update_cursor();
}

// Scroll the visible terminal viewport without changing its contents.
void terminal_scroll_view(int64_t lines)
{
    uint64_t oldest = terminal_oldest_line();
    uint64_t bottom = terminal_bottom_view();

    if (lines < 0)
    {
        uint64_t amount = (uint64_t)(-(lines + 1)) + 1;
        uint64_t available = terminal_view_top - oldest;
        terminal_view_top -= amount < available ? amount : available;
    }
    else
    {
        uint64_t amount = (uint64_t)lines;
        uint64_t available = bottom - terminal_view_top;
        terminal_view_top += amount < available ? amount : available;
    }

    terminal_follow_output = terminal_view_top == bottom;
    render_screen();
    update_cursor();
}

static void terminal_advance_line(void)
{
    uint64_t previous_view_top = terminal_view_top;
    terminal_row++;

    uint16_t blank = make_entry(' ', terminal_color);
    size_t history_row = terminal_row % TERMINAL_HISTORY_LINES;

    for (size_t column = 0; column < VGA_WIDTH; column++)
        terminal_history[history_row][column] = blank;

    uint64_t oldest = terminal_oldest_line();
    if (terminal_view_top < oldest)
        terminal_view_top = oldest;

    if (terminal_follow_output)
        terminal_view_top = terminal_bottom_view();

    if (terminal_view_top != previous_view_top)
    {
        render_screen();
    }
    else
    {
        for (size_t column = 0; column < VGA_WIDTH; column++)
            update_cell(terminal_row, column);
    }
}

// Print one character.
void terminal_putchar(char character)
{
    // Handle newline.
    if (character == '\n')
    {
        terminal_column = 0;
        terminal_advance_line();
    }

    // Handle carriage return.
    else if (character == '\r')
    {
        terminal_column = 0;
    }

    // Handle backspace.
    else if (character == '\b')
    {
        if (terminal_column == 0 && terminal_row > 0)
        {
            terminal_row--;
            terminal_column = VGA_WIDTH;
        }

        if (terminal_column > 0)
        {
            terminal_column--;

            terminal_history[terminal_row % TERMINAL_HISTORY_LINES][terminal_column] =
                make_entry(' ', terminal_color);
            update_cell(terminal_row, terminal_column);
        }
    }

    // Handle tab.
    else if (character == '\t')
    {
        size_t spaces = 4 - (terminal_column % 4);

        while (spaces--)
        {
            terminal_putchar(' ');
        }

        return;
    }

    // Handle normal characters.
    else
    {
        terminal_history[terminal_row % TERMINAL_HISTORY_LINES][terminal_column] =
            make_entry(character, terminal_color);
        update_cell(terminal_row, terminal_column);

        terminal_column++;
    }

    // Move to the next line if necessary.
    if (terminal_column >= VGA_WIDTH)
    {
        terminal_column = 0;
        terminal_advance_line();
    }

    // Update the hardware cursor.
    update_cursor();
}

// Print a string.
void terminal_write(const char *string)
{
    if (string == NULL)
    {
        return;
    }

    while (*string != '\0')
    {
        terminal_putchar(*string);
        string++;
    }
}

// Print a string followed by a newline.
void terminal_writeline(const char *string)
{
    terminal_write(string);
    terminal_putchar('\n');
}

// Initialize the terminal.
void terminal_initialize(void)
{
    terminal_color = make_color(
        TERMINAL_COLOR_LIGHT_GREY,
        TERMINAL_COLOR_BLACK
    );

    terminal_clear();
}
