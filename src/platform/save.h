// World edits, player state and menu settings in files on the SD card.
#ifndef SAVE_H_
#define SAVE_H_

#include <stdbool.h>
#include <stdint.h>
#include "../player.h"
#include "../settings.h"

typedef struct {
    uint32_t seed;        // terrain seed (0 = the original Craft terrain)
    float time_of_day;    // 0..1, see DAY_LENGTH
} SaveInfo;

// Load world slot 1..WORLD_SLOTS: the edit list into world_edits, the rest
// into *p and *info. Returns false if there is no card or no valid save; the
// edit list is then empty and *p, *info are untouched.
bool save_load(int slot, Player *p, SaveInfo *info);

// Write the edit list, player state and *info. Returns false if there is no
// card or the write failed; the previous save is then kept.
bool save_write(int slot, const Player *p, const SaveInfo *info);

// Menu settings. settings_load fills in defaults for anything missing.
bool settings_load(Settings *s);
bool settings_save(const Settings *s);

// One line for PicoMultiLoader to show when its menu opens (/pml/exit.txt).
// Does nothing if the card has no /pml folder, so other loaders never see it.
void save_exit_message(const char *msg);

#endif
