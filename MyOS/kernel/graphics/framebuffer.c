
#include <stdint.h>
#include <stddef.h>

#include "framebuffer.h"

/* Multiboot2 framebuffer information */

#define MULTIBOOT2_TAG_FRAMEBUFFER 8
#define MULTIBOOT2_FRAMEBUFFER_RGB 1

/*
 * Current boot code identity-maps the first 1 GiB.
 * Do not dereference framebuffer addresses outside that mapping.
 */
#define IDENTITY_MAP_LIMIT 0x40000000ULL

struct multiboot_tag
{
    uint32_t type;
    uint32_t size;
} __attribute__((packed));

struct multiboot_tag_framebuffer
{
    uint32_t type;
    uint32_t size;

    uint64_t address;

    uint32_t pitch;
    uint32_t width;
    uint32_t height;

    uint8_t bpp;
    uint8_t framebuffer_type;
    uint16_t reserved;

    uint8_t red_position;
    uint8_t red_mask_size;

    uint8_t green_position;
    uint8_t green_mask_size;

    uint8_t blue_position;
    uint8_t blue_mask_size;
} __attribute__((packed));

/* Framebuffer state */

static volatile uint8_t *framebuffer = 0;

static uint32_t framebuffer_width = 0;
static uint32_t framebuffer_height = 0;
static uint32_t framebuffer_pitch = 0;

static uint8_t framebuffer_bpp = 0;
static uint8_t framebuffer_bytes_per_pixel = 0;

static uint8_t red_position = 0;
static uint8_t red_mask_size = 0;

static uint8_t green_position = 0;
static uint8_t green_mask_size = 0;

static uint8_t blue_position = 0;
static uint8_t blue_mask_size = 0;

static int framebuffer_available = 0;

/* Color conversion */

static uint32_t extract_component(
    uint32_t color,
    uint8_t shift
)
{
    return (color >> shift) & 0xFF;
}

static uint32_t scale_component(
    uint32_t component,
    uint8_t mask_size
)
{
    if (mask_size == 0 || mask_size > 8)
        return 0;

    uint32_t maximum = (1U << mask_size) - 1U;

    return (component * maximum + 127U) / 255U;
}

static uint32_t framebuffer_convert_color(uint32_t color)
{
    uint32_t red = extract_component(color, 16);
    uint32_t green = extract_component(color, 8);
    uint32_t blue = extract_component(color, 0);

    red = scale_component(red, red_mask_size);
    green = scale_component(green, green_mask_size);
    blue = scale_component(blue, blue_mask_size);

    return
        (red << red_position) |
        (green << green_position) |
        (blue << blue_position);
}

/* Framebuffer initialization */

int framebuffer_initialize(uint32_t multiboot_info)
{
    framebuffer = 0;
    framebuffer_available = 0;

    framebuffer_width = 0;
    framebuffer_height = 0;
    framebuffer_pitch = 0;
    framebuffer_bpp = 0;
    framebuffer_bytes_per_pixel = 0;

    if (multiboot_info == 0)
        return 0;

    const uint8_t *info = (const uint8_t *)(uintptr_t)multiboot_info;

    uint32_t total_size = *(const uint32_t *)info;

    if (total_size < 16)
        return 0;

    uint32_t offset = 8;

    while (offset + 8 <= total_size)
    {
        const struct multiboot_tag *tag =
            (const struct multiboot_tag *)(info + offset);

        if (tag->size < 8 || tag->size > total_size - offset)
            return 0;

        if (tag->type == 0)
            break;

        if (tag->type == MULTIBOOT2_TAG_FRAMEBUFFER)
        {
            if (tag->size < sizeof(struct multiboot_tag_framebuffer))
                return 0;

            const struct multiboot_tag_framebuffer *fb =
                (const struct multiboot_tag_framebuffer *)tag;

            if (fb->framebuffer_type != MULTIBOOT2_FRAMEBUFFER_RGB)
                return 0;

            if (fb->width == 0 || fb->height == 0)
                return 0;

            if (fb->bpp != 15 &&
                fb->bpp != 16 &&
                fb->bpp != 24 &&
                fb->bpp != 32)
                return 0;

            uint8_t bytes_per_pixel = (fb->bpp + 7) / 8;

            if ((uint64_t)fb->width * bytes_per_pixel > fb->pitch)
                return 0;

            uint64_t framebuffer_size =
                (uint64_t)fb->pitch * fb->height;

            if (fb->address >= IDENTITY_MAP_LIMIT ||
                framebuffer_size > IDENTITY_MAP_LIMIT - fb->address)
            {
                return 0;
            }

            framebuffer = (volatile uint8_t *)(uintptr_t)fb->address;

            framebuffer_width = fb->width;
            framebuffer_height = fb->height;
            framebuffer_pitch = fb->pitch;

            framebuffer_bpp = fb->bpp;
            framebuffer_bytes_per_pixel = bytes_per_pixel;

            red_position = fb->red_position;
            red_mask_size = fb->red_mask_size;

            green_position = fb->green_position;
            green_mask_size = fb->green_mask_size;

            blue_position = fb->blue_position;
            blue_mask_size = fb->blue_mask_size;

            if (red_mask_size == 0 ||
                green_mask_size == 0 ||
                blue_mask_size == 0 ||
                red_position + red_mask_size > fb->bpp ||
                green_position + green_mask_size > fb->bpp ||
                blue_position + blue_mask_size > fb->bpp)
            {
                framebuffer = 0;
                return 0;
            }

            framebuffer_available = 1;
            return 1;
        }

        offset += (tag->size + 7U) & ~7U;
    }

    return 0;
}

/* Framebuffer information */

uint32_t framebuffer_get_width(void)
{
    return framebuffer_width;
}

uint32_t framebuffer_get_height(void)
{
    return framebuffer_height;
}

uint32_t framebuffer_get_pitch(void)
{
    return framebuffer_pitch;
}

uint8_t framebuffer_get_bpp(void)
{
    return framebuffer_bpp;
}

int framebuffer_is_available(void)
{
    return framebuffer_available;
}

/* Draw one pixel */

void framebuffer_put_pixel(
    uint32_t x,
    uint32_t y,
    uint32_t color
)
{
    if (!framebuffer_available)
        return;

    if (x >= framebuffer_width || y >= framebuffer_height)
        return;

    uint32_t pixel = framebuffer_convert_color(color);

    uint64_t offset =
        (uint64_t)y * framebuffer_pitch +
        (uint64_t)x * framebuffer_bytes_per_pixel;

    for (uint8_t i = 0; i < framebuffer_bytes_per_pixel; i++)
    {
        framebuffer[offset + i] = (uint8_t)(pixel >> (i * 8));
    }
}

/* Clear the framebuffer */

void framebuffer_clear(uint32_t color)
{
    if (!framebuffer_available)
        return;

    for (uint32_t y = 0; y < framebuffer_height; y++)
    {
        for (uint32_t x = 0; x < framebuffer_width; x++)
        {
            framebuffer_put_pixel(x, y, color);
        }
    }
}

/* Draw a filled rectangle */

void framebuffer_draw_rectangle(
    uint32_t x,
    uint32_t y,
    uint32_t width,
    uint32_t height,
    uint32_t color
)
{
    if (!framebuffer_available)
        return;

    if (x >= framebuffer_width || y >= framebuffer_height)
        return;

    if (width > framebuffer_width - x)
        width = framebuffer_width - x;

    if (height > framebuffer_height - y)
        height = framebuffer_height - y;

    for (uint32_t row = 0; row < height; row++)
    {
        for (uint32_t column = 0; column < width; column++)
        {
            framebuffer_put_pixel(
                x + column,
                y + row,
                color
            );
        }
    }
}
