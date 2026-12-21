
#ifndef KEYBOARD_H
#define KEYBOARD_H

void keyboard_initialize(void);
void keyboard_interrupt_handler(void);

char keyboard_read_char(void);
int keyboard_has_input(void);

#endif
