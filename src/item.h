// Block ids and tile tables, adapted from Craft's item.h (MIT, see LICENSE-craft).
#ifndef ITEM_H
#define ITEM_H

#define EMPTY 0
#define GRASS 1
#define SAND 2
#define STONE 3
#define BRICK 4
#define WOOD 5
#define CEMENT 6
#define DIRT 7
#define PLANK 8
#define SNOW 9
#define GLASS 10
#define COBBLE 11
#define LIGHT_STONE 12
#define DARK_STONE 13
#define CHEST 14
#define LEAVES 15
#define CLOUD 16
#define TALL_GRASS 17
#define YELLOW_FLOWER 18
#define RED_FLOWER 19
#define PURPLE_FLOWER 20
#define SUN_FLOWER 21
#define WHITE_FLOWER 22
#define BLUE_FLOWER 23
#define COLOR_00 32
#define COLOR_31 63
#define BLOCK_TYPES 64

// Face order (as in Craft): left (-x), right (+x), top (+y), bottom (-y),
// front (-z), back (+z).
enum { FACE_LEFT, FACE_RIGHT, FACE_TOP, FACE_BOTTOM, FACE_FRONT, FACE_BACK };

extern const unsigned char items[];
extern const int item_count;
extern const unsigned char blocks[BLOCK_TYPES][6];
extern const unsigned char plants[BLOCK_TYPES];

int is_plant(int w);
int is_obstacle(int w);
int is_transparent(int w);
int is_destructable(int w);

#endif
