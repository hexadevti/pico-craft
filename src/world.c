#include "item.h"
#include "noise.h"
#include "world.h"
#include "worldgen.h"

// Window covers [center + LO, center + HI] on x and z.
#define LO (-(WORLD_SIZE / 2))
#define HI (WORLD_SIZE / 2 - 1)

uint8_t world_grid[WORLD_SIZE * WORLD_SIZE * WORLD_H];
Edit world_edits[MAX_EDITS];
int world_edit_count;
int world_edits_dirty;
uint32_t world_seed;
int world_top;

static int center_x, center_z;   // window center
static int info_x, info_z;       // center of the column info cache

typedef void (*FillFunc)(int x0, int x1, int z0, int z1);

static void info_fill(int x0, int x1, int z0, int z1) {
    worldgen_info_fill(x0, x1, z0, z1);
}

static void blocks_fill(int x0, int x1, int z0, int z1) {
    for (int x = x0; x <= x1; x++) {
        for (int z = z0; z <= z1; z++) {
            uint8_t *col = &world_grid[WORLD_INDEX(x, 0, z)];
            worldgen_column(x, z, col);
            int y = WORLD_H - 1;
            while (y > world_top && !col[y]) {
                y--;
            }
            if (y > world_top) {
                world_top = y;
            }
        }
    }
    for (int i = 0; i < world_edit_count; i++) {
        Edit *e = &world_edits[i];
        if (e->x >= x0 && e->x <= x1 && e->z >= z0 && e->z <= z1) {
            world_grid[WORLD_INDEX(e->x, e->y, e->z)] = e->w;
            if (e->w && e->y > world_top) {
                world_top = e->y;
            }
        }
    }
}

// Move a window [c + lo, c + hi] from (*cx, *cz) to (nx, nz), filling every
// strip that comes into range.
static void scroll(int *cx, int *cz, int nx, int nz, int lo, int hi,
    FillFunc fill)
{
    int span = hi - lo + 1;
    if (nx - *cx >= span || *cx - nx >= span ||
        nz - *cz >= span || *cz - nz >= span)
    {
        *cx = nx; *cz = nz;
        fill(nx + lo, nx + hi, nz + lo, nz + hi);
        return;
    }
    while (*cx < nx) {
        (*cx)++;
        fill(*cx + hi, *cx + hi, *cz + lo, *cz + hi);
    }
    while (*cx > nx) {
        (*cx)--;
        fill(*cx + lo, *cx + lo, *cz + lo, *cz + hi);
    }
    while (*cz < nz) {
        (*cz)++;
        fill(*cx + lo, *cx + hi, *cz + hi, *cz + hi);
    }
    while (*cz > nz) {
        (*cz)--;
        fill(*cx + lo, *cx + hi, *cz + lo, *cz + lo);
    }
}

void world_set_seed(uint32_t s) {
    world_seed = s;
    seed(s);
}

void world_init(int cx, int cz) {
    world_top = 0;
    info_x = center_x = cx;
    info_z = center_z = cz;
    info_fill(cx + LO - WORLDGEN_MARGIN, cx + HI + WORLDGEN_MARGIN,
        cz + LO - WORLDGEN_MARGIN, cz + HI + WORLDGEN_MARGIN);
    blocks_fill(cx + LO, cx + HI, cz + LO, cz + HI);
}

void world_recenter(int cx, int cz) {
    if (cx == center_x && cz == center_z) {
        return;
    }
    scroll(&info_x, &info_z, cx, cz,
        LO - WORLDGEN_MARGIN, HI + WORLDGEN_MARGIN, info_fill);
    scroll(&center_x, &center_z, cx, cz, LO, HI, blocks_fill);
}

static int in_window(int x, int y, int z) {
    return x - center_x >= LO && x - center_x <= HI &&
        z - center_z >= LO && z - center_z <= HI &&
        y >= 0 && y < WORLD_H;
}

int world_get(int x, int y, int z) {
    if (!in_window(x, y, z)) {
        return 0;
    }
    return world_grid[WORLD_INDEX(x, y, z)];
}

int world_set(int x, int y, int z, int w) {
    if (!in_window(x, y, z)) {
        return 0;
    }
    int i;
    for (i = 0; i < world_edit_count; i++) {
        Edit *e = &world_edits[i];
        if (e->x == x && e->y == y && e->z == z) {
            break;
        }
    }
    if (i == world_edit_count) {
        if (world_edit_count == MAX_EDITS) {
            return 0;
        }
        world_edit_count++;
    }
    Edit *e = &world_edits[i];
    e->x = x; e->y = y; e->z = z; e->w = w; e->pad = 0;
    world_grid[WORLD_INDEX(x, y, z)] = w;
    if (w && y > world_top) {
        world_top = y;
    }
    world_edits_dirty = 1;
    return 1;
}

int world_highest_block(int x, int z) {
    for (int y = WORLD_H - 1; y >= 0; y--) {
        if (is_obstacle(world_get(x, y, z))) {
            return y;
        }
    }
    return -1;
}
