#include <math.h>
#include <string.h>
#include "config.h"
#include "item.h"
#include "noise.h"
#include "raycast.h"
#include "textures.h"
#include "world.h"

#define KIND_EMPTY 0
#define KIND_SOLID 1
#define KIND_PLANT 2

// Face brightness (x/256): left/right, top, bottom, front/back.
static const uint16_t face_shade[6] = {205, 205, 256, 140, 180, 180};
#define PLANT_SHADE 230
#define NIGHT_LIGHT 0.25f            // block brightness at night

// SRAM copies of everything the inner loop touches.
static uint16_t tex[TEX_TILE_COUNT][256];
static uint8_t face_tex[BLOCK_TYPES][6];
static uint8_t plant_tex[BLOCK_TYPES];
static uint8_t kind[256];
static uint64_t cloud_bits[64];      // 64x64 cells, bit z of row x

typedef struct {
    float ox, oy, oz;         // eye, shifted so cell (i,j,k) spans [i, i+1)
    float fx, fy, fz;         // forward
    float rx, rz;             // right (no y component)
    float ux, uy, uz;         // up
    float sx0, dsx;           // screen-space x at column 0 and per column
    float sy0, dsy;           // screen-space y at row 0 and per row
    float fog_start, fog_k;   // fog from fog_start, fog_k = 256 / fog length
    float view;
    int top;                  // world_top for this frame
    int clouds;
    float cloud_shift;
    uint16_t cloud_color;
    uint16_t shade[6];        // face_shade at this frame's light level
    uint16_t plant_shade;
    uint16_t sky[FB_H];       // sky/fog color per row
} Frame;

static Frame frame;

void raycast_init(void) {
    memcpy(tex, tex_tiles_rom, sizeof(tex));
    memset(kind, KIND_EMPTY, sizeof(kind));
    for (int w = 1; w < BLOCK_TYPES; w++) {
        if (is_plant(w)) {
            kind[w] = KIND_PLANT;
            plant_tex[w] = tex_remap[plants[w]];
        }
        else if (w != CLOUD && (w <= LEAVES || w >= COLOR_00)) {
            kind[w] = KIND_SOLID;
            for (int f = 0; f < 6; f++) {
                face_tex[w][f] = tex_remap[blocks[w][f]];
            }
        }
    }
    for (int x = 0; x < 64; x++) {
        cloud_bits[x] = 0;
        for (int z = 0; z < 64; z++) {
            if (simplex2(x * 0.11f, z * 0.11f, 3, 0.5f, 2) > 0.62f) {
                cloud_bits[x] |= 1ull << z;
            }
        }
    }
}

#if TEX_KEY != TEX_KEY_COLOR
#error "TEX_KEY mismatch"
#endif

const uint16_t *raycast_tile(int craft_tile) {
    return tex[tex_remap[craft_tile & 255]];
}

static uint16_t rgb565(int r, int g, int b) {
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
}

static float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

void raycast_begin_frame(const Player *p, const RenderSettings *rs) {
    Frame *F = &frame;
    F->view = rs->view;
    F->fog_start = rs->view * (1 - FOG_FRACTION);
    F->fog_k = 256 / (rs->view * FOG_FRACTION);
    F->top = world_top < WORLD_H - 1 ? world_top : WORLD_H - 1;
    F->clouds = rs->clouds;
    F->cloud_shift = rs->cloud_shift;
    float day = rs->daylight;
    float light = NIGHT_LIGHT + (1 - NIGHT_LIGHT) * day;
    for (int f = 0; f < 6; f++) {
        F->shade[f] = face_shade[f] * light;
    }
    F->plant_shade = PLANT_SHADE * light;
    int cl = 90 + 165 * day;
    F->cloud_color = rgb565(cl, cl, cl);
    // Horizon and zenith colors, from night to day.
    float hr = lerp(25, 200, day), hg = lerp(30, 225, day), hb = lerp(60, 255, day);
    float zr = lerp(4, 80, day), zg = lerp(6, 140, day), zb = lerp(22, 235, day);
    F->ox = p->x + 0.5f;
    F->oy = p->y + 0.5f;
    F->oz = p->z + 0.5f;
    get_sight_vector(p->rx, p->ry, &F->fx, &F->fy, &F->fz);
    F->rx = cosf(p->rx);
    F->rz = sinf(p->rx);
    // up = right x forward
    F->ux = -F->rz * F->fy;
    F->uy = F->rz * F->fx - F->rx * F->fz;
    F->uz = F->rx * F->fy;

    float th = tanf(FOV_DEGREES * 3.14159265f / 360);
    float tw = th * FB_W / FB_H;
    F->dsx = 2 * tw / FB_W;
    F->sx0 = -tw + F->dsx / 2;
    F->dsy = 2 * th / FB_H;
    F->sy0 = th - F->dsy / 2;

    // Vertical gradient from the horizon color to the zenith color; rows that
    // look below the horizon use the horizon color (also the fog color).
    for (int y = 0; y < FB_H; y++) {
        float sy = F->sy0 - y * F->dsy;
        float dy = F->fy + F->uy * sy;
        float dh = sqrtf((F->fx + F->ux * sy) * (F->fx + F->ux * sy) +
            (F->fz + F->uz * sy) * (F->fz + F->uz * sy));
        float e = dy / sqrtf(dy * dy + dh * dh);   // sine of elevation
        if (e < 0) e = 0;
        e = sqrtf(e);
        F->sky[y] = rgb565(lerp(hr, zr, e), lerp(hg, zg, e), lerp(hb, zb, e));
    }
}

// Shade c by k/256 and blend in sky color s with weight f/256.
#define INLINE static inline __attribute__((always_inline))

INLINE uint16_t shade_fog(uint16_t c, int k, int f, uint16_t s) {
    int r = ((c >> 11) * k + (s >> 11) * f) >> 8;
    int g = (((c >> 5) & 63) * k + ((s >> 5) & 63) * f) >> 8;
    int b = ((c & 31) * k + (s & 31) * f) >> 8;
    return (r << 11) | (g << 5) | b;
}

INLINE uint16_t finish(const Frame *F, uint16_t c, int shade, float t,
    float len, uint16_t sky)
{
    float d = t * len;
    int f = 0;
    if (d > F->fog_start) {
        f = (d - F->fog_start) * F->fog_k;
        if (f > 256) f = 256;
    }
    return shade_fog(c, shade * (256 - f) >> 8, f, sky);
}

// Sky pixel for a ray that hit nothing: the cloud layer if it is in view.
INLINE uint16_t sky_pixel(const Frame *F, float dx, float dy, float dz,
    float len, uint16_t sky)
{
    if (!F->clouds || dy <= 0) {
        return sky;
    }
    float t = (CLOUD_Y - F->oy) / dy;
    float d = t * len;
    if (d > CLOUD_FAR) {
        return sky;
    }
    int cx = (int)floorf((F->ox + dx * t + F->cloud_shift) * 0.25f) & 63;
    int cz = (int)floorf((F->oz + dz * t) * 0.25f) & 63;
    if (!(cloud_bits[cx] >> cz & 1)) {
        return sky;
    }
    int f = d * (256 / CLOUD_FAR);
    return shade_fog(F->cloud_color, 256 - f, f, sky);
}

HOT void raycast_rows(uint16_t *fb, int y0, int y1, int ystep) {
    const Frame *F = &frame;
    const float ox = F->ox, oy = F->oy, oz = F->oz;
    const int cx = (int)floorf(ox), cy = (int)floorf(oy), cz = (int)floorf(oz);
    const unsigned top = F->top;
    const float fracx = ox - cx, fracy = oy - cy, fracz = oz - cz;
    for (int y = y0; y < y1; y += ystep) {
        const float sy = F->sy0 - y * F->dsy;
        const float bx = F->fx + F->ux * sy;
        const float dy = F->fy + F->uy * sy;
        const float bz = F->fz + F->uz * sy;
        const uint16_t sky = F->sky[y];
        // y stepping is the same for the whole row
        const int sty = dy > 0 ? 1 : -1;
        const float tdy = fabsf(dy) > 1e-6f ? fabsf(1 / dy) : 1e30f;
        const float tmy0 = (dy > 0 ? 1 - fracy : fracy) * tdy;
        uint16_t *row = fb + y * FB_W;
        float sx = F->sx0;
        for (int x = 0; x < FB_W; x++, sx += F->dsx) {
            const float dx = bx + F->rx * sx;
            const float dz = bz + F->rz * sx;
            // Fog and the ray limit use horizontal distance: the loaded window
            // only bounds x/z, so looking down from high up still works.
            const float len = sqrtf(dx * dx + dz * dz) + 1e-6f;
            const float tlim = F->view / len;
            const int stx = dx > 0 ? 1 : -1;
            const int stz = dz > 0 ? 1 : -1;
            const float tdx = fabsf(dx) > 1e-6f ? fabsf(1 / dx) : 1e30f;
            const float tdz = fabsf(dz) > 1e-6f ? fabsf(1 / dz) : 1e30f;
            float tmx = (dx > 0 ? 1 - fracx : fracx) * tdx;
            float tmz = (dz > 0 ? 1 - fracz : fracz) * tdz;
            float tmy = tmy0;
            int ix = cx, iy = cy, iz = cz;
            int hit = 0;
            uint16_t out = sky;
            for (;;) {
                float t;
                int side;
                if (tmx < tmy && tmx < tmz) {
                    ix += stx; t = tmx; tmx += tdx; side = 0;
                }
                else if (tmy < tmz) {
                    iy += sty; t = tmy; tmy += tdy; side = 1;
                }
                else {
                    iz += stz; t = tmz; tmz += tdz; side = 2;
                }
                if (t > tlim) {
                    break;
                }
                // Above every block (or below the world): nothing to hit.
                // A ray going up never comes back down.
                if ((unsigned)iy > top) {
                    if (iy < 0 || sty > 0) {
                        break;
                    }
                    continue;
                }
                int w = world_grid[WORLD_INDEX(ix, iy, iz)];
                if (!w) {
                    continue;
                }
                int k = kind[w];
                if (k == KIND_SOLID) {
                    float u, v;     // texture coords, v pointing up the face
                    int face;
                    if (side == 0) {
                        float hz = oz + dz * t - iz;
                        v = oy + dy * t - iy;
                        face = stx > 0 ? FACE_LEFT : FACE_RIGHT;
                        u = stx > 0 ? hz : 1 - hz;
                    }
                    else if (side == 1) {
                        u = ox + dx * t - ix;
                        float hz = oz + dz * t - iz;
                        face = sty > 0 ? FACE_BOTTOM : FACE_TOP;
                        v = sty > 0 ? hz : 1 - hz;
                    }
                    else {
                        float hx = ox + dx * t - ix;
                        v = oy + dy * t - iy;
                        face = stz > 0 ? FACE_FRONT : FACE_BACK;
                        u = stz > 0 ? hx : 1 - hx;
                    }
                    int tu = (int)(u * 16) & 15;
                    int tv = 15 - ((int)(v * 16) & 15);
                    uint16_t c = tex[face_tex[w][face]][tv * 16 + tu];
                    if (c == TEX_KEY) {
                        continue;
                    }
                    out = finish(F, c, F->shade[face], t, len, sky);
                    hit = 1;
                    break;
                }
                else if (k == KIND_PLANT) {
                    // Two quads along the cell diagonals, as in Craft.
                    float texit = tmx < tmy ? tmx : tmy;
                    if (tmz < texit) texit = tmz;
                    float lx = ox - ix - 0.5f, lz = oz - iz - 0.5f;
                    float ta = (dx - dz) != 0 ? -(lx - lz) / (dx - dz) : -1;
                    float tb = (dx + dz) != 0 ? -(lx + lz) / (dx + dz) : -1;
                    if (tb < ta) {
                        float tt = ta; ta = tb; tb = tt;
                    }
                    const uint16_t *pt = tex[plant_tex[w]];
                    uint16_t c = TEX_KEY;
                    float th = ta;
                    if (ta >= t && ta <= texit) {
                        int tu = (int)((lx + dx * ta + 0.5f) * 16) & 15;
                        int tv = 15 - ((int)((oy + dy * ta - iy) * 16) & 15);
                        c = pt[tv * 16 + tu];
                    }
                    if (c == TEX_KEY && tb >= t && tb <= texit) {
                        int tu = (int)((lx + dx * tb + 0.5f) * 16) & 15;
                        int tv = 15 - ((int)((oy + dy * tb - iy) * 16) & 15);
                        c = pt[tv * 16 + tu];
                        th = tb;
                    }
                    if (c != TEX_KEY) {
                        out = finish(F, c, F->plant_shade, th, len, sky);
                        hit = 1;
                        break;
                    }
                }
            }
            row[x] = hit ? out : sky_pixel(F, dx, dy, dz, len, sky);
        }
    }
}
