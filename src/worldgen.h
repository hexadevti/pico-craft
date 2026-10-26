// Terrain generation, adapted from Craft's world.c (MIT, see LICENSE-craft).
#ifndef WORLDGEN_H
#define WORLDGEN_H

#include <stdint.h>

// Tree canopies reach this far from the trunk, so column info must be cached
// this far beyond the loaded window.
#define WORLDGEN_MARGIN 3

// Compute cached per-column info (height, grass, tree) for a rectangle.
void worldgen_info_fill(int x0, int x1, int z0, int z1);

// Write the generated blocks of column (x, z) into col[0..WORLD_H-1].
// Needs info for x-3..x+3, z-3..z+3 to have been filled.
void worldgen_column(int x, int z, uint8_t *col);

// Height of the terrain surface (first air block) at (x, z), from the cache.
int worldgen_height(int x, int z);

#endif
