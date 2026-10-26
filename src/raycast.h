// Software voxel renderer: one DDA ray per framebuffer pixel through
// world_grid. Rows can be rendered by several cores in parallel once
// raycast_begin_frame() has run.
#ifndef RAYCAST_H
#define RAYCAST_H

#include <stdint.h>
#include "player.h"

#ifdef PICOCRAFT_DEVICE
// Same section as the SDK's __not_in_flash_func: copied to SRAM at boot.
#define HOT __attribute__((noinline, section(".time_critical.picocraft")))
#else
#define HOT
#endif

// Transparent texel value (same as TEX_KEY in the generated textures.h).
#define TEX_KEY_COLOR 0xF81F

void raycast_init(void);

// 16x16 RGB565 pixels of a Craft tile number (row 0 at the top).
const uint16_t *raycast_tile(int craft_tile);

typedef struct {
    float view;          // ray length in blocks, fog ends here (< WORLD_SIZE / 2)
    float daylight;      // 0 = night .. 1 = full day
    float cloud_shift;   // cloud drift along x, in blocks
    int clouds;
} RenderSettings;

// Set up camera, light and sky for this frame. Call before raycast_rows.
void raycast_begin_frame(const Player *p, const RenderSettings *rs);

// Render rows y0, y0+ystep, ... < y1 of the FB_W x FB_H RGB565 framebuffer.
void raycast_rows(uint16_t *fb, int y0, int y1, int ystep);

#endif
