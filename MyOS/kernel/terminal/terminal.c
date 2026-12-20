
#include <stdint.h>
#include <stddef.h>
#include "terminal.h"

// VGA screen dimensions.
#define VGA_WIDTH 80
#define VGA_HEIGHT 25

// VGA text memory address.
#define VGA_MEMORY ((volatile uint16_t *)0xB8000)

// Current terminal position.
static size_t terminal_row = 0;
static size_t terminal_column = 0;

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

// Update the hardware cursor.
static void update_cursor(void)
{
    uint16_t position =
        (uint16_t)(terminal_row * VGA_WIDTH + terminal_column);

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

// Clear the entire screen.
void terminal_clear(void)
{
    for (size_t row = 0; row < VGA_HEIGHT; row++)
    {
        for (size_t column = 0; column < VGA_WIDTH; column++)
        {
            VGA_MEMORY[row * VGA_WIDTH + column] =
                make_entry(' ', terminal_color);
        }
    }

    terminal_row = 0;
    terminal_column = 0;

    update_cursor();
}

// Scroll the screen upward by one line.
static void terminal_scroll(void)
{
    for (size_t row = 1; row < VGA_HEIGHT; row++)
    {
        for (size_t column = 0; column < VGA_WIDTH; column++)
        {
            VGA_MEMORY[(row - 1) * VGA_WIDTH + column] =
                VGA_MEMORY[row * VGA_WIDTH + column];
        }
    }

    // Clear the last row.
    for (size_t column = 0; column < VGA_WIDTH; column++)
    {
        VGA_MEMORY[(VGA_HEIGHT - 1) * VGA_WIDTH + column] =
            make_entry(' ', terminal_color);
    }

    terminal_row = VGA_HEIGHT - 1;
}

// Print one character.
void terminal_putchar(char character)
{
    // Handle newline.
    if (character == '\n')
    {
        terminal_column = 0;
        terminal_row++;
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

            VGA_MEMORY[terminal_row * VGA_WIDTH + terminal_column] =
                make_entry(' ', terminal_color);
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
        VGA_MEMORY[terminal_row * VGA_WIDTH + terminal_column] =
            make_entry(character, terminal_color);

        terminal_column++;
    }

    // Move to the next line if necessary.
    if (terminal_column >= VGA_WIDTH)
    {
        terminal_column = 0;
        terminal_row++;
    }

    // Scroll if the screen is full.
    if (terminal_row >= VGA_HEIGHT)
    {
        terminal_scroll();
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
