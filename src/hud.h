// The 320x80 status panel under the 3D view, the crosshair, and helpers that
// draw text and block icons into the framebuffer for the menus.
#ifndef HUD_H_
#define HUD_H_

#include <stdint.h>
#include "player.h"

typedef struct {
    const Player *player;
    int fps;
    int item_index;      // highlighted hotbar entry (index into items[])
    const char *msg;     // replaces line 2 when set
    const char *stats;   // replaces the coordinates on line 1 when set
    int clock;           // minutes since midnight (right of line 1), -1 = none
    int slot;            // world slot (right of line 2), 0 = none
} HudInfo;

// Update the panel contents. Returns 1 if the panel needs to be redrawn.
int hud_update(const HudInfo *h);

// Force the next hud_update to report a redraw.
void hud_invalidate(void);

// Render panel row y (0..HUD_H-1) as LCD_W RGB565 pixels.
void hud_render_line(int y, uint16_t *out);

// Draw the crosshair into the center of the framebuffer.
void hud_draw_crosshair(uint16_t *fb);

// Framebuffer drawing for menus: 5x7 text (6 px per character), halving the
// brightness of the whole frame, and a 16x16 block icon.
void hud_fb_text(uint16_t *fb, int x, int y, const char *s, uint16_t color);
void hud_fb_dim(uint16_t *fb);
void hud_fb_item(uint16_t *fb, int x, int y, int w);

// Display name of block w.
const char *hud_item_name(int w, char *buf, int len);

#endif
