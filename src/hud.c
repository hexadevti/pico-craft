#include <math.h>
#include <stdio.h>
#include <string.h>
#include "config.h"
#include "hud.h"
#include "item.h"
#include "raycast.h"

#define BG 0x2104
#define FG 0xFFFF
#define DIM 0x8410
#define SLOTS 9
#define SLOT 32
#define SLOT_STEP 35
#define SLOT_X ((LCD_W - SLOTS * SLOT_STEP + 3) / 2)
#define SLOT_Y 6
#define TEXT_SCALE 2
#define CHAR_W (6 * TEXT_SCALE)
#define LINE1_Y 46
#define LINE2_Y 64
#define TEXT_X 8
#define MAX_CHARS (LCD_W / CHAR_W)

// 5x7 glyphs for ASCII 32..95, one byte per row, bit 4 = leftmost column.
static const uint8_t font[64][7] = {
    ['!' - 32] = {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04},
    ['%' - 32] = {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03},
    ['(' - 32] = {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02},
    [')' - 32] = {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08},
    ['+' - 32] = {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00},
    [',' - 32] = {0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08},
    ['-' - 32] = {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00},
    ['.' - 32] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C},
    ['/' - 32] = {0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10},
    ['0' - 32] = {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E},
    ['1' - 32] = {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
    ['2' - 32] = {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F},
    ['3' - 32] = {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},
    ['4' - 32] = {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02},
    ['5' - 32] = {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
    ['6' - 32] = {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E},
    ['7' - 32] = {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    ['8' - 32] = {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},
    ['9' - 32] = {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},
    [':' - 32] = {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00},
    ['<' - 32] = {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02},
    ['=' - 32] = {0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00},
    ['>' - 32] = {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08},
    ['?' - 32] = {0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04},
    ['A' - 32] = {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
    ['B' - 32] = {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E},
    ['C' - 32] = {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E},
    ['D' - 32] = {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C},
    ['E' - 32] = {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F},
    ['F' - 32] = {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10},
    ['G' - 32] = {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F},
    ['H' - 32] = {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
    ['I' - 32] = {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},
    ['J' - 32] = {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C},
    ['K' - 32] = {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},
    ['L' - 32] = {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},
    ['M' - 32] = {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11},
    ['N' - 32] = {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11},
    ['O' - 32] = {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},
    ['P' - 32] = {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},
    ['Q' - 32] = {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D},
    ['R' - 32] = {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11},
    ['S' - 32] = {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E},
    ['T' - 32] = {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
    ['U' - 32] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},
    ['V' - 32] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04},
    ['W' - 32] = {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A},
    ['X' - 32] = {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11},
    ['Y' - 32] = {0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04},
    ['Z' - 32] = {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F},
};

static const char *const item_names[] = {
    "", "GRASS", "SAND", "STONE", "BRICK", "WOOD", "CEMENT", "DIRT",
    "PLANK", "SNOW", "GLASS", "COBBLE", "LIGHT STONE", "DARK STONE",
    "CHEST", "LEAVES", "CLOUD", "TALL GRASS", "YELLOW FLOWER",
    "RED FLOWER", "PURPLE FLOWER", "SUN FLOWER", "WHITE FLOWER",
    "BLUE FLOWER",
};

static char line1[MAX_CHARS + 1], line1r[12];
static char line2[MAX_CHARS + 1], line2r[12];
static int sel = -1;          // selected index into items[]
static int invalid = 1;

static int glyph_index(int c) {
    if (c >= 'a' && c <= 'z') c -= 32;
    return c < 32 || c > 95 ? -1 : c - 32;
}

static void draw_text(uint16_t *out, int y, int ty, int x, const char *s) {
    int gy = (y - ty) / TEXT_SCALE;
    if (y < ty || gy >= 7) {
        return;
    }
    for (; *s && x + CHAR_W <= LCD_W; s++, x += CHAR_W) {
        int c = glyph_index(*s);
        if (c < 0) continue;
        uint8_t bits = font[c][gy];
        for (int gx = 0; gx < 5; gx++) {
            if (bits & (0x10 >> gx)) {
                for (int k = 0; k < TEXT_SCALE; k++) {
                    out[x + gx * TEXT_SCALE + k] = FG;
                }
            }
        }
    }
}

static const uint16_t *item_tile(int w) {
    int t = is_plant(w) ? plants[w] : blocks[w][FACE_FRONT];
    return raycast_tile(t);
}

const char *hud_item_name(int w, char *buf, int len) {
    if (w < COLOR_00) {
        return item_names[w];
    }
    snprintf(buf, len, "COLOR %d", w - COLOR_00);
    return buf;
}

int hud_update(const HudInfo *h) {
    char a[sizeof(line1)], b[sizeof(line2)], ar[sizeof(line1r)], br[sizeof(line2r)];
    char name[16];
    const Player *p = h->player;
    // Leave room for the right-hand fields.
    int left = MAX_CHARS - 6;
    if (h->stats) {
        snprintf(a, sizeof(a), "%.*s", left, h->stats);
    }
    else {
        snprintf(a, sizeof(a), "X%d Y%d Z%d%s",
            (int)roundf(p->x), (int)roundf(p->y), (int)roundf(p->z),
            p->flying ? " FLY" : "");
        a[left] = 0;
    }
    if (h->msg && *h->msg) {
        snprintf(b, sizeof(b), "%s", h->msg);
    }
    else {
        snprintf(b, sizeof(b), "FPS %d %s", h->fps,
            hud_item_name(items[h->item_index], name, sizeof(name)));
        b[left] = 0;
    }
    ar[0] = br[0] = 0;
    if (h->clock >= 0) {
        snprintf(ar, sizeof(ar), "%02d:%02d", h->clock / 60 % 24, h->clock % 60);
    }
    // A message may use the whole line.
    if (h->slot > 0 && strlen(b) <= (size_t)left) {
        snprintf(br, sizeof(br), "W%d", h->slot);
    }
    int dirty = invalid || sel != h->item_index || strcmp(a, line1) ||
        strcmp(b, line2) || strcmp(ar, line1r) || strcmp(br, line2r);
    invalid = 0;
    sel = h->item_index;
    strcpy(line1, a);
    strcpy(line2, b);
    strcpy(line1r, ar);
    strcpy(line2r, br);
    return dirty;
}

void hud_invalidate(void) {
    invalid = 1;
}

void hud_render_line(int y, uint16_t *out) {
    for (int x = 0; x < LCD_W; x++) {
        out[x] = BG;
    }
    if (y >= SLOT_Y - 2 && y < SLOT_Y + SLOT + 2 && sel >= 0) {
        int page = sel / SLOTS * SLOTS;
        for (int i = 0; i < SLOTS && page + i < item_count; i++) {
            int sx = SLOT_X + i * SLOT_STEP;
            int selected = page + i == sel;
            if (y < SLOT_Y || y >= SLOT_Y + SLOT) {
                if (selected) {
                    for (int x = sx - 2; x < sx + SLOT + 2; x++) out[x] = FG;
                }
                continue;
            }
            if (selected) {
                out[sx - 2] = out[sx - 1] = FG;
                out[sx + SLOT] = out[sx + SLOT + 1] = FG;
            }
            const uint16_t *tile = item_tile(items[page + i]);
            const uint16_t *trow = tile + ((y - SLOT_Y) * 16 / SLOT) * 16;
            for (int x = 0; x < SLOT; x++) {
                uint16_t c = trow[x * 16 / SLOT];
                out[sx + x] = c == TEX_KEY_COLOR ? (selected ? DIM : BG) : c;
            }
        }
    }
    draw_text(out, y, LINE1_Y, TEXT_X, line1);
    draw_text(out, y, LINE2_Y, TEXT_X, line2);
    int r1 = LCD_W - TEXT_X - (int)strlen(line1r) * CHAR_W + TEXT_SCALE;
    int r2 = LCD_W - TEXT_X - (int)strlen(line2r) * CHAR_W + TEXT_SCALE;
    draw_text(out, y, LINE1_Y, r1, line1r);
    draw_text(out, y, LINE2_Y, r2, line2r);
}

void hud_draw_crosshair(uint16_t *fb) {
    int cx = FB_W / 2, cy = FB_H / 2;
    for (int i = -4; i <= 4; i++) {
        fb[cy * FB_W + cx + i] ^= 0xFFFF;
        if (i) {
            fb[(cy + i) * FB_W + cx] ^= 0xFFFF;
        }
    }
}

void hud_fb_text(uint16_t *fb, int x, int y, const char *s, uint16_t color) {
    for (; *s && x + 5 <= FB_W; s++, x += 6) {
        int c = glyph_index(*s);
        if (c < 0) continue;
        for (int gy = 0; gy < 7; gy++) {
            if ((unsigned)(y + gy) >= FB_H) continue;
            uint8_t bits = font[c][gy];
            for (int gx = 0; gx < 5; gx++) {
                if (bits & (0x10 >> gx)) {
                    fb[(y + gy) * FB_W + x + gx] = color;
                }
            }
        }
    }
}

void hud_fb_dim(uint16_t *fb) {
    for (int i = 0; i < FB_W * FB_H; i++) {
        fb[i] = (fb[i] >> 2) & 0x39E7;   // quarter brightness
    }
}

void hud_fb_item(uint16_t *fb, int x, int y, int w) {
    const uint16_t *tile = item_tile(w);
    for (int ty = 0; ty < 16; ty++) {
        for (int tx = 0; tx < 16; tx++) {
            uint16_t c = tile[ty * 16 + tx];
            if (c != TEX_KEY_COLOR) {
                fb[(y + ty) * FB_W + x + tx] = c;
            }
        }
    }
}
