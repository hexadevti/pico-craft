# pico-craft

A rewrite of [fogleman/craft](https://github.com/fogleman/craft) (an OpenGL Minecraft clone, MIT) for the **ClockworkPi PicoCalc**, using a **Pico 2 W (RP2350)** core module. OpenGL is replaced by a dual-core software voxel raycaster. **Priority: speed over visual fidelity.**

- How we got here and why: [docs/CONVERSATION.md](docs/CONVERSATION.md)
- Full implementation plan: [docs/PLAN.md](docs/PLAN.md)

## Status
The first full implementation is done for the RP2350. Online and multiplayer features were dropped by the user's choice.
- Host harness: renders correct screenshots and passes the streaming and persistence checks. A frame takes about 2.2 ms on one thread.
- Device: `build/picocraft.uf2` builds with no warnings and uses about 432 KB of static SRAM.
- **Feature round 2 (2026-10-26, not yet tested on hardware):** a pause menu (`src/menu.c`), block picker, 4 world slots, new world with a random seed (`world_set_seed`), view distance option, clouds, day/night cycle, a clock and slot in the status bar, a stats readout (render ms vs LCD wait ms), and a runtime 16/18-bit color toggle (`lcd_set_565`, never persisted). Settings are in `/picocraft.cfg`; saves use the PCR3 header (seed and time of day) and still read PCR2.
- **Hardware status (user tests):**
  - Confirmed working: display (stable, right colors), about 20 FPS, movement and looking around.
  - The random freeze was fixed by the flash timing change (clk_sys/3) and vreg 1.20 V.
  - Flash saves froze the device, and under the user's loader they also destroyed its Wi-Fi files.
  - The user runs games from **PicoMultiLoader** (`C:\Users\lucia\repos\PicoMultiLoader`, the user's own project). On the RP2350 it puts the app at 0x2000 (3832 KB window) and the Wi-Fi files in the last 256 KB of flash (0x3C0000). It also uses watchdog scratch 0-3 for its own handshakes (see its README).
  - **Saves now go to `/picocraft.sav` on the SD card**, never to flash. This uses FatFs R0.16 in `lib/fatfs` and an SD driver in `src/platform/sd.c`, both copied from PicoMultiLoader. This has not been tested yet.
  - SD saves confirmed working by the user.
  - IJKL movement and quitting to the loader from the pause menu are confirmed working. `multicore_reset_core1()` hung the quit, so it was removed; core1 is idle while paused.
- PML packaging (untested on hardware):
  - The build also writes `build/PicoCraft/` (app.ini from `pml/app.ini.in`, `pml/icon.bmp` from `tools/make_icon.py`, the UF2) and `build/PicoCraft.zip`. `pml_app.py check` passes.
  - `PICOCRAFT_VERSION` in CMake feeds binary_info and app.ini.
  - Saves moved to `/PicoCraft/worldN.sav` and `settings.cfg`. The folder is created if missing, and the old root files are read as a fallback.
  - Quit writes `/pml/exit.txt`, but only when `/pml` exists.
- The picotool fetched by the SDK crashes (it is built with WinLibs gcc 16), so CMake sets `PICO_NO_PICOTOOL` and `tools/elf2uf2.py` writes the UF2 instead.

## Key decisions
- Craft is used as reference only: clone it into a temp dir and adapt `noise.c`, `world.c` (terrain generation), `item.c`, and the collision/hit-test code from `main.c`. Keep Craft's MIT license in `LICENSE-craft`.
- The portable core (`world`, `worldgen`, `raycast`, `player`, `hud`, `menu`, `noise`) is plain C with no SDK includes. It builds on the host for PNG screenshots and timing (`src/host/`) and can later be ported to an ESP32-P4.
- The platform layer (`src/platform/`) holds the LCD, keyboard, SD card and save code for the Pico SDK.
- Rendering: 160×120 RGB565 framebuffer, scaled 2× into a 320×240 viewport, with a static HUD in the bottom 80 rows. Rows are split across both cores. Display updates use DMA with RGB565→RGB666 line expansion.
- World: a 64×64×64 byte grid in SRAM, organized toroidally in 16×16 chunks streamed around the player. Clouds are a 2D plane in the sky shader, not blocks. Edits are saved to `/PicoCraft/worldN.sav` on the SD card (older builds used the card root). Never write to flash: PicoMultiLoader keeps its Wi-Fi files there.
- Overclock to 250 MHz. Wi-Fi/CYW43 is left uninitialized.

## Toolchain (verified on this machine)
- `PICO_SDK_PATH=C:\Users\lucia\repos\pico\pico-sdk` (SDK 2.1.1)
- arm-none-eabi-gcc 14.2, CMake, Ninja. `~/.pico-sdk` also has SDK and toolchain copies.
- Host gcc (WinLibs mingw64) and Python 3.12 with Pillow, for the host harness and texture conversion.
- No picotool. To flash, hold BOOTSEL, plug in USB and copy the `.uf2` file.
- Build: `cmake -G Ninja -DPICO_BOARD=pico2_w -B build && ninja -C build`

## PicoCalc hardware (from clockworkpi/PicoCalc `Code/picocalc_helloworld`, `Code/picocalc_keyboard`)
- **LCD:** ST7365P (uses the ILI9488 init sequence), 320×320, on spi1.
  - Pins: SCK 10, MOSI 11, MISO 12, CS 13, DC 14, RST 15.
  - Stock settings: COLMOD 0x66 (RGB666, 3 bytes per pixel), INVON, MADCTL 0x48, 25 MHz. We'll try higher speeds and 16-bit color.
- **Keyboard:** STM32 on i2c1, SDA 6, SCL 7, address 0x1F.
  - Write register 0x09, then read 2 bytes `[state, key]`. State is 1 pressed, 2 hold, 3 released.
  - Key codes: ←0xB4 ↑0xB5 ↓0xB6 →0xB7, Esc 0xB1, Enter 0x0A, Backspace 0x08, Tab 0x09, Shift 0xA2/0xA3, Ctrl 0xA5, Alt 0xA1, F1–F10 0x81–0x90.
  - The demo uses 10 kHz and a 16 ms wait; we'll try 100 kHz with a short wait.

## Controls
- IJKL to move (the user's choice), arrow keys to look.
- Space to jump or rise, Shift to descend while flying, F to toggle flying.
- Enter to break, Backspace or P to place.
- Q/E or 1–9 to select a block.
- B opens the block picker, H or F1 the help page. F10 saves. Esc opens the pause menu (arrows or I/K, Enter, Esc); in it, Q saves and quits to PicoMultiLoader (watchdog scratch0 = 0xe98cc638, scratch1 = 1), and X quits without saving.

## Working notes
- Claude cannot flash or run on hardware. Verify on the host (screenshots and timing), make sure the UF2 builds cleanly, then ask the user to test on the device.
