#ifndef MOUSE_H
#define MOUSE_H

#include <stdint.h>

typedef struct
{
    int32_t x;
    int32_t y;
    int32_t scroll;

    uint8_t left_button;
    uint8_t right_button;
    uint8_t middle_button;
} mouse_state_t;

void mouse_initialize(void);
void mouse_interrupt_handler(void);
void mouse_get_state(mouse_state_t *state);
void mouse_set_bounds(uint32_t width, uint32_t height);

#endif