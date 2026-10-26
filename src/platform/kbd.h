// PicoCalc keyboard: an STM32 on i2c1 that reports key events from a FIFO.
#ifndef KBD_H_
#define KBD_H_

#include <stdbool.h>
#include <stdint.h>

#define KEY_BACKSPACE 0x08
#define KEY_TAB 0x09
#define KEY_ENTER 0x0A
#define KEY_ALT 0xA1
#define KEY_SHIFT_L 0xA2
#define KEY_SHIFT_R 0xA3
#define KEY_CTRL 0xA5
#define KEY_ESC 0xB1
#define KEY_LEFT 0xB4
#define KEY_UP 0xB5
#define KEY_DOWN 0xB6
#define KEY_RIGHT 0xB7
#define KEY_F1 0x81
#define KEY_F10 0x90

void kbd_init(void);

// Read pending events. Call once per frame.
void kbd_poll(uint32_t now_ms);

// Is the key held? Letters are reported in lowercase.
bool kbd_down(int key);

// Next key that went down since the last call, or -1.
int kbd_pop_press(void);

#endif
