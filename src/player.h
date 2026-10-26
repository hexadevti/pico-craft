// Player movement, collision and block hit-testing, adapted from Craft's
// main.c (MIT, see LICENSE-craft). Blocks are unit cubes centered on integer
// coordinates, as in Craft; the camera sits at (x, y, z).
#ifndef PLAYER_H
#define PLAYER_H

typedef struct {
    float x, y, z;
    float rx, ry;     // yaw and pitch in radians (Craft convention)
    float dy;         // vertical velocity
    int flying;
} Player;

typedef struct {
    int forward, strafe;   // -1, 0, 1 (forward: -1 is forward, as Craft's sz)
    int turn, pitch;       // -1, 0, 1
    int jump, descend;
} PlayerInput;

void player_spawn(Player *p, float x, float z);
void player_update(Player *p, const PlayerInput *in, float dt);

void get_sight_vector(float rx, float ry, float *vx, float *vy, float *vz);

// Cast from the eye. Returns the block hit (0 if none); *hx/*hy/*hz get the
// hit block and *px/*py/*pz the empty cell in front of it.
int player_hit_test(const Player *p, int *hx, int *hy, int *hz,
    int *px, int *py, int *pz);

// Break the targeted block / place block w in front of it. Return 1 on change.
int player_break(const Player *p);
int player_place(const Player *p, int w);

#endif
