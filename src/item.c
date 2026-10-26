// Adapted from Craft's item.c (MIT, see LICENSE-craft).
#include "item.h"

const unsigned char items[] = {
    // items the user can build
    GRASS, SAND, STONE, BRICK, WOOD, CEMENT, DIRT, PLANK, SNOW,
    GLASS, COBBLE, LIGHT_STONE, DARK_STONE, CHEST, LEAVES, TALL_GRASS,
    YELLOW_FLOWER, RED_FLOWER, PURPLE_FLOWER, SUN_FLOWER, WHITE_FLOWER,
    BLUE_FLOWER,
    32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
    48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63,
};

const int item_count = sizeof(items) / sizeof(items[0]);

// Craft tile numbers; tools/make_textures.py must emit every tile used here.
#define C(t) {t, t, t, t, t, t}
const unsigned char blocks[BLOCK_TYPES][6] = {
    // w => (left, right, top, bottom, front, back) tiles
    {0, 0, 0, 0, 0, 0}, // 0 - empty
    {16, 16, 32, 0, 16, 16}, // 1 - grass
    C(1), // 2 - sand
    C(2), // 3 - stone
    C(3), // 4 - brick
    {20, 20, 36, 4, 20, 20}, // 5 - wood
    C(5), // 6 - cement
    C(6), // 7 - dirt
    C(7), // 8 - plank
    {24, 24, 40, 8, 24, 24}, // 9 - snow
    C(9), // 10 - glass
    C(10), // 11 - cobble
    C(11), // 12 - light stone
    C(12), // 13 - dark stone
    C(13), // 14 - chest
    C(14), // 15 - leaves
    C(0), // 16 - cloud (unused)
    C(0), C(0), C(0), C(0), C(0), C(0), C(0), // 17-23 plants
    C(0), C(0), C(0), C(0), C(0), C(0), C(0), C(0), // 24-31
    C(176), C(177), C(178), C(179), C(180), C(181), C(182), C(183),
    C(184), C(185), C(186), C(187), C(188), C(189), C(190), C(191),
    C(192), C(193), C(194), C(195), C(196), C(197), C(198), C(199),
    C(200), C(201), C(202), C(203), C(204), C(205), C(206), C(207),
};
#undef C

const unsigned char plants[BLOCK_TYPES] = {
    // w => tile
    [TALL_GRASS] = 48,
    [YELLOW_FLOWER] = 49,
    [RED_FLOWER] = 50,
    [PURPLE_FLOWER] = 51,
    [SUN_FLOWER] = 52,
    [WHITE_FLOWER] = 53,
    [BLUE_FLOWER] = 54,
};

int is_plant(int w) {
    return w >= TALL_GRASS && w <= BLUE_FLOWER;
}

int is_obstacle(int w) {
    if (is_plant(w)) {
        return 0;
    }
    return w != EMPTY && w != CLOUD;
}

int is_transparent(int w) {
    return w == EMPTY || w == GLASS || w == LEAVES || is_plant(w);
}

int is_destructable(int w) {
    return w != EMPTY && w != CLOUD;
}
