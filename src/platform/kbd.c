// Protocol from clockworkpi/PicoCalc Code/picocalc_keyboard: write register
// 0x09, read [state, key]; [0, 0] means the FIFO is empty. The firmware
// reports a held printable or arrow key as repeated "pressed" events (about
// every 300 ms) and other keys as "hold", and Shift changes the reported code
// (letter case, symbols), so a release can carry a different code than its
// press. We keep a held set refreshed by every press/hold event and expire
// keys that go quiet, which covers lost or mismatched releases.
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "kbd.h"

#define KBD_I2C i2c1
#define PIN_SDA 6
#define PIN_SCL 7
#define KBD_ADDR 0x1F
#define KBD_HZ 100000
#ifndef KBD_READ_DELAY_US
#define KBD_READ_DELAY_US 500      // stock demo: 16 ms
#endif
#define KBD_MAX_EVENTS 8           // per poll
#define HOLD_EXPIRE_MS 700

#define STATE_PRESSED 1
#define STATE_HOLD 2
#define STATE_RELEASED 3

static uint32_t held_until[256];
static bool held[256];
static uint8_t queue[16];
static int queue_head, queue_tail;

void kbd_init(void) {
    i2c_init(KBD_I2C, KBD_HZ);
    gpio_set_function(PIN_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_SDA);
    gpio_pull_up(PIN_SCL);
}

static int normalize(int key) {
    if (key >= 'A' && key <= 'Z') {
        return key - 'A' + 'a';
    }
    return key;
}

static bool read_event(int *state, int *key) {
    uint8_t reg = 0x09, buf[2];
    if (i2c_write_timeout_us(KBD_I2C, KBD_ADDR, &reg, 1, false, 5000) != 1) {
        return false;
    }
    sleep_us(KBD_READ_DELAY_US);
    if (i2c_read_timeout_us(KBD_I2C, KBD_ADDR, buf, 2, false, 5000) != 2) {
        return false;
    }
    *state = buf[0];
    *key = buf[1];
    return buf[0] != 0 || buf[1] != 0;
}

void kbd_poll(uint32_t now_ms) {
    for (int i = 0; i < KBD_MAX_EVENTS; i++) {
        int state, key;
        if (!read_event(&state, &key)) {
            break;
        }
        key = normalize(key);
        if (state == STATE_PRESSED || state == STATE_HOLD) {
            if (!held[key]) {
                held[key] = true;
                int next = (queue_tail + 1) % (int)sizeof(queue);
                if (next != queue_head) {
                    queue[queue_tail] = key;
                    queue_tail = next;
                }
            }
            held_until[key] = now_ms + HOLD_EXPIRE_MS;
        }
        else if (state == STATE_RELEASED) {
            held[key] = false;
        }
    }
    for (int k = 0; k < 256; k++) {
        if (held[k] && (int32_t)(now_ms - held_until[k]) > 0) {
            held[k] = false;
        }
    }
}

bool kbd_down(int key) {
    return held[normalize(key) & 255];
}

int kbd_pop_press(void) {
    if (queue_head == queue_tail) {
        return -1;
    }
    int key = queue[queue_head];
    queue_head = (queue_head + 1) % (int)sizeof(queue);
    return key;
}
