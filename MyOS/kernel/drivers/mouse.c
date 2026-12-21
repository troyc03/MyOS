
#include <stdint.h>

#include "mouse.h"
#include "arch/x86_64/pic.h"

#define PS2_DATA        0x60
#define PS2_STATUS      0x64
#define PS2_COMMAND     0x64

#define PS2_OUTPUT_FULL 0x01
#define PS2_INPUT_FULL  0x02
#define PS2_AUX_DATA    0x20

#define MOUSE_ACK       0xFA
#define MOUSE_DEFAULTS  0xF6
#define MOUSE_ENABLE    0xF4

#define MOUSE_IRQ       12

#define MOUSE_PACKET_STANDARD 3
#define MOUSE_PACKET_WHEEL    4

static volatile mouse_state_t mouse = {0};

static uint8_t packet[4];
static uint8_t packet_index = 0;
static uint8_t packet_size = MOUSE_PACKET_STANDARD;

static uint32_t screen_width = 640;
static uint32_t screen_height = 400;

static void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile (
        "outb %0, %1"
        :
        : "a"(value), "Nd"(port)
    );
}

static uint8_t inb(uint16_t port)
{
    uint8_t value;

    __asm__ volatile (
        "inb %1, %0"
        : "=a"(value)
        : "Nd"(port)
    );

    return value;
}

static int ps2_wait_input(void)
{
    for (uint32_t i = 0; i < 100000; i++)
    {
        if (!(inb(PS2_STATUS) & PS2_INPUT_FULL))
            return 1;
    }

    return 0;
}

static int ps2_wait_output(void)
{
    for (uint32_t i = 0; i < 100000; i++)
    {
        if (inb(PS2_STATUS) & PS2_OUTPUT_FULL)
            return 1;
    }

    return 0;
}

static int ps2_command(uint8_t command)
{
    if (!ps2_wait_input())
        return 0;

    outb(PS2_COMMAND, command);
    return 1;
}

static int ps2_write(uint8_t value)
{
    if (!ps2_wait_input())
        return 0;

    outb(PS2_DATA, value);
    return 1;
}

/* Read a controller response, such as its configuration byte. */
static int ps2_read(uint8_t *value)
{
    if (!value || !ps2_wait_output())
        return 0;

    *value = inb(PS2_DATA);
    return 1;
}

/*
 * Read a response specifically from the auxiliary device.
 * Do not consume keyboard data as a mouse response.
 */
static int ps2_read_aux(uint8_t *value)
{
    if (!value)
        return 0;

    for (uint32_t i = 0; i < 100000; i++)
    {
        uint8_t status = inb(PS2_STATUS);
        if (!(status & PS2_OUTPUT_FULL))
            continue;

        uint8_t data = inb(PS2_DATA);
        if (status & PS2_AUX_DATA)
        {
            *value = data;
            return 1;
        }
    }

    return 0;
}

static void ps2_drain(void)
{
    for (uint32_t i = 0; i < 100000; i++)
    {
        uint8_t status = inb(PS2_STATUS);
        if (!(status & PS2_OUTPUT_FULL))
            return;

        (void)inb(PS2_DATA);
    }
}

static int mouse_write(uint8_t value)
{
    uint8_t response;

    if (!ps2_command(0xD4))
        return 0;

    if (!ps2_write(value))
        return 0;

    if (!ps2_read_aux(&response))
        return 0;

    return response == MOUSE_ACK;
}

static void mouse_enable_wheel(void)
{
    uint8_t device_id;

    if (!mouse_write(0xF3) || !mouse_write(200))
        return;

    if (!mouse_write(0xF3) || !mouse_write(100))
        return;

    if (!mouse_write(0xF3) || !mouse_write(80))
        return;

    if (!mouse_write(0xF2))
        return;

    if (!ps2_read_aux(&device_id))
        return;

    if (device_id == 0x03 || device_id == 0x04)
        packet_size = MOUSE_PACKET_WHEEL;
    else
        packet_size = MOUSE_PACKET_STANDARD;
}

void mouse_set_bounds(uint32_t width, uint32_t height)
{
    if (width == 0 || height == 0)
        return;

    mouse.x = 0;
    mouse.y = 0;

    screen_width = width;
    screen_height = height;
}

void mouse_initialize(void)
{
    mouse.x = 0;
    mouse.y = 0;
    mouse.scroll = 0;

    mouse.left_button = 0;
    mouse.right_button = 0;
    mouse.middle_button = 0;

    packet_index = 0;
    packet_size = MOUSE_PACKET_STANDARD;

    /* Disable the auxiliary device during configuration. */
    if (!ps2_command(0xA7))
        return;

    /* Enable the auxiliary device. */
    if (!ps2_command(0xA8))
        return;

    ps2_drain();

    /* Read the controller configuration byte. */
    if (!ps2_command(0x20))
        return;

    uint8_t command_byte;

    if (!ps2_read(&command_byte))
        return;

    /* Enable IRQ12 and enable the auxiliary port. */
    command_byte |= 0x02;
    command_byte &= (uint8_t)~0x20;

    if (!ps2_command(0x60))
        return;

    if (!ps2_write(command_byte))
        return;

    /* Reset mouse settings to defaults. */
    if (!mouse_write(MOUSE_DEFAULTS))
        return;
    ps2_drain();

    /* Negotiate wheel support. */
    mouse_enable_wheel();

    /* Enable mouse data reporting. */
    if (!mouse_write(MOUSE_ENABLE))
        return;
    ps2_drain();

    /* Unmask the slave PIC cascade and IRQ12. */
    pic_unmask_irq(2);
    pic_unmask_irq(MOUSE_IRQ);
}

void mouse_interrupt_handler(void)
{
    uint8_t status = inb(PS2_STATUS);

    if (!(status & PS2_OUTPUT_FULL))
        return;

    /* Only process data from the auxiliary PS/2 device. */
    if (!(status & PS2_AUX_DATA))
        return;

    uint8_t data = inb(PS2_DATA);

    /* Synchronize to the first byte of a packet. */
    if (packet_index == 0 && !(data & 0x08))
        return;

    packet[packet_index++] = data;

    if (packet_index < packet_size)
        return;

    packet_index = 0;

    uint8_t flags = packet[0];

    /* Ignore packets with X/Y overflow. */
    if (flags & 0xC0)
        return;

    int16_t dx = (int8_t)packet[1];
    int16_t dy = (int8_t)packet[2];

    mouse.x += dx;
    mouse.y -= dy;

    if (mouse.x < 0)
        mouse.x = 0;

    if (mouse.y < 0)
        mouse.y = 0;

    if ((uint32_t)mouse.x >= screen_width)
        mouse.x = (int32_t)screen_width - 1;

    if ((uint32_t)mouse.y >= screen_height)
        mouse.y = (int32_t)screen_height - 1;

    mouse.left_button = flags & 0x01;
    mouse.right_button = (flags >> 1) & 0x01;
    mouse.middle_button = (flags >> 2) & 0x01;

    if (packet_size == MOUSE_PACKET_WHEEL)
    {
        int8_t wheel_delta = packet[3] & 0x0F;

        if (wheel_delta & 0x08)
            wheel_delta -= 16;

        if (wheel_delta > 0 && mouse.scroll > 0x7FFFFFFF - wheel_delta)
            mouse.scroll = 0x7FFFFFFF;
        else if (wheel_delta < 0 && mouse.scroll < (-0x7FFFFFFF - 1) - wheel_delta)
            mouse.scroll = (-0x7FFFFFFF - 1);
        else
            mouse.scroll += wheel_delta;
    }
}

void mouse_get_state(mouse_state_t *state)
{
    if (!state)
        return;

    uint64_t flags;

    __asm__ volatile (
        "pushfq\n"
        "popq %0\n"
        "cli"
        : "=r"(flags)
        :
        : "memory"
    );

    state->x = mouse.x;
    state->y = mouse.y;
    state->scroll = mouse.scroll;

    state->left_button = mouse.left_button;
    state->right_button = mouse.right_button;
    state->middle_button = mouse.middle_button;

    if (flags & (1ULL << 9))
        __asm__ volatile ("sti" ::: "memory");
}
