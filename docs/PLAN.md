# PicoCraft: rewrite fogleman/craft for the PicoCalc (Pico 2 W / RP2350), speed first

## Context
The user wants Craft (an OpenGL Minecraft clone, https://github.com/fogleman/craft) running on a ClockworkPi PicoCalc with a Pico 2 W. The RP2350 has no GPU and 520 KB SRAM, so this is a rewrite: reuse Craft's game logic (terrain generation, blocks, physics, hit-testing, textures) and replace OpenGL with a dual-core software voxel raycaster. The user chose **speed over visual fidelity**.

Toolchain (checked): `PICO_SDK_PATH=C:\Users\lucia\repos\pico\pico-sdk` (SDK 2.1.1), arm-none-eabi-gcc 14.2, CMake, Ninja, host gcc (WinLibs) and Python 3.12 with Pillow. No picotool, so flashing is by dragging the UF2 onto the drive in BOOTSEL mode.

## Hardware facts (from clockworkpi/PicoCalc `Code/picocalc_helloworld` and `picocalc_keyboard`)
- **LCD:** ST7365P (driven with the ILI9488 init sequence), 320×320, on spi1. Pins: SCK 10, MOSI 11, MISO 12, CS 13, DC 14, RST 15.
  - Stock settings: COLMOD 0x66 (RGB666, 3 bytes/pixel), INVON, MADCTL 0x48, SPI at 25 MHz.
- **Keyboard:** STM32 on i2c1, SDA 6, SCL 7, address 0x1F.
  - Register 0x09 is the FIFO read. It returns `[state, key]`, where state is 1 pressed, 2 hold, 3 released.
  - Key codes: arrows ←0xB4 ↑0xB5 ↓0xB6 →0xB7, Esc 0xB1, Enter 0x0A, Shift 0xA2/0xA3, Ctrl 0xA5, Alt 0xA1, F1–F10 0x81–0x90.
  - The demo runs i2c at 10 kHz with a 16 ms wait. Both are too slow; we'll try 100 kHz with a short wait.

## Architecture
New project at `C:\Users\lucia\repos\pico-craft\` (chosen by the user), `PICO_BOARD=pico2_w`. Wi-Fi and the CYW43 chip are left uninitialized.

```
pico-craft/
  CMakeLists.txt, pico_sdk_import.cmake
  tools/make_textures.py      # Craft texture.png -> 16x16 RGB565 tiles in src/textures.h
  src/
    main.c                    # init, clocks, game loop (core0)
    config.h                  # resolution, view distance, SPI speed, world size
    noise.c/.h                # copied from Craft (simplex noise)
    item.c/.h                 # block ids + tile mapping, adapted from Craft item.c
    worldgen.c/.h             # Craft world.c create_world, adapted (clouds dropped)
    world.c/.h                # cached block grid + streaming of columns + edit overlay
    player.c/.h               # movement/collision/gravity/flying, from Craft main.c collide()
    raycast.c/.h              # DDA voxel renderer; renders rows [y0,y1) into a framebuffer
    hud.c/.h                  # crosshair, block hotbar, FPS/coords text (tiny 5x7 font)
    platform/  (device only)
      lcd.c/.h                # ST7365P init + DMA streaming with 2x scaling and RGB565->RGB666
      kbd.c/.h                # i2c keyboard FIFO -> held-key bitmap
      save.c/.h               # edit log in the last 64 KB of flash
    host/
      host_main.c             # headless build (host gcc): renders frames to PNG/PPM + timing
```

Core logic (`world`, `worldgen`, `raycast`, `player`, `hud`, `noise`) is plain C with no SDK dependencies. That lets the same code build on the host for screenshots and testing.

### Key design decisions
- **Rendering:** the internal framebuffer is 160×120 RGB565 (38 KB, double-buffered at 77 KB). It is scaled 2× to a 320×240 viewport. The bottom 80 rows hold a static HUD (hotbar, coordinates, FPS) that is only redrawn when it changes. That cuts SPI traffic by 25%. Resolution and viewport are set in `config.h` (full-screen 160×160 is the alternative).
- **Raycaster:** one ray per pixel using a DDA (Amanatides–Woo) through a byte grid, capped at about 40 blocks.
  - Per-face shading (top/sides/bottom) plus distance fog that blends into the sky color, sampling 16×16 Craft textures.
  - Transparent plants (grass tufts, flowers) are skipped on alpha and the ray continues. Glass is treated as solid in the speed build.
  - Rows are split between the cores: core0 does even rows and core1 odd rows, synchronized by the multicore FIFO. Floats on the M33 FPU, hot loops marked `__not_in_flash_func`, and the textures used are copied into SRAM.
- **Display:** DMA from a ping-pong pair of 960-byte line buffers. Each 160-pixel framebuffer row is expanded to 320 RGB666 pixels and sent twice. This overlaps with rendering the next frame.
  - SPI is pushed from 25 MHz toward 62.5 MHz, with `clk_peri` set from `clk_sys`. The value is configurable and falls back if the panel shows corruption.
  - There is an experimental `LCD_COLMOD_565` flag to try 16-bit pixels for another 33% less traffic.
- **Clocks:** overclock to 250 MHz (`vreg_set_voltage(VREG_VOLTAGE_1_15)` and `set_sys_clock_khz`).
- **World:** a 64×64×64 byte grid (256 KB) in SRAM, organized toroidally as 4×4 columns of 16×16 chunks. When the player crosses a chunk boundary, the far row of columns is regenerated from Craft's terrain functions and saved edits are applied on top.
  - Heights are clamped to 0–63. Craft's clouds at y=64–71 are dropped (speed first); the sky is a flat gradient.
- **Edits/saves:** placed or broken blocks go into an in-RAM edit list (x, y, z, block; up to about 8k entries). It is written to the last 64 KB of flash with `flash_safe_execute`, which pauses core1, when the user presses F10 and on a periodic autosave. It is loaded at boot.
- **Gameplay kept from Craft:** walking, jumping, gravity and collision; flying (F toggles); hit-testing for break/place; a hotbar of the placeable block types; spawn at the terrain height.
- **Dropped from Craft:** multiplayer and network, SQLite, signs and text, day/night cycle, clouds, ambient occlusion, chat and commands.
- **Controls:**
  - WASD to move.
  - Arrow keys to look.
  - Space to jump (to rise when flying).
  - Shift to descend when flying.
  - Enter to break a block.
  - Backspace (or `K`) to place a block.
  - Q/E or 1–9 to select a block.
  - F to toggle flying.
  - F10 to save.
  - Esc for a pause/quit menu.

  Held keys come from tracking pressed and released events from the keyboard FIFO, drained every frame.

## Implementation steps
1. Clone fogleman/craft into the scratchpad as **reference only**. Copy and adapt `noise.c`, `world.c` (generation), `item.c` and the collision/hit-test code from `main.c`. Craft is MIT-licensed, so its license and attribution go in `LICENSE-craft`.
2. Write `tools/make_textures.py`: Craft's `textures/texture.png` → `src/textures.h` (only the tiles used, RGB565, alpha as a reserved key color).
3. Write the portable core: world, worldgen, raycast, player and hud.
4. Write the host harness (`host/host_main.c`, built with host gcc). It renders frames from a few camera positions to PNG and reports ms/frame. Iterate on correctness and visuals using screenshots (I can view PNGs).
5. Write the device platform layer (lcd, kbd, save), `main.c` with the dual-core render loop, and the CMake build for `pico2_w`.
6. Build the `.uf2` with Ninja and fix all warnings and errors.
7. Write `README.md` with build and flash steps, controls, and the `config.h` tuning knobs.

## Verification
- **Host:** `host_main` produces PNG screenshots (spawn view, looking at trees, a placed block, flying high). I check them visually and confirm the raycast hit-test matches the rendered crosshair target. A ms/frame number gives a rough performance sanity check.
- **Device build:** `cmake -G Ninja -DPICO_BOARD=pico2_w .. && ninja` produces `picocraft.uf2` with no errors. Check the size report: SRAM use under about 480 KB, which leaves room for the stack.
- **On hardware (the user):** hold BOOTSEL on the Pico 2 W, plug in USB, copy `picocraft.uf2`, then report what you see: screen output, FPS shown on the HUD, whether the keys work, and save/reload after a power cycle.
  - If the screen is garbled, lower `LCD_SPI_HZ` in `config.h`.
  - If the colors are wrong, toggle inversion/BGR.
  - USB serial stdio is enabled for debug logs.
- **Expected performance:** about 15–25 FPS at 160×120 with a 40-block view. This is unverified until it runs on the device; the HUD FPS counter will tell.
