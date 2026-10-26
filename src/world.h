// The loaded world: a WORLD_SIZE x WORLD_H x WORLD_SIZE block grid kept
// centered on the player. Storage is toroidal, so moving one block only
// regenerates the one strip of columns that came into range.
#ifndef WORLD_H_
#define WORLD_H_

#include <stdint.h>
#include "config.h"

#define WORLD_INDEX(x, y, z) \
    ((((x) & WORLD_MASK) << (WORLD_BITS + 6)) | (((z) & WORLD_MASK) << 6) | (y))

#if WORLD_H != 64
#error "WORLD_INDEX assumes WORLD_H == 64"
#endif

typedef struct {
    int16_t x, z;
    uint8_t y, w;
    uint16_t pad;
} Edit;

extern uint8_t world_grid[WORLD_SIZE * WORLD_SIZE * WORLD_H];
extern Edit world_edits[MAX_EDITS];
extern int world_edit_count;
extern int world_edits_dirty;   // edits changed since the last save
extern uint32_t world_seed;     // terrain seed; 0 is Craft's original world
// No block in the window is above this y (it only grows between world_init
// calls), so rays climbing past it can stop.
extern int world_top;

// Switch terrain to another seed. Call world_init afterwards.
void world_set_seed(uint32_t seed);

// Load everything around block column (cx, cz). Call once at start and after
// loading saved edits.
void world_init(int cx, int cz);

// Keep the window centered on (cx, cz), generating strips that came into view.
void world_recenter(int cx, int cz);

// Block at (x, y, z); 0 outside the loaded window or height range.
int world_get(int x, int y, int z);

// Change a block and record it in the edit list. Returns 0 if the block is
// outside the window or the edit list is full.
int world_set(int x, int y, int z, int w);

// y of the topmost obstacle at column (x, z), or -1.
int world_highest_block(int x, int z);

#endif
