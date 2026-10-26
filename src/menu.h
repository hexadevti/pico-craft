// Pause menu and block picker, drawn over the frozen 3D view.
#ifndef MENU_H_
#define MENU_H_

#include <stdint.h>
#include "settings.h"

// Keys the menu understands besides letters.
enum {
    MENU_KEY_UP = 0x100, MENU_KEY_DOWN, MENU_KEY_LEFT, MENU_KEY_RIGHT,
    MENU_KEY_OK, MENU_KEY_BACK,
};

typedef enum {
    MENU_NONE,        // nothing to do, but the menu may need a redraw
    MENU_RESUME,
    MENU_PICKED,      // *item_index changed; resume
    MENU_SLOT,        // s->slot changed: save this world, load that slot
    MENU_NEW_WORLD,   // replace this slot with a new random world
    MENU_CHANGED,     // a setting in *s changed
    MENU_SAVE,
    MENU_SAVE_QUIT,
    MENU_QUIT,
} MenuAction;

// What menu_open shows first. Esc from the picker or help page goes back to
// the game when it was opened directly, else to the menu.
enum { MENU_PAGE_MAIN, MENU_PAGE_PICKER, MENU_PAGE_HELP };

void menu_open(int page);
MenuAction menu_key(int key, Settings *s, int *item_index);

// Draw over fb (which holds the 3D view).
void menu_draw(uint16_t *fb, const Settings *s, int item_index);

// While picking, the block under the cursor (index into items[]), else -1.
int menu_picker_cursor(void);

// Hint for the status bar, or NULL.
const char *menu_hint(void);

#endif
