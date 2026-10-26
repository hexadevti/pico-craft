// Adapted from Craft's main.c: get_sight_vector, get_motion_vector, collide,
// player_intersects_block, handle_movement, on_left_click/on_right_click
// (MIT, see LICENSE-craft). Craft's fixed-step hit test is replaced by an
// exact voxel DDA.
#include <math.h>
#include "config.h"
#include "item.h"
#include "player.h"
#include "world.h"

#define RADIANS(d) ((d) * 3.14159265f / 180)

void get_sight_vector(float rx, float ry, float *vx, float *vy, float *vz) {
    float m = cosf(ry);
    *vx = cosf(rx - RADIANS(90)) * m;
    *vy = sinf(ry);
    *vz = sinf(rx - RADIANS(90)) * m;
}

static void get_motion_vector(int flying, int sz, int sx, float rx, float ry,
    float *vx, float *vy, float *vz)
{
    *vx = 0; *vy = 0; *vz = 0;
    if (!sz && !sx) {
        return;
    }
    float strafe = atan2f(sz, sx);
    if (flying) {
        float m = cosf(ry);
        float y = sinf(ry);
        if (sx) {
            if (!sz) {
                y = 0;
            }
            m = 1;
        }
        if (sz > 0) {
            y = -y;
        }
        *vx = cosf(rx + strafe) * m;
        *vy = y;
        *vz = sinf(rx + strafe) * m;
    }
    else {
        *vx = cosf(rx + strafe);
        *vy = 0;
        *vz = sinf(rx + strafe);
    }
}

static int collide(int height, float *x, float *y, float *z) {
    int result = 0;
    int nx = roundf(*x);
    int ny = roundf(*y);
    int nz = roundf(*z);
    float px = *x - nx;
    float py = *y - ny;
    float pz = *z - nz;
    float pad = 0.25f;
    for (int dy = 0; dy < height; dy++) {
        if (px < -pad && is_obstacle(world_get(nx - 1, ny - dy, nz))) {
            *x = nx - pad;
        }
        if (px > pad && is_obstacle(world_get(nx + 1, ny - dy, nz))) {
            *x = nx + pad;
        }
        if (py < -pad && is_obstacle(world_get(nx, ny - dy - 1, nz))) {
            *y = ny - pad;
            result = 1;
        }
        if (py > pad && is_obstacle(world_get(nx, ny - dy + 1, nz))) {
            *y = ny + pad;
            result = 1;
        }
        if (pz < -pad && is_obstacle(world_get(nx, ny - dy, nz - 1))) {
            *z = nz - pad;
        }
        if (pz > pad && is_obstacle(world_get(nx, ny - dy, nz + 1))) {
            *z = nz + pad;
        }
    }
    return result;
}

static int player_intersects_block(int height, float x, float y, float z,
    int hx, int hy, int hz)
{
    int nx = roundf(x);
    int ny = roundf(y);
    int nz = roundf(z);
    for (int i = 0; i < height; i++) {
        if (nx == hx && ny - i == hy && nz == hz) {
            return 1;
        }
    }
    return 0;
}

void player_spawn(Player *p, float x, float z) {
    p->x = x;
    p->z = z;
    p->y = world_highest_block(roundf(x), roundf(z)) + 2;
    p->rx = 0;
    p->ry = 0;
    p->dy = 0;
    p->flying = 0;
}

void player_update(Player *p, const PlayerInput *in, float dt) {
    p->rx += in->turn * TURN_SPEED * dt;
    p->ry += in->pitch * TURN_SPEED * dt;
    if (p->rx < 0) p->rx += RADIANS(360);
    if (p->rx >= RADIANS(360)) p->rx -= RADIANS(360);
    if (p->ry > RADIANS(90)) p->ry = RADIANS(90);
    if (p->ry < -RADIANS(90)) p->ry = -RADIANS(90);

    float vx, vy, vz;
    get_motion_vector(p->flying, in->forward, in->strafe, p->rx, p->ry,
        &vx, &vy, &vz);
    if (in->jump) {
        if (p->flying) {
            vy = 1;
        }
        else if (p->dy == 0) {
            p->dy = 8;
        }
    }
    if (in->descend && p->flying) {
        vy = -1;
    }
    float speed = p->flying ? FLY_SPEED : WALK_SPEED;
    int estimate = roundf(sqrtf(
        (vx * speed) * (vx * speed) +
        (vy * speed + fabsf(p->dy) * 2) * (vy * speed + fabsf(p->dy) * 2) +
        (vz * speed) * (vz * speed)) * dt * 8);
    int step = estimate > 8 ? estimate : 8;
    float ut = dt / step;
    vx = vx * ut * speed;
    vy = vy * ut * speed;
    vz = vz * ut * speed;
    for (int i = 0; i < step; i++) {
        if (p->flying) {
            p->dy = 0;
        }
        else {
            p->dy -= ut * 25;
            if (p->dy < -250) p->dy = -250;
        }
        p->x += vx;
        p->y += vy + p->dy * ut;
        p->z += vz;
        if (collide(2, &p->x, &p->y, &p->z)) {
            p->dy = 0;
        }
    }
    if (p->y < 0) {
        p->y = world_highest_block(roundf(p->x), roundf(p->z)) + 2;
        p->dy = 0;
    }
    // The renderer needs the eye inside the grid.
    if (p->y > WORLD_H - 1.5f) {
        p->y = WORLD_H - 1.5f;
    }
}

int player_hit_test(const Player *p, int *hx, int *hy, int *hz,
    int *px, int *py, int *pz)
{
    float dx, dy, dz;
    get_sight_vector(p->rx, p->ry, &dx, &dy, &dz);
    // Shift by half a block so cell (i, j, k) spans [i, i+1).
    float ox = p->x + 0.5f, oy = p->y + 0.5f, oz = p->z + 0.5f;
    int ix = floorf(ox), iy = floorf(oy), iz = floorf(oz);
    int sx = dx > 0 ? 1 : -1, sy = dy > 0 ? 1 : -1, sz = dz > 0 ? 1 : -1;
    float tdx = fabsf(dx) > 1e-6f ? fabsf(1 / dx) : 1e30f;
    float tdy = fabsf(dy) > 1e-6f ? fabsf(1 / dy) : 1e30f;
    float tdz = fabsf(dz) > 1e-6f ? fabsf(1 / dz) : 1e30f;
    float tmx = (dx > 0 ? ix + 1 - ox : ox - ix) * tdx;
    float tmy = (dy > 0 ? iy + 1 - oy : oy - iy) * tdy;
    float tmz = (dz > 0 ? iz + 1 - oz : oz - iz) * tdz;
    int lx = ix, ly = iy, lz = iz;
    for (;;) {
        float t;
        if (tmx < tmy && tmx < tmz) {
            ix += sx; t = tmx; tmx += tdx;
        }
        else if (tmy < tmz) {
            iy += sy; t = tmy; tmy += tdy;
        }
        else {
            iz += sz; t = tmz; tmz += tdz;
        }
        if (t > REACH) {
            return 0;
        }
        int w = world_get(ix, iy, iz);
        if (w) {
            *hx = ix; *hy = iy; *hz = iz;
            *px = lx; *py = ly; *pz = lz;
            return w;
        }
        lx = ix; ly = iy; lz = iz;
    }
}

int player_break(const Player *p) {
    int hx, hy, hz, px, py, pz;
    int hw = player_hit_test(p, &hx, &hy, &hz, &px, &py, &pz);
    if (hy > 0 && is_destructable(hw)) {
        if (!world_set(hx, hy, hz, EMPTY)) {
            return 0;
        }
        if (is_plant(world_get(hx, hy + 1, hz))) {
            world_set(hx, hy + 1, hz, EMPTY);
        }
        return 1;
    }
    return 0;
}

int player_place(const Player *p, int w) {
    int hx, hy, hz, px, py, pz;
    int hw = player_hit_test(p, &hx, &hy, &hz, &px, &py, &pz);
    if (is_plant(hw)) {
        // Unlike Craft, building onto a plant replaces it; otherwise grassy
        // ground is hard to build on without a mouse.
        px = hx; py = hy; pz = hz;
        hw = STONE;
    }
    if (py > 0 && py < WORLD_H && is_obstacle(hw)) {
        if (!player_intersects_block(2, p->x, p->y, p->z, px, py, pz)) {
            return world_set(px, py, pz, w);
        }
    }
    return 0;
}
