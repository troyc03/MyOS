
#ifndef FRAMEBUFFER_H
#define FRAMEBUFFER_H

#include <stdint.h>

int framebuffer_initialize(uint32_t multiboot_info);

int framebuffer_is_available(void);

uint32_t framebuffer_get_width(void);
uint32_t framebuffer_get_height(void);
uint32_t framebuffer_get_pitch(void);

uint8_t framebuffer_get_bpp(void);

void framebuffer_put_pixel(
    uint32_t x,
    uint32_t y,
    uint32_t color
);

void framebuffer_clear(uint32_t color);

void framebuffer_draw_rectangle(
    uint32_t x,
    uint32_t y,
    uint32_t width,
    uint32_t height,
    uint32_t color
);

#endif
