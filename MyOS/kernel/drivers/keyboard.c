
#include <stdint.h>

#include "keyboard.h"
#include "arch/x86_64/pic.h"

#define KEYBOARD_DATA_PORT 0x60
#define KEYBOARD_BUFFER_SIZE 128

static volatile char keyboard_buffer[KEYBOARD_BUFFER_SIZE];
static volatile uint32_t buffer_read = 0;
static volatile uint32_t buffer_write = 0;

static int shift_pressed = 0;
static int caps_lock = 0;

static const char normal_map[128] = {
    [0x01] = 27, [0x02] = '1', [0x03] = '2', [0x04] = '3',
    [0x05] = '4', [0x06] = '5', [0x07] = '6',
    [0x08] = '7', [0x09] = '8', [0x0A] = '9',
    [0x0B] = '0', [0x0C] = '-', [0x0D] = '=',
    [0x0E] = '\b', [0x0F] = '\t',

    [0x10] = 'q', [0x11] = 'w', [0x12] = 'e',
    [0x13] = 'r', [0x14] = 't', [0x15] = 'y',
    [0x16] = 'u', [0x17] = 'i', [0x18] = 'o',
    [0x19] = 'p', [0x1A] = '[', [0x1B] = ']',

    [0x1C] = '\n',

    [0x1E] = 'a', [0x1F] = 's', [0x20] = 'd',
    [0x21] = 'f', [0x22] = 'g', [0x23] = 'h',
    [0x24] = 'j', [0x25] = 'k', [0x26] = 'l',
    [0x27] = ';', [0x28] = '\'', [0x29] = '`',

    [0x2B] = '\\',

    [0x2C] = 'z', [0x2D] = 'x', [0x2E] = 'c',
    [0x2F] = 'v', [0x30] = 'b', [0x31] = 'n',
    [0x32] = 'm', [0x33] = ',', [0x34] = '.',
    [0x35] = '/', [0x39] = ' '
};

static const char shifted_map[128] = {
    [0x02] = '!', [0x03] = '@', [0x04] = '#',
    [0x05] = '$', [0x06] = '%', [0x07] = '^',
    [0x08] = '&', [0x09] = '*', [0x0A] = '(',
    [0x0B] = ')', [0x0C] = '_', [0x0D] = '+',
    [0x0E] = '\b', [0x0F] = '\t',

    [0x10] = 'Q', [0x11] = 'W', [0x12] = 'E',
    [0x13] = 'R', [0x14] = 'T', [0x15] = 'Y',
    [0x16] = 'U', [0x17] = 'I', [0x18] = 'O',
    [0x19] = 'P', [0x1A] = '{', [0x1B] = '}',

    [0x1C] = '\n',

    [0x1E] = 'A', [0x1F] = 'S', [0x20] = 'D',
    [0x21] = 'F', [0x22] = 'G', [0x23] = 'H',
    [0x24] = 'J', [0x25] = 'K', [0x26] = 'L',
    [0x27] = ':', [0x28] = '"', [0x29] = '~',

    [0x2B] = '|',

    [0x2C] = 'Z', [0x2D] = 'X', [0x2E] = 'C',
    [0x2F] = 'V', [0x30] = 'B', [0x31] = 'N',
    [0x32] = 'M', [0x33] = '<', [0x34] = '>',
    [0x35] = '?', [0x39] = ' '
};

static void keyboard_buffer_push(char character)
{
    uint32_t next = (buffer_write + 1) % KEYBOARD_BUFFER_SIZE;

    if (next == buffer_read)
        return;

    keyboard_buffer[buffer_write] = character;
    buffer_write = next;
}

void keyboard_initialize(void)
{
    buffer_read = 0;
    buffer_write = 0;

    shift_pressed = 0;
    caps_lock = 0;

    pic_unmask_irq(1);
}

void keyboard_interrupt_handler(void)
{
    uint8_t scancode;

    __asm__ volatile (
        "inb %1, %0"
        : "=a"(scancode)
        : "Nd"((uint16_t)KEYBOARD_DATA_PORT)
    );

    /* Left or right Shift pressed. */
    if (scancode == 0x2A || scancode == 0x36)
    {
        shift_pressed = 1;
        return;
    }

    /* Shift released. */
    if (scancode == 0xAA || scancode == 0xB6)
    {
        shift_pressed = 0;
        return;
    }

    /* Ignore other released keys. */
    if (scancode & 0x80)
        return;

    /* Caps Lock. */
    if (scancode == 0x3A)
    {
        caps_lock = !caps_lock;
        return;
    }

    if (scancode >= 128)
        return;

    char character = normal_map[scancode];

    if (character >= 'a' && character <= 'z')
    {
        if (shift_pressed != caps_lock)
            character -= 'a' - 'A';
    }
    else if (shift_pressed)
    {
        character = shifted_map[scancode];
    }

    if (character != '\0')
        keyboard_buffer_push(character);
}

char keyboard_read_char(void)
{
    while (buffer_read == buffer_write)
        __asm__ volatile ("hlt");

    char character = keyboard_buffer[buffer_read];

    buffer_read = (buffer_read + 1) % KEYBOARD_BUFFER_SIZE;

    return character;
}

int keyboard_has_input(void)
{
    return buffer_read != buffer_write;
}
