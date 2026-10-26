// Options the pause menu changes. Saved on the SD card by the platform layer.
#ifndef SETTINGS_H_
#define SETTINGS_H_

#include <stdint.h>

#define WORLD_SLOTS 4

enum { VIEW_SHORT, VIEW_MEDIUM, VIEW_LONG, VIEW_COUNT };
enum { TIME_CYCLE, TIME_DAY, TIME_NIGHT, TIME_COUNT };

typedef struct {
    uint8_t slot;        // world 1..WORLD_SLOTS
    uint8_t view;        // VIEW_*
    uint8_t time_mode;   // TIME_*
    uint8_t clouds;
    uint8_t color16;     // 16-bit LCD pixels (never saved, see save.c)
    uint8_t stats;       // timings instead of coordinates in the HUD
} Settings;

static inline Settings settings_default(void) {
    Settings s = {1, VIEW_LONG, TIME_CYCLE, 1, 0, 0};
    return s;
}

#endif
