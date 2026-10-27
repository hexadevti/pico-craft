// pico-craft on the PicoCalc (Pico 2 W). Core0 runs the game and renders the
// even framebuffer rows; core1 renders the odd ones. The finished frame is
// streamed to the LCD by DMA while the next one renders.
#include <math.h>
#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/rand.h"
#include "hardware/clocks.h"
#include "hardware/structs/qmi.h"
#include "hardware/sync.h"
#include "hardware/vreg.h"
#include "hardware/watchdog.h"
#include "config.h"
#include "hud.h"
#include "item.h"
#include "menu.h"
#include "player.h"
#include "raycast.h"
#include "settings.h"
#include "world.h"
#include "platform/kbd.h"
#include "platform/lcd.h"
#include "platform/save.h"

#define HUD_INTERVAL_MS 250
#define MSG_MS 2000
#define WATCHDOG_MS 8000   // SD card timeouts add up to a few seconds
#define START_TIME 0.3f    // time of day in a new world: morning

// PicoMultiLoader opens its menu after a watchdog reboot with these scratch
// values (see its README).
#define PML_MENU_MAGIC 0xe98cc638u

// Freeze diagnostics: each core records what it is doing in a watchdog scratch
// register, which survives the watchdog reboot and is shown on the next boot.
#define STAGE_MAGIC 0x50435354u
#define STAGE(core, n) (watchdog_hw->scratch[core] = (n))
enum {
    ST_KBD = 1, ST_UPDATE, ST_WORLD, ST_RENDER, ST_LCD, ST_HUD, ST_SAVE,
    ST_PAUSED, ST_MENU,
};
enum { ST1_IDLE = 1, ST1_RENDER };

static const float view_dist[VIEW_COUNT] = {VIEW_NEAR, VIEW_MID, VIEW_FAR};

static uint16_t framebuffers[2][FB_W * FB_H];

// Core handshake through volatile flags and SEV/WFE.
static uint16_t *volatile core1_job;
static volatile bool core1_done;

static Player player;
static Settings settings;
static float time_of_day;   // 0..1, 0 = midnight
static float cloud_shift;

// The pico2_w default flash speed, clk_sys / 2, is 125 MHz at 250 MHz, which
// crashes. Runs from RAM because it changes the timing of the flash it would
// otherwise execute from.
static void __no_inline_not_in_flash_func(set_flash_timing)(void) {
    uint32_t t = qmi_hw->m[0].timing;
    t &= ~(QMI_M0_TIMING_CLKDIV_BITS | QMI_M0_TIMING_RXDELAY_BITS);
    t |= 3u << QMI_M0_TIMING_CLKDIV_LSB | 2u << QMI_M0_TIMING_RXDELAY_LSB;
    qmi_hw->m[0].timing = t;
    __dsb();
}

static void core1_main(void) {
    for (;;) {
        uint16_t *fb;
        STAGE(1, ST1_IDLE);
        while (!(fb = core1_job)) {
            __wfe();
        }
        core1_job = NULL;
        STAGE(1, ST1_RENDER);
        raycast_rows(fb, 1, FB_H, 2);
        __dmb();
        core1_done = true;
        __sev();
    }
}

// Craft's daylight curve: dawn around 0.25, dusk around 0.85.
static float daylight(void) {
    if (settings.time_mode == TIME_DAY) return 1;
    if (settings.time_mode == TIME_NIGHT) return 0;
    if (time_of_day < 0.5f) {
        return 1 / (1 + powf(2, -(time_of_day - 0.25f) * 100));
    }
    return 1 - 1 / (1 + powf(2, -(time_of_day - 0.85f) * 100));
}

static void render(uint16_t *fb) {
    RenderSettings rs = {
        .view = view_dist[settings.view],
        .daylight = daylight(),
        .cloud_shift = cloud_shift,
        .clouds = settings.clouds,
    };
    raycast_begin_frame(&player, &rs);
    core1_done = false;
    __dmb();
    core1_job = fb;
    __sev();
    raycast_rows(fb, 0, FB_H, 2);
    while (!core1_done) {
        __wfe();
    }
}

static uint32_t now_ms(void) {
    return to_ms_since_boot(get_absolute_time());
}

static const char *message;
static uint32_t message_until;

static void show_message(const char *msg) {
    message = msg;
    message_until = now_ms() + MSG_MS;
}

static bool save_world(void) {
    STAGE(0, ST_SAVE);
    watchdog_update();
    SaveInfo info = {world_seed, time_of_day};
    return save_write(settings.slot, &player, &info);
}

static void save_game(void) {
    show_message(save_world() ? "SAVED" : "SAVE FAILED: CHECK SD CARD");
}

static uint32_t random_seed(void) {
    uint32_t s;
    do {
        s = get_rand_32();
    } while (s == 0);   // 0 is the original Craft terrain
    return s;
}

// Load the current slot, or start it fresh. A fresh world 1 is Craft's own
// terrain; the other slots get a random one.
static void load_world(void) {
    static char msg[24];
    STAGE(0, ST_SAVE);
    watchdog_update();
    SaveInfo info;
    if (save_load(settings.slot, &player, &info)) {
        world_set_seed(info.seed);
        time_of_day = info.time_of_day;
        world_init(roundf(player.x), roundf(player.z));
        snprintf(msg, sizeof(msg), "LOADED WORLD %d", settings.slot);
    }
    else {
        world_set_seed(settings.slot == 1 ? 0 : random_seed());
        time_of_day = START_TIME;
        world_init(0, 0);
        player_spawn(&player, 0, 0);
        snprintf(msg, sizeof(msg), "NEW WORLD %d", settings.slot);
    }
    show_message(msg);
}

static void new_world(void) {
    world_edit_count = 0;
    world_set_seed(random_seed());
    time_of_day = START_TIME;
    world_init(0, 0);
    player_spawn(&player, 0, 0);
    show_message(save_world() ? "NEW WORLD" : "NEW WORLD (NOT SAVED)");
}

// Reboot into the loader's menu. The scratch request is uf2loader's, which
// PicoMultiLoader also accepts; without a loader this just restarts the game.
// Only called from the menu, so core1 is parked waiting for a job and leaves
// scratch 1 alone.
static void quit_to_loader(bool saved) {
    HudInfo h = {.player = &player, .item_index = -1, .msg = "QUITTING..."};
    if (hud_update(&h)) {
        lcd_draw_panel(hud_render_line);
    }
    char msg[40] = "PicoCraft: quit without saving";
    if (saved) {
        snprintf(msg, sizeof(msg), "PicoCraft: world %d saved", settings.slot);
    }
    save_exit_message(msg);
    watchdog_hw->scratch[3] = 0;   // not a freeze
    watchdog_hw->scratch[0] = PML_MENU_MAGIC;
    watchdog_hw->scratch[1] = 1;
    watchdog_reboot(0, 0, 0);
    for (;;) {
        __wfi();
    }
}

static void read_input(PlayerInput *in) {
    in->forward = (kbd_down('k') ? 1 : 0) - (kbd_down('i') ? 1 : 0);
    in->strafe = (kbd_down('l') ? 1 : 0) - (kbd_down('j') ? 1 : 0);
    in->turn = (kbd_down(KEY_RIGHT) ? 1 : 0) - (kbd_down(KEY_LEFT) ? 1 : 0);
    in->pitch = (kbd_down(KEY_UP) ? 1 : 0) - (kbd_down(KEY_DOWN) ? 1 : 0);
    in->jump = kbd_down(' ');
    in->descend = kbd_down(KEY_SHIFT_L) || kbd_down(KEY_SHIFT_R) ||
        kbd_down('c');
}

static int menu_key_code(int key) {
    switch (key) {
    case KEY_UP: return MENU_KEY_UP;
    case KEY_DOWN: return MENU_KEY_DOWN;
    case KEY_LEFT: return MENU_KEY_LEFT;
    case KEY_RIGHT: return MENU_KEY_RIGHT;
    case KEY_ENTER: case ' ': return MENU_KEY_OK;
    case KEY_ESC: case KEY_BACKSPACE: return MENU_KEY_BACK;
    }
    return key;
}

int main(void) {
    static char crash_msg[40];
    if (watchdog_enable_caused_reboot() &&
        watchdog_hw->scratch[3] == STAGE_MAGIC)
    {
        snprintf(crash_msg, sizeof(crash_msg), "FROZE: STAGE %lu/%lu",
            (unsigned long)watchdog_hw->scratch[0],
            (unsigned long)watchdog_hw->scratch[1]);
    }
    watchdog_hw->scratch[3] = STAGE_MAGIC;
    STAGE(0, 0);
    STAGE(1, 0);

    uint32_t irq = save_and_disable_interrupts();
    set_flash_timing();
    restore_interrupts(irq);
    vreg_set_voltage(VREG_VOLTAGE_1_20);
    sleep_ms(10);
    // clk_peri follows clk_sys (PICO_CLOCK_ADJUST_PERI_CLOCK_WITH_SYS_CLOCK),
    // so SPI can reach clk_sys / 4.
    set_sys_clock_khz(SYS_CLOCK_KHZ, true);
    stdio_init_all();

    lcd_init();
    kbd_init();
    raycast_init();
    printf("pico-craft: sys %lu Hz, spi %lu Hz\n",
        (unsigned long)clock_get_hz(clk_sys),
        (unsigned long)lcd_actual_spi_hz());

    settings_load(&settings);
    load_world();
    multicore_launch_core1(core1_main);
    if (crash_msg[0]) {
        message = crash_msg;
        message_until = now_ms() + 15000;
    }
    watchdog_enable(WATCHDOG_MS, true);

    int item_index = 0;
    bool paused = false, menu_dirty = false, settings_dirty = false;
    bool hud_now = false;
    int cur = 0;
    int frames = 0, fps = 0;
    uint32_t render_us = 0, lcd_us = 0, timed = 0;
    char stats[24] = "";
    uint32_t last = now_ms();
    uint32_t fps_start = last, last_hud = 0, last_save = last;

    for (;;) {
        uint32_t now = now_ms();
        float dt = (now - last) / 1000.0f;
        if (dt > 0.1f) dt = 0.1f;
        last = now;
        watchdog_update();

        STAGE(0, ST_KBD);
        kbd_poll(now);
        int key;
        while ((key = kbd_pop_press()) >= 0) {
            if (!paused) {
                if (key == KEY_ESC || key == 'b' || key == 'h' ||
                    key == KEY_F1)
                {
                    menu_open(key == KEY_ESC ? MENU_PAGE_MAIN :
                        key == 'b' ? MENU_PAGE_PICKER : MENU_PAGE_HELP);
                    paused = menu_dirty = hud_now = true;
                }
                else if (key == 'f' || key == KEY_TAB) {
                    player.flying = !player.flying;
                    player.dy = 0;
                    show_message(player.flying ? "FLYING" : "WALKING");
                }
                else if (key == KEY_ENTER) {
                    player_break(&player);
                }
                else if (key == KEY_BACKSPACE || key == 'p') {
                    player_place(&player, items[item_index]);
                }
                else if (key == 'q') {
                    item_index = (item_index + item_count - 1) % item_count;
                }
                else if (key == 'e') {
                    item_index = (item_index + 1) % item_count;
                }
                else if (key >= '1' && key <= '9') {
                    int i = item_index / 9 * 9 + (key - '1');
                    if (i < item_count) {
                        item_index = i;
                    }
                }
                else if (key == KEY_F10) {
                    save_game();
                }
                continue;
            }

            STAGE(0, ST_MENU);
            menu_dirty = hud_now = true;
            Settings old = settings;
            switch (menu_key(menu_key_code(key), &settings, &item_index)) {
            case MENU_NONE:
                break;
            case MENU_RESUME:
            case MENU_PICKED:
                paused = false;
                break;
            case MENU_SLOT: {
                int slot = settings.slot;
                settings.slot = old.slot;
                if (!save_world()) {
                    show_message("SAVE FAILED: CHECK SD CARD");
                    break;
                }
                settings.slot = slot;
                load_world();
                settings_dirty = true;
                break;
            }
            case MENU_NEW_WORLD:
                new_world();
                paused = false;
                break;
            case MENU_CHANGED:
                if (settings.color16 != old.color16) {
                    lcd_set_565(settings.color16);
                    hud_invalidate();
                }
                settings_dirty = true;
                break;
            case MENU_SAVE:
                save_game();
                break;
            case MENU_SAVE_QUIT:
                if (save_world()) {
                    settings_save(&settings);
                    quit_to_loader(true);
                }
                show_message("SAVE FAILED: X TO QUIT");
                break;
            case MENU_QUIT:
                settings_save(&settings);
                quit_to_loader(false);
                break;
            }
            if (!paused) {
                if (settings_dirty) {
                    STAGE(0, ST_SAVE);
                    settings_save(&settings);
                    settings_dirty = false;
                }
                frames = 0;
                fps_start = now;
            }
        }

        if (!paused) {
            if (settings.time_mode == TIME_CYCLE) {
                time_of_day = fmodf(time_of_day + dt / DAY_LENGTH, 1.0f);
            }
            cloud_shift = fmodf(cloud_shift + CLOUD_SPEED * dt, 256.0f);
            PlayerInput in;
            read_input(&in);
            STAGE(0, ST_UPDATE);
            player_update(&player, &in, dt);
            STAGE(0, ST_WORLD);
            world_recenter(roundf(player.x), roundf(player.z));
            uint16_t *fb = framebuffers[cur];
            STAGE(0, ST_RENDER);
            uint32_t t0 = time_us_32();
            render(fb);
            hud_draw_crosshair(fb);
            uint32_t t1 = time_us_32();
            STAGE(0, ST_LCD);
            lcd_wait();
            uint32_t t2 = time_us_32();
            lcd_start_frame(fb);
            render_us += t1 - t0;
            lcd_us += t2 - t1;
            timed++;
            cur ^= 1;
            frames++;
        }
        else if (menu_dirty) {
            // The menu is drawn over a fresh render, so option changes show
            // straight away.
            menu_dirty = false;
            uint16_t *fb = framebuffers[cur];
            STAGE(0, ST_RENDER);
            render(fb);
            menu_draw(fb, &settings, item_index);
            STAGE(0, ST_LCD);
            lcd_start_frame(fb);
            cur ^= 1;
        }
        else {
            STAGE(0, ST_PAUSED);
            sleep_ms(20);
        }

        if (!paused && now - fps_start >= 1000) {
            fps = frames * 1000 / (now - fps_start);
            frames = 0;
            fps_start = now;
        }
        if (message && (int32_t)(now - message_until) > 0) {
            message = NULL;
        }
        if (hud_now || now - last_hud >= HUD_INTERVAL_MS) {
            hud_now = false;
            last_hud = now;
            STAGE(0, ST_HUD);
            if (timed) {
                // Render time vs time spent waiting for the previous frame's
                // LCD transfer: whichever is large is the bottleneck.
                snprintf(stats, sizeof(stats), "R%lu L%lu MS",
                    (unsigned long)((render_us / timed + 500) / 1000),
                    (unsigned long)((lcd_us / timed + 500) / 1000));
                render_us = lcd_us = timed = 0;
            }
            int clock = (int)(time_of_day * 24 * 60);
            HudInfo h = {
                .player = &player,
                .fps = fps,
                .item_index = item_index,
                .msg = message,
                .stats = settings.stats ? stats : NULL,
                .clock = settings.time_mode == TIME_CYCLE ? clock : -1,
                .slot = settings.slot,
            };
            if (paused) {
                int c = menu_picker_cursor();
                if (c >= 0) {
                    h.item_index = c;
                }
                if (!h.msg) {
                    h.msg = menu_hint();
                }
            }
            if (hud_update(&h)) {
                lcd_draw_panel(hud_render_line);
            }
        }
        if (world_edits_dirty && now - last_save >= AUTOSAVE_MS) {
            last_save = now;
            save_game();
        }
    }
}
