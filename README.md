# pico-craft

A Minecraft-style voxel sandbox for the ClockworkPi **PicoCalc** with a
**Pico 2 W** (RP2350). It is a rewrite of
[fogleman/craft](https://github.com/fogleman/craft): OpenGL is replaced by a
software voxel raycaster that runs on both cores, at about 20 FPS on the
device. Single-player, offline.

Explore the terrain, fly, and build with 57 block types in up to four saved
worlds, with a day/night cycle and drifting clouds. Like Craft, it is a
sandbox: there is no score and nothing to win.

Craft's terrain generator, noise, block table and movement/collision code are
adapted from the original, so world 1 matches Craft's default world. See
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for all third-party code and
licenses.

## Screenshots

These come from the host harness, which runs the same renderer and HUD on a
PC (so the FPS counter reads 0). On the PicoCalc the picture is the same:
the 3D view is 320×240, rendered at 160×120 and scaled 2×, with the status
panel in the bottom 80 rows.

| | | |
|:---:|:---:|:---:|
| ![A tree on rolling grass hills](docs/screenshots/tree.png) | ![Flowers and tall grass in a seeded world](docs/screenshots/flowers.png) | ![A brick wall placed on grass](docs/screenshots/building.png) |
| Craft's terrain | A random-seed world | Building |
| ![Clouds in a blue sky](docs/screenshots/clouds.png) | ![The same sky at night](docs/screenshots/night.png) | ![Looking down from the top of the world while flying](docs/screenshots/flying.png) |
| Clouds | Night | Flying, with fog at the view limit |
| ![The pause menu](docs/screenshots/menu.png) | ![The block picker grid](docs/screenshots/picker.png) | ![The help page listing all keys](docs/screenshots/help.png) |
| Pause menu (Esc) | Block picker (B) | Help (H or F1) |

## Install

The build makes two things:

- `build/picocraft.uf2`, the program.
- `build/PicoCraft/` (also zipped as `build/PicoCraft.zip`), an app folder
  with the UF2, `app.ini` and `icon.bmp`.

How to install it:

- **PicoMultiLoader:** copy the `PicoCraft` folder to the root of the SD card
  (or unzip `PicoCraft.zip` there). Home shows it with its icon, version and
  description, and the details screen reads the name and version from the
  UF2. **Quit** in the pause menu goes back to the loader and leaves a
  message (`PicoCraft: world 2 saved`) that the menu shows once.
- **Other SD loaders** (uf2loader and similar): copy the same folder, or just
  `picocraft.uf2`, wherever the loader looks. Quit uses the uf2loader
  return-to-menu request, so it works there too.
- **No loader:** hold BOOTSEL, plug in USB and copy `picocraft.uf2` to the
  `RP2350` drive. Quit then just restarts the game.

An SD card (FAT32) is needed for saving; without one the game still runs.

## Controls

Press **H** or **F1** in the game to see these on screen.

| Key | Action |
|---|---|
| I J K L | Move (forward, left, back, right) |
| Arrow keys | Look |
| Space | Jump (or rise while flying) |
| Shift or C | Descend while flying |
| F or Tab | Toggle flying |
| Enter | Break block |
| Backspace or P | Place block |
| Q / E | Previous / next block |
| 1–9 | Select a block on the current hotbar page |
| B | Block picker (all blocks in a grid) |
| H or F1 | Help: all keys on one page (any key closes it) |
| F10 | Save |
| Esc | Pause menu |

### Pause menu

Arrow keys or I/K move, Enter selects, Left/Right (or J/L) change a value,
Esc resumes. Q and X are shortcuts for save-and-quit and quit.

| Entry | What it does |
|---|---|
| Resume | Back to the game |
| Help | The keys page |
| Blocks | Block picker: arrows to move, Enter to pick, Esc to go back |
| World 1–4 | Saves this world, then loads the chosen slot (or starts it fresh) |
| New world | Replaces this slot with a new random world. Press Enter twice. |
| View | Short / medium / long view distance (16, 24, 30 blocks). Shorter is faster. |
| Time | Day/night cycle (10 minutes per day), or fixed day or night |
| Clouds | Cloud layer on or off |
| Colors | 18-bit or 16-bit pixels on the wire. 16-bit is a third less SPI traffic but may not work on every panel; it is never saved, so a reboot brings back 18-bit. |
| Stats | Shows `R<n> L<n> MS` instead of the coordinates: average render time and time spent waiting for the LCD transfer, per frame |
| Save / Save and quit / Quit | Quit returns to the loader (or restarts without one) |

The status bar shows the time of day (top right) and the world slot (bottom
right).

### Saves

Edits are saved automatically every 60 s when something changed, and when
you switch worlds or quit with save. Each save holds your position, the
terrain seed, the time of day and every edited block (up to 4096).

| File (in `/PicoCraft/` on the SD card) | Contents |
|---|---|
| `world1.sav` … `world4.sav` | Worlds 1–4 |
| `settings.cfg` | Menu settings |

The folder is created if it is missing, so saves stay in one place under any
loader, and copying or deleting the `PicoCraft` folder takes them along.
Older builds saved to the card root (`picocraft.sav`, `picocraft2.sav` …,
`picocraft.cfg`); those are still loaded when the folder has no save for that
slot, the next save goes to the folder, and the old files are left alone.

Nothing is written to flash, so a loader and its files there are never
touched. Without a card, saving shows `SAVE FAILED: CHECK SD CARD`. A fresh
world 1 is Craft's original terrain; fresh worlds 2–4 get a random seed.
Delete a `worldN.sav` file to reset that world.

## Build

Requires the Pico SDK 2.1.x, arm-none-eabi-gcc, CMake, Ninja and Python 3.

```sh
export PICO_SDK_PATH=/path/to/pico-sdk
cmake -G Ninja -DPICO_BOARD=pico2_w -DCMAKE_BUILD_TYPE=Release -B build
ninja -C build
```

This produces `build/picocraft.uf2` and the `build/PicoCraft/` app folder.
The version is set once, as `PICOCRAFT_VERSION` in
[CMakeLists.txt](CMakeLists.txt), and goes into both the UF2's binary info and
`app.ini` (template: [pml/app.ini.in](pml/app.ini.in)). Pass
`-DPICOCRAFT_AUTHOR="Your Name"` to set the author. The icon is drawn by
[tools/make_icon.py](tools/make_icon.py) into `pml/icon.bmp`, using
PicoMultiLoader's palette roles so it follows the loader's theme.

The UF2 is made by
[tools/elf2uf2.py](tools/elf2uf2.py) instead of picotool, because the
picotool that the SDK builds with WinLibs gcc crashes.

## Host harness

Renders the screenshots, checks world streaming, save persistence, seeds and
the menu, and prints timings, all without hardware. Needs gcc and Python 3
with Pillow.

```sh
bash tools/host.sh      # writes out/*.png and prints timings
```

To refresh the README pictures, copy the matching files from `out/` into
`docs/screenshots/`.

## Tuning (`src/config.h`)

| Setting | Default | Notes |
|---|---|---|
| `LCD_SPI_HZ` | 62.5 MHz | Lower it (e.g. 40 MHz, or the stock 25 MHz) if the picture is garbled. |
| `LCD_COLMOD_565` | 0 | Startup pixel format (1 = 16-bit). The menu's Colors entry switches it at runtime. |
| `FB_W` × `FB_H` | 160×120 | Render resolution, scaled 2× on screen. |
| `VIEW_NEAR`, `VIEW_MID`, `VIEW_FAR` | 16, 24, 30 | The menu's view distances in blocks. Must stay below 32. |
| `DAY_LENGTH` | 600 | Seconds per day/night cycle. |
| `SYS_CLOCK_KHZ` | 250000 | Core clock. The voltage is set to 1.20 V in `main.c`. |

## Troubleshooting

- **Black screen:** check that the board is a Pico 2 W build (`PICO_BOARD=pico2_w`). USB serial prints the clock and SPI speeds at startup.
- **Garbled or shifted image:** lower `LCD_SPI_HZ`.
- **Garbage after choosing 16-bit colors:** the panel does not accept 16-bit pixels. Switch back in the menu (Esc, then the Colors row), or reboot.
- **Wrong colors** (red and blue swapped, or the image inverted): the panel init in [src/platform/lcd.c](src/platform/lcd.c) uses MADCTL 0x48 (BGR) and INVON, as the stock demo does. Toggle bit 3 of MADCTL, or swap INVON (0x21) for INVOFF (0x20).
- **Keys stick or don't register:** raise `KBD_READ_DELAY_US` in [src/platform/kbd.c](src/platform/kbd.c). The stock demo uses 16 ms.
- **Crashes or hangs:** after a hang, the watchdog reboots the device and the panel shows `FROZE: STAGE a/b`, the steps core0 and core1 were stuck on (see `ST_*` in [src/main.c](src/main.c)).
  - Try a lower `SYS_CLOCK_KHZ`, for example 200000.
  - Flash is slowed to clk_sys/3 at startup (`set_flash_timing` in main.c). At the board default of /2 (125 MHz) the game crashes.
- **Save fails:** check that the card is in and FAT32. The save is written to a `.tmp` file and then renamed, so a failed or interrupted save keeps the previous one.
- **Corrupt world after an update:** a save from an incompatible build. Delete the `.sav` file from the card (`/PicoCraft/worldN.sav`, or the old one in the root). Saves from the previous format (`PCR2`) still load, as seed 0.

## Layout

- `src/` contains the portable core in plain C (world, worldgen, raycast, player, hud, menu, noise, item), shared by the device and host builds.
- `src/platform/` holds the PicoCalc drivers: LCD over SPI with DMA, the I²C keyboard, the SD card (spi0) and saves.
- `lib/fatfs/` is ChaN's FatFs R0.16, used for the SD card.
- `src/host/` is the host harness.
- `tools/` contains texture conversion, ELF→UF2 and the host build script.
- `assets/texture.png` is Craft's texture atlas, converted into `src/textures.h`.
- `docs/` holds the plan, design notes and screenshots.

## Credits and licenses

pico-craft builds on Craft by Michael Fogleman, the noise library by Casey
Duncan, FatFs by ChaN, and the Raspberry Pi Pico SDK with TinyUSB. The
PicoCalc LCD and keyboard setup follows ClockworkPi's PicoCalc examples.
Details and full license texts are in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
