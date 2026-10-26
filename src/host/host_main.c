// Headless host build: renders a few views to out/*.ppm (320x320, the same
// layout as the LCD), checks that strip streaming matches a fresh world load,
// and reports render time per frame.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../config.h"
#include "../hud.h"
#include "../item.h"
#include "../menu.h"
#include "../player.h"
#include "../raycast.h"
#include "../world.h"

static uint16_t fb[FB_W * FB_H];
static RenderSettings rs = {VIEW_FAR, 1.0f, 0.0f, 1};
static Settings settings;
static int menu_open_now;   // draw the menu over the next shot

static double now_ms(void) {
    return (double)clock() * 1000.0 / CLOCKS_PER_SEC;
}

static void render(const Player *p) {
    world_recenter(roundf(p->x), roundf(p->z));
    raycast_begin_frame(p, &rs);
    // Same interleaving as the two device cores.
    raycast_rows(fb, 0, FB_H, 2);
    raycast_rows(fb, 1, FB_H, 2);
    if (menu_open_now) {
        menu_draw(fb, &settings, 0);
    }
    else {
        hud_draw_crosshair(fb);
    }
}

static void save_ppm(const char *name, const Player *p, int item) {
    char path[256];
    snprintf(path, sizeof(path), "out/%s.ppm", name);
    FILE *f = fopen(path, "wb");
    if (!f) {
        perror(path);
        exit(1);
    }
    fprintf(f, "P6\n%d %d\n255\n", LCD_W, LCD_H);
    uint8_t line[LCD_W * 3];
    uint16_t hud[LCD_W];
    HudInfo h = {
        .player = p, .item_index = item, .clock = 9 * 60 + 30, .slot = 1,
    };
    if (menu_open_now) {
        int c = menu_picker_cursor();
        if (c >= 0) h.item_index = c;
        h.msg = menu_hint();
    }
    hud_update(&h);
    for (int y = 0; y < LCD_H; y++) {
        for (int x = 0; x < LCD_W; x++) {
            uint16_t c;
            if (y < VIEW_H) {
                c = fb[(y / 2) * FB_W + x / 2];
            }
            else {
                if (x == 0) hud_render_line(y - VIEW_H, hud);
                c = hud[x];
            }
            line[x * 3 + 0] = ((c >> 11) & 31) * 255 / 31;
            line[x * 3 + 1] = ((c >> 5) & 63) * 255 / 63;
            line[x * 3 + 2] = (c & 31) * 255 / 31;
        }
        fwrite(line, 1, sizeof(line), f);
    }
    fclose(f);
    printf("wrote %s\n", path);
}

static void shot(const char *name, Player *p, int item) {
    render(p);
    save_ppm(name, p, item);
}

// Point the camera at block (bx, by, bz).
static void look_at(Player *p, float bx, float by, float bz) {
    float dx = bx - p->x, dy = by - p->y, dz = bz - p->z;
    p->rx = atan2f(dz, dx) + 3.14159265f / 2;
    p->ry = atan2f(dy, sqrtf(dx * dx + dz * dz));
}

static int find_block(int cx, int cz, int w, int *ox, int *oy, int *oz) {
    for (int r = 4; r < 28; r++) {
        for (int x = cx - r; x <= cx + r; x++) {
            for (int z = cz - r; z <= cz + r; z++) {
                for (int y = 0; y < WORLD_H; y++) {
                    if (world_get(x, y, z) == w) {
                        *ox = x; *oy = y; *oz = z;
                        return 1;
                    }
                }
            }
        }
    }
    return 0;
}

// Walk the player, then compare the streamed grid with a fresh load.
static int test_streaming(Player *p) {
    PlayerInput in = {0};
    in.forward = -1;
    in.turn = 1;
    p->flying = 1;
    for (int i = 0; i < 400; i++) {
        player_update(p, &in, 1 / 30.0f);
        world_recenter(roundf(p->x), roundf(p->z));
    }
    int cx = roundf(p->x), cz = roundf(p->z);
    static uint8_t snap[WORLD_SIZE * WORLD_SIZE * WORLD_H];
    memcpy(snap, world_grid, sizeof(snap));
    world_init(cx, cz);
    int diff = 0;
    for (size_t i = 0; i < sizeof(snap); i++) {
        diff += snap[i] != world_grid[i];
    }
    printf("streaming test: moved to (%d, %d), %d mismatched blocks\n",
        cx, cz, diff);
    p->flying = 0;
    return diff == 0;
}

int main(void) {
    raycast_init();
    Player p;
    world_init(0, 0);
    player_spawn(&p, 0, 0);
    printf("spawn at (%.1f, %.1f, %.1f)\n", p.x, p.y, p.z);

    shot("01_spawn", &p, 0);
    p.rx = 2.2f;
    p.ry = -0.25f;
    shot("02_spawn_turned", &p, 3);

    int tx, ty, tz;
    if (find_block(0, 0, WOOD, &tx, &ty, &tz)) {
        Player q = p;
        q.x = tx + 7; q.z = tz + 4;
        world_recenter(roundf(q.x), roundf(q.z));
        q.y = world_highest_block(roundf(q.x), roundf(q.z)) + 2;
        look_at(&q, tx, ty + 2, tz);
        shot("03_tree", &q, 14);
    }

    // Break the block under the crosshair, then place brick on what's behind.
    {
        Player q = p;
        q.ry = -1.0f;
        int hx, hy, hz, px, py, pz;
        int hw = player_hit_test(&q, &hx, &hy, &hz, &px, &py, &pz);
        printf("hit test: block %d at (%d, %d, %d)\n", hw, hx, hy, hz);
        player_break(&q);
        hw = player_hit_test(&q, &hx, &hy, &hz, &px, &py, &pz);
        printf("after break: block %d at (%d, %d, %d)\n", hw, hx, hy, hz);
        shot("04_broken", &q, 3);
        q.ry = -0.8f;
        for (int i = 0; i < 3; i++) {
            printf("place %d: %d\n", i, player_place(&q, BRICK));
            q.rx += 0.25f;
        }
        q.rx -= 0.75f;
        shot("05_placed", &q, 3);
    }

    {
        Player q = p;
        q.y = WORLD_H - 1.5f;
        q.ry = -1.1f;
        q.rx = 0.8f;
        q.flying = 1;
        shot("06_high", &q, 30);
    }

    // Night, with the cloud layer overhead.
    {
        Player q = p;
        q.ry = 0.5f;
        rs.daylight = 0;
        shot("07_night", &q, 0);
        rs.daylight = 1;
        shot("08_clouds", &q, 0);
        rs.view = VIEW_NEAR;
        q.ry = -0.1f;
        q.rx = 2.2f;
        shot("09_view_short", &q, 0);
        rs.view = VIEW_FAR;
    }

    // Pause menu and block picker.
    {
        settings = settings_default();
        Player q = p;
        q.rx = 2.2f;
        q.ry = -0.1f;
        menu_open_now = 1;
        menu_open(MENU_PAGE_MAIN);
        int item = 0;
        menu_key(MENU_KEY_DOWN, &settings, &item);
        menu_key(MENU_KEY_DOWN, &settings, &item);
        shot("10_menu", &q, 0);
        menu_open(MENU_PAGE_PICKER);
        menu_key(MENU_KEY_RIGHT, &settings, &item);
        menu_key(MENU_KEY_DOWN, &settings, &item);
        shot("11_picker", &q, 0);
        menu_key(MENU_KEY_OK, &settings, &item);
        printf("picker: picked item %d (expect 10)\n", item);
        menu_open(MENU_PAGE_HELP);
        shot("13_help", &q, 0);
        printf("help: any key resumes: %d (expect %d)\n",
            menu_key('z', &settings, &item), MENU_RESUME);
        menu_open_now = 0;
    }

    // A seeded world must differ from seed 0 and go back to it exactly.
    {
        static uint8_t snap[WORLD_SIZE * WORLD_SIZE * WORLD_H];
        int count = world_edit_count;
        world_edit_count = 0;
        world_init(0, 0);
        memcpy(snap, world_grid, sizeof(snap));
        world_set_seed(12345);
        world_init(0, 0);
        int diff = 0;
        for (size_t i = 0; i < sizeof(snap); i++) {
            diff += snap[i] != world_grid[i];
        }
        Player q;
        player_spawn(&q, 0, 0);
        q.rx = 2.2f;
        q.ry = -0.2f;
        shot("12_seed_12345", &q, 0);
        world_set_seed(0);
        world_init(0, 0);
        int back = 0;
        for (size_t i = 0; i < sizeof(snap); i++) {
            back += snap[i] != world_grid[i];
        }
        printf("seed test: %d blocks differ from seed 0, %d after reset "
            "(expect >0, 0)\n", diff, back);
        if (diff == 0 || back != 0) {
            return 1;
        }
        world_edit_count = count;
        world_init(0, 0);
    }

    int ok = test_streaming(&p);
    if (!ok) {
        return 1;
    }
    // Saved edits must survive streaming out and back in.
    if (world_edit_count == 0) {
        printf("expected edits from the place/break test\n");
        return 1;
    }
    Edit e = world_edits[0];
    world_init(0, 0);
    world_recenter(200, 0);
    world_recenter(0, 0);
    printf("edit persistence: %s\n",
        world_get(e.x, e.y, e.z) == e.w ? "ok" : "FAILED");

    // Timing
    world_init(0, 0);
    player_spawn(&p, 0, 0);
    p.rx = 2.2f;
    p.ry = -0.1f;
    const int frames = 100;
    double t0 = now_ms();
    for (int i = 0; i < frames; i++) {
        p.rx += 0.02f;
        render(&p);
    }
    double t1 = now_ms();
    printf("render: %.2f ms/frame (host, single thread)\n", (t1 - t0) / frames);
    static const float views[3] = {VIEW_NEAR, VIEW_MID, VIEW_FAR};
    for (int v = 0; v < 3; v++) {
        rs.view = views[v];
        p.rx = 2.2f;
        double v0 = now_ms();
        for (int i = 0; i < frames; i++) {
            p.rx += 0.02f;
            render(&p);
        }
        printf("  view %.0f: %.2f ms/frame\n", views[v],
            (now_ms() - v0) / frames);
    }
    rs.view = VIEW_FAR;

    double g0 = now_ms();
    for (int i = 0; i < 64; i++) {
        world_recenter(i + 1, 0);
    }
    double g1 = now_ms();
    printf("worldgen: %.3f ms per strip (host)\n", (g1 - g0) / 64);
    return 0;
}
