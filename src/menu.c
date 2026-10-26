#include <stdio.h>
#include "config.h"
#include "hud.h"
#include "item.h"
#include "menu.h"

enum {
    ROW_RESUME, ROW_HELP, ROW_BLOCKS, ROW_WORLD, ROW_NEW, ROW_VIEW, ROW_TIME,
    ROW_CLOUDS, ROW_COLOR, ROW_STATS, ROW_SAVE, ROW_SAVE_QUIT, ROW_QUIT,
    ROW_COUNT,
};

#define ROW_H 9
#define ROW_Y ((FB_H - ROW_COUNT * ROW_H) / 2 + 1)
#define VALUE_X 92

#define PICK_COLS 9
#define PICK_STEP 17
#define PICK_X ((FB_W - PICK_COLS * PICK_STEP + 1) / 2)
#define PICK_ROWS ((item_count + PICK_COLS - 1) / PICK_COLS)
#define PICK_Y ((FB_H - PICK_ROWS * PICK_STEP + 1) / 2)

#define WHITE 0xFFFF
#define GREY 0xA514
#define BAR 0x2945
#define YELLOW 0xFFE0

static const char *const labels[ROW_COUNT] = {
    "RESUME", "HELP", "BLOCKS", "WORLD", "NEW WORLD", "VIEW", "TIME", "CLOUDS",
    "COLORS", "STATS", "SAVE", "SAVE AND QUIT", "QUIT",
};
// Help page: key column, then what it does. 26 characters fit a line.
static const char *const help_lines[][2] = {
    {"IJKL", "MOVE"},
    {"ARROWS", "LOOK"},
    {"SPACE", "JUMP / FLY UP"},
    {"SHIFT C", "FLY DOWN"},
    {"F TAB", "FLYING ON/OFF"},
    {"ENTER", "BREAK BLOCK"},
    {"P BKSP", "PLACE BLOCK"},
    {"Q E 1-9", "SELECT BLOCK"},
    {"B", "BLOCK PICKER"},
    {"F10", "SAVE"},
    {"ESC", "MENU"},
    {"H F1", "THIS HELP"},
};
#define HELP_COUNT ((int)(sizeof(help_lines) / sizeof(help_lines[0])))
#define HELP_Y ((FB_H - HELP_COUNT * ROW_H) / 2 + 1)
#define HELP_X2 62

static const char *const view_names[VIEW_COUNT] = {"SHORT", "MEDIUM", "LONG"};
static const char *const time_names[TIME_COUNT] = {"CYCLE", "DAY", "NIGHT"};

static int row;
static int picking;
static int help;
static int direct;   // picker or help opened straight from the game
static int cursor;
static int confirm_new;

void menu_open(int page) {
    row = ROW_RESUME;
    confirm_new = 0;
    picking = page == MENU_PAGE_PICKER;
    help = page == MENU_PAGE_HELP;
    direct = page != MENU_PAGE_MAIN;
    cursor = -1;
}

int menu_picker_cursor(void) {
    return picking ? cursor : -1;
}

const char *menu_hint(void) {
    if (picking) {
        return NULL;   // the status bar shows the block under the cursor
    }
    if (help) {
        return "PRESS ANY KEY";
    }
    if (confirm_new) {
        return "ENTER AGAIN: NEW WORLD";
    }
    return "ENTER SELECT, ESC RESUME";
}

static int wrap(int v, int d, int n) {
    return ((v + d) % n + n) % n;
}

static MenuAction picker_key(int key, int *item_index) {
    if (cursor < 0) {
        cursor = *item_index;
    }
    switch (key) {
    case MENU_KEY_LEFT: case 'j':
        cursor = wrap(cursor, -1, item_count);
        break;
    case MENU_KEY_RIGHT: case 'l':
        cursor = wrap(cursor, 1, item_count);
        break;
    case MENU_KEY_UP: case 'i':
        if (cursor >= PICK_COLS) cursor -= PICK_COLS;
        break;
    case MENU_KEY_DOWN: case 'k':
        if (cursor + PICK_COLS < item_count) cursor += PICK_COLS;
        break;
    case MENU_KEY_OK:
        *item_index = cursor;
        picking = 0;
        return MENU_PICKED;
    case MENU_KEY_BACK:
        picking = 0;
        return direct ? MENU_RESUME : MENU_NONE;
    }
    return MENU_NONE;
}

// Left/right on a value row.
static MenuAction change(Settings *s, int d) {
    switch (row) {
    case ROW_WORLD:
        s->slot = wrap(s->slot - 1, d, WORLD_SLOTS) + 1;
        return MENU_SLOT;
    case ROW_VIEW:
        s->view = wrap(s->view, d, VIEW_COUNT);
        return MENU_CHANGED;
    case ROW_TIME:
        s->time_mode = wrap(s->time_mode, d, TIME_COUNT);
        return MENU_CHANGED;
    case ROW_CLOUDS:
        s->clouds = !s->clouds;
        return MENU_CHANGED;
    case ROW_COLOR:
        s->color16 = !s->color16;
        return MENU_CHANGED;
    case ROW_STATS:
        s->stats = !s->stats;
        return MENU_CHANGED;
    }
    return MENU_NONE;
}

MenuAction menu_key(int key, Settings *s, int *item_index) {
    if (picking) {
        return picker_key(key, item_index);
    }
    if (help) {
        help = 0;
        return direct ? MENU_RESUME : MENU_NONE;
    }
    if (key != MENU_KEY_OK) {
        confirm_new = 0;
    }
    switch (key) {
    case MENU_KEY_BACK:
        return MENU_RESUME;
    case MENU_KEY_UP: case 'i':
        row = wrap(row, -1, ROW_COUNT);
        return MENU_NONE;
    case MENU_KEY_DOWN: case 'k':
        row = wrap(row, 1, ROW_COUNT);
        return MENU_NONE;
    case MENU_KEY_LEFT: case 'j':
        return change(s, -1);
    case MENU_KEY_RIGHT: case 'l':
        return change(s, 1);
    case 'q':
        return MENU_SAVE_QUIT;
    case 'x':
        return MENU_QUIT;
    case MENU_KEY_OK:
        break;
    default:
        return MENU_NONE;
    }
    switch (row) {
    case ROW_RESUME:
        return MENU_RESUME;
    case ROW_HELP:
        help = 1;
        return MENU_NONE;
    case ROW_BLOCKS:
        picking = 1;
        cursor = *item_index;
        return MENU_NONE;
    case ROW_NEW:
        if (!confirm_new) {
            confirm_new = 1;
            return MENU_NONE;
        }
        confirm_new = 0;
        return MENU_NEW_WORLD;
    case ROW_SAVE:
        return MENU_SAVE;
    case ROW_SAVE_QUIT:
        return MENU_SAVE_QUIT;
    case ROW_QUIT:
        return MENU_QUIT;
    default:
        return change(s, 1);
    }
}

static void draw_picker(uint16_t *fb, int item_index) {
    int c = cursor < 0 ? item_index : cursor;
    for (int i = 0; i < item_count; i++) {
        int x = PICK_X + i % PICK_COLS * PICK_STEP;
        int y = PICK_Y + i / PICK_COLS * PICK_STEP;
        if (i == c || i == item_index) {
            uint16_t col = i == c ? WHITE : GREY;
            for (int k = -1; k <= 16; k++) {
                fb[(y - 1) * FB_W + x + k] = col;
                fb[(y + 16) * FB_W + x + k] = col;
                fb[(y + k) * FB_W + x - 1] = col;
                fb[(y + k) * FB_W + x + 16] = col;
            }
        }
        hud_fb_item(fb, x, y, items[i]);
    }
}

void menu_draw(uint16_t *fb, const Settings *s, int item_index) {
    hud_fb_dim(fb);
    if (picking) {
        draw_picker(fb, item_index);
        return;
    }
    if (help) {
        for (int i = 0; i < HELP_COUNT; i++) {
            int y = HELP_Y + i * ROW_H;
            hud_fb_text(fb, 8, y, help_lines[i][0], YELLOW);
            hud_fb_text(fb, HELP_X2, y, help_lines[i][1], WHITE);
        }
        return;
    }
    for (int i = 0; i < ROW_COUNT; i++) {
        int y = ROW_Y + i * ROW_H;
        uint16_t col = GREY;
        if (i == row) {
            for (int yy = y - 1; yy < y + ROW_H - 1; yy++) {
                for (int x = 0; x < FB_W; x++) {
                    fb[yy * FB_W + x] = BAR;
                }
            }
            col = WHITE;
        }
        hud_fb_text(fb, 8, y, labels[i], col);
        char v[16];
        v[0] = 0;
        switch (i) {
        case ROW_WORLD:
            snprintf(v, sizeof(v), "< %d >", s->slot);
            break;
        case ROW_NEW:
            if (confirm_new) snprintf(v, sizeof(v), "SURE?");
            break;
        case ROW_VIEW:
            snprintf(v, sizeof(v), "< %s >", view_names[s->view]);
            break;
        case ROW_TIME:
            snprintf(v, sizeof(v), "< %s >", time_names[s->time_mode]);
            break;
        case ROW_CLOUDS:
            snprintf(v, sizeof(v), "< %s >", s->clouds ? "ON" : "OFF");
            break;
        case ROW_COLOR:
            snprintf(v, sizeof(v), "< %s >", s->color16 ? "16 BIT" : "18 BIT");
            break;
        case ROW_STATS:
            snprintf(v, sizeof(v), "< %s >", s->stats ? "ON" : "OFF");
            break;
        }
        hud_fb_text(fb, VALUE_X, y, v, i == ROW_NEW ? YELLOW : col);
    }
}
