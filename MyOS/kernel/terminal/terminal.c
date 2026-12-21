
#include <stdint.h>
#include <stddef.h>
#include "terminal.h"
#include "graphics/framebuffer.h"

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
static uint32_t framebuffer_scale = 1;
static uint32_t framebuffer_origin_x;
static uint32_t framebuffer_origin_y;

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

static uint32_t terminal_color_rgb(uint8_t color)
{
    static const uint32_t colors[16] = {
        0x000000, 0x0000AA, 0x00AA00, 0x00AAAA,
        0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
        0x555555, 0x5555FF, 0x55FF55, 0x55FFFF,
        0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF
    };

    return colors[color & 0x0F];
}

static void render_framebuffer_cell(
    size_t screen_row,
    size_t column,
    uint16_t entry
)
{
    uint32_t cell_width = 6 * framebuffer_scale;
    uint32_t cell_height = 10 * framebuffer_scale;
    uint32_t x = framebuffer_origin_x + column * cell_width;
    uint32_t y = framebuffer_origin_y + screen_row * cell_height;
    uint8_t attributes = (uint8_t)(entry >> 8);
    char character[] = {(char)(entry & 0xFF), '\0'};

    framebuffer_draw_rectangle(
        x,
        y,
        cell_width,
        cell_height,
        terminal_color_rgb(attributes >> 4)
    );
    framebuffer_draw_text(
        x,
        y,
        character,
        terminal_color_rgb(attributes),
        framebuffer_scale
    );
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
    if (framebuffer_is_available())
    {
        framebuffer_clear(terminal_color_rgb(terminal_color >> 4));

        for (size_t row = 0; row < VGA_HEIGHT; row++)
        {
            uint64_t line = terminal_view_top + row;

            for (size_t column = 0; column < VGA_WIDTH; column++)
            {
                uint16_t entry = make_entry(' ', terminal_color);

                if (line <= terminal_row)
                    entry = terminal_history[line % TERMINAL_HISTORY_LINES][column];

                render_framebuffer_cell(row, column, entry);
            }
        }

        return;
    }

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
    if (framebuffer_is_available())
    {
        render_framebuffer_cell(
            screen_row,
            column,
            terminal_history[line % TERMINAL_HISTORY_LINES][column]
        );
        return;
    }

    VGA_MEMORY[screen_row * VGA_WIDTH + column] =
        terminal_history[line % TERMINAL_HISTORY_LINES][column];
}

// Update the hardware cursor.
static void update_cursor(void)
{
    if (framebuffer_is_available())
        return;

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

void terminal_redraw(void)
{
    render_screen();
    update_cursor();
}

// Scroll the visible terminal viewport without changing its contents.
void terminal_scroll_view(int64_t lines)
{
    uint64_t old_view_top = terminal_view_top;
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

    uint64_t new_view_top = terminal_view_top;
    terminal_follow_output = terminal_view_top == bottom;

    if (new_view_top != old_view_top && framebuffer_is_available())
    {
        int64_t moved_lines = (int64_t)new_view_top - (int64_t)old_view_top;
        uint32_t cell_height = 10 * framebuffer_scale;
        uint32_t grid_width = VGA_WIDTH * 6 * framebuffer_scale;
        uint32_t grid_height = VGA_HEIGHT * cell_height;
        uint32_t shift = (uint32_t)(moved_lines < 0 ? -moved_lines : moved_lines) * cell_height;

        framebuffer_scroll_region(
            framebuffer_origin_x,
            framebuffer_origin_y,
            grid_width,
            grid_height,
            moved_lines > 0 ? -(int32_t)shift : (int32_t)shift,
            terminal_color_rgb(terminal_color >> 4)
        );

        uint32_t exposed = shift / cell_height;
        if (exposed > VGA_HEIGHT)
            exposed = VGA_HEIGHT;

        for (uint32_t row = 0; row < exposed; ++row)
        {
            size_t screen_row = moved_lines > 0 ? VGA_HEIGHT - exposed + row : row;
            uint64_t line = terminal_view_top + screen_row;
            for (size_t column = 0; column < VGA_WIDTH; ++column)
            {
                uint16_t entry = make_entry(' ', terminal_color);
                if (line <= terminal_row)
                    entry = terminal_history[line % TERMINAL_HISTORY_LINES][column];
                render_framebuffer_cell(screen_row, column, entry);
            }
        }
    }
    else if (new_view_top != old_view_top)
    {
        render_screen();
    }

    update_cursor();
}

static void terminal_advance_line(void)
{
    uint64_t previous_view_top = terminal_view_top;
    int was_following_output = terminal_follow_output;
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
        if (was_following_output &&
            framebuffer_is_available() &&
            terminal_view_top == previous_view_top + 1)
        {
            uint32_t cell_height = 10 * framebuffer_scale;
            uint32_t grid_width = VGA_WIDTH * 6 * framebuffer_scale;
            uint32_t grid_height = VGA_HEIGHT * cell_height;

            framebuffer_scroll_region(
                framebuffer_origin_x,
                framebuffer_origin_y,
                grid_width,
                grid_height,
                -(int32_t)cell_height,
                terminal_color_rgb(terminal_color >> 4)
            );

            for (size_t column = 0; column < VGA_WIDTH; column++)
                update_cell(terminal_row, column);
        }
        else
        {
            render_screen();
        }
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

    if (framebuffer_is_available())
    {
        uint32_t width = framebuffer_get_width();
        uint32_t height = framebuffer_get_height();

        framebuffer_scale =
            width >= VGA_WIDTH * 12 && height >= VGA_HEIGHT * 20 ? 2 : 1;
        uint32_t grid_width = VGA_WIDTH * 6 * framebuffer_scale;
        uint32_t grid_height = VGA_HEIGHT * 10 * framebuffer_scale;
        framebuffer_origin_x = width > grid_width ? (width - grid_width) / 2 : 0;
        framebuffer_origin_y = height > grid_height ? (height - grid_height) / 2 : 0;
    }

    terminal_clear();
}
