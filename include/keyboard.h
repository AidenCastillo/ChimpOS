#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <stdint.h>
#include <stdbool.h>

#define ESCAPE_KEY 0x01  // Scancode for the Escape key
#define BACKSPACE_KEY 0x0E  // Scancode for the Backspace key

void read_line(char* buffer, int max_len);

bool keyboard_is_key_pressed(int key);
char get_key(char scancode);
char get_scancode(void);
bool keyboard_try_get_scancode(uint8_t* scancode);


#endif
