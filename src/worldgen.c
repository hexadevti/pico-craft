// Adapted from Craft's world.c create_world() (MIT, see LICENSE-craft).
// Craft generates whole 32x32 chunks; here every column is generated on its
// own so the world can stream one strip at a time. Craft's rule that trees
// never sit within 4 blocks of a chunk edge is kept (using 32-block chunks) so
// the terrain matches Craft's. Clouds are dropped.
#include <string.h>
#include "config.h"
#include "item.h"
#include "noise.h"
#include "worldgen.h"

#define CRAFT_CHUNK_SIZE 32
#define INFO_BITS 7
#define INFO_SIZE (1 << INFO_BITS)
#define INFO_MASK (INFO_SIZE - 1)
#define INFO_HEIGHT 0x3f
#define INFO_GRASS 0x40
#define INFO_TREE 0x80

#if WORLD_SIZE + 2 * WORLDGEN_MARGIN > INFO_SIZE
#error "column info cache too small for the world window"
#endif

// Toroidal cache of per-column info: bits 0-5 height, bit 6 grass, bit 7 tree.
static uint8_t info[INFO_SIZE * INFO_SIZE];

static inline uint8_t info_at(int x, int z) {
    return info[((x & INFO_MASK) << INFO_BITS) | (z & INFO_MASK)];
}

static uint8_t compute_info(int x, int z) {
    float f = simplex2(x * 0.01f, z * 0.01f, 4, 0.5f, 2);
    float g = simplex2(-x * 0.01f, -z * 0.01f, 2, 0.9f, 2);
    int mh = g * 32 + 16;
    int h = f * mh;
    int t = 12;
    uint8_t flags = INFO_GRASS;
    if (h <= t) {
        h = t;
        flags = 0;
    }
    if (h > MAX_TERRAIN_H) {
        h = MAX_TERRAIN_H;
    }
    if (flags & INFO_GRASS) {
        int dx = x & (CRAFT_CHUNK_SIZE - 1);
        int dz = z & (CRAFT_CHUNK_SIZE - 1);
        int ok = dx - 4 >= 0 && dz - 4 >= 0 &&
            dx + 4 < CRAFT_CHUNK_SIZE && dz + 4 < CRAFT_CHUNK_SIZE;
        if (ok && simplex2(x, z, 6, 0.5f, 2) > 0.84f) {
            flags |= INFO_TREE;
        }
    }
    return (uint8_t)(h | flags);
}

void worldgen_info_fill(int x0, int x1, int z0, int z1) {
    for (int x = x0; x <= x1; x++) {
        for (int z = z0; z <= z1; z++) {
            info[((x & INFO_MASK) << INFO_BITS) | (z & INFO_MASK)] =
                compute_info(x, z);
        }
    }
}

int worldgen_height(int x, int z) {
    return info_at(x, z) & INFO_HEIGHT;
}

void worldgen_column(int x, int z, uint8_t *col) {
    memset(col, 0, WORLD_H);
    uint8_t in = info_at(x, z);
    int h = in & INFO_HEIGHT;
    // sand and grass terrain
    memset(col, (in & INFO_GRASS) ? GRASS : SAND, h);
    if (in & INFO_GRASS) {
        // grass
        if (simplex2(-x * 0.1f, z * 0.1f, 4, 0.8f, 2) > 0.6f) {
            col[h] = TALL_GRASS;
        }
        // flowers
        if (simplex2(x * 0.05f, -z * 0.05f, 4, 0.8f, 2) > 0.7f) {
            int w = 18 + simplex2(x * 0.1f, z * 0.1f, 4, 0.8f, 2) * 7;
            col[h] = w;
        }
    }
    // leaves from any tree whose canopy reaches this column
    for (int ox = -WORLDGEN_MARGIN; ox <= WORLDGEN_MARGIN; ox++) {
        for (int oz = -WORLDGEN_MARGIN; oz <= WORLDGEN_MARGIN; oz++) {
            uint8_t tin = info_at(x + ox, z + oz);
            if (!(tin & INFO_TREE)) {
                continue;
            }
            int th = tin & INFO_HEIGHT;
            for (int y = th + 3; y < th + 8; y++) {
                int d = ox * ox + oz * oz + (y - (th + 4)) * (y - (th + 4));
                if (d < 11) {
                    col[y] = LEAVES;
                }
            }
        }
    }
    // trunk
    if (in & INFO_TREE) {
        for (int y = h; y < h + 7; y++) {
            col[y] = WOOD;
        }
    }
}
