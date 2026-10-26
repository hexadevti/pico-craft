#ifndef CONFIG_H
#define CONFIG_H

// ---- Rendering ----
// Internal framebuffer, scaled 2x into the top of the 320x320 panel.
#define FB_W 160
#define FB_H 120
#define FOV_DEGREES 65.0f
// View distances the menu offers, in blocks (horizontal). Rays stop there and
// blocks fade into the sky over the last 40%. Must stay below WORLD_SIZE / 2
// so rays never leave the loaded window.
#define VIEW_NEAR 16.0f
#define VIEW_MID 24.0f
#define VIEW_FAR 30.0f
#define FOG_FRACTION 0.4f
// Clouds: a flat layer of 4x4-block cells above the world.
#define CLOUD_Y 80.0f
#define CLOUD_FAR 160.0f
#define CLOUD_SPEED 0.5f             // blocks per second
// Day/night cycle length in seconds (Craft: 600).
#define DAY_LENGTH 600

// ---- Display ----
#define LCD_W 320
#define LCD_H 320
#define VIEW_H (FB_H * 2)          // 240 rows of 3D view
#define HUD_H (LCD_H - VIEW_H)     // 80 rows of HUD below it
#ifndef LCD_SPI_HZ
#define LCD_SPI_HZ 62500000        // lower this if the image is garbled (stock: 25 MHz)
#endif
#ifndef LCD_COLMOD_565
#define LCD_COLMOD_565 0           // 1 = experimental 16-bit pixels (less SPI traffic)
#endif

// ---- Clocks ----
#define SYS_CLOCK_KHZ 250000

// ---- World ----
#define WORLD_BITS 6
#define WORLD_SIZE (1 << WORLD_BITS)   // 64 x 64 x 64 blocks loaded around the player
#define WORLD_MASK (WORLD_SIZE - 1)
#define WORLD_H 64
#define MAX_TERRAIN_H 55               // leaves room for trees (+8) below WORLD_H
#define MAX_EDITS 4096

// ---- Player ----
#define WALK_SPEED 5.0f
#define FLY_SPEED 20.0f
#define TURN_SPEED 2.0f                // radians per second
#define REACH 8.0f

// ---- Saves ----
#define AUTOSAVE_MS 60000

#endif
