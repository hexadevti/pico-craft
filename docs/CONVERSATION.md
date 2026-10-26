# Conversation summary (2026-10-25)

This summarizes the Claude Code session where the project was planned, so a new session can pick up from here.

## 1. The request
"Are you able to port https://github.com/fogleman/craft to the PicoCalc with RP2350?"

## 2. Answer: possible, but it's a rewrite, not a port
Craft is built on desktop OpenGL, and the RP2350 has no GPU. The game logic carries over, but the renderer must be replaced.

| Craft depends on | PicoCalc + RP2350 has | Plan |
|---|---|---|
| OpenGL 3.3 / GLSL / GLEW / GLFW | No GPU; 2× Cortex-M33 @150 MHz (OC ~250), single-precision FPU | Software renderer |
| Hundreds of MB RAM for chunk meshes | 520 KB SRAM (+ 8 MB slow PSRAM on the PicoCalc board) | Small loaded world, paged chunks |
| Large window | 320×320 SPI LCD | Render low resolution, upscale 2×; SPI bandwidth is the bottleneck |
| SQLite saves | microSD / flash | Simple edit log (flash chosen in the plan) |
| libcurl + multiplayer server | None | Dropped |
| Mouse look | I2C keyboard | Arrow keys to look, WASD to move |

**Carries over almost unchanged:** simplex-noise terrain generation (`noise.c`, `world.c`), block types, trees and plants, player physics, collision, flying, and block hit-testing for place/break.

**Chosen approach:** a voxel **raycaster** (per-pixel DDA) instead of a triangle rasterizer. It needs no meshes and no z-buffer, its cost scales with pixel count, and it splits well across 2 cores. Rough estimate: 10–20+ FPS with a 32–48 block view, unverified until it runs on hardware.

**Limitation:** Claude cannot flash or test on hardware. Claude writes the code and builds the UF2, the user flashes it and reports back, and we iterate. A host (PC) build that renders screenshots is planned so the renderer can be checked without the device.

## 3. User's answers
1. Core module: **Pico 2 W**
2. Pico SDK installed: **yes** (verified, see CLAUDE.md)
3. Priority: **speed first** (simpler visuals)

## 4. Alternative raised by the user: ESP32-P4 Wi-Fi board
The user asked whether to use an ESP32-P4 board instead, if the RP2350 is too weak.

| | RP2350 | ESP32-P4 |
|---|---|---|
| CPU | 2× M33, 150 MHz (~250 OC) | 2× RISC-V 400 MHz + SIMD, about 2–3× faster here |
| Fast RAM | 520 KB | 768 KB + 32 MB PSRAM: bigger world, longer view distance |
| Display link | SPI to the ST7365P | **Same SPI link**, so a similar FPS ceiling |
| GPU | None | None for 3D. The 2D PPA could do the scaling. |
| PicoCalc fit | Official, drop-in | Community hack (Waveshare ESP32-P4-WIFI6; pins remapped; only MicroPython shown so far) |
| Toolchain | Pico SDK (installed) | ESP-IDF (not installed) |

References:
- [Forum thread](https://forum.clockworkpi.com/t/esp32-p4-wifi6-on-the-picocalc/23095) (code in a GitHub repo by Pedrocasf, linked from the thread)
- [Waveshare ESP32-P4-Pico](https://www.waveshare.com/product/esp32-related/boards-kits/esp32-p4/esp32-p4-pico.htm)

**Conclusion:** the RP2350 is not too weak for the speed-first version. The bottleneck is the SPI display, which both boards share, so the P4 would mostly buy visuals (view distance, world size, clouds), not much more FPS.

**Recommendation:** build for the RP2350 first, keeping the core portable. Only the platform layer (`lcd`, `kbd`, `save`, about 300 lines) would need rewriting for ESP-IDF later.

## 5. Status / open question
- **Open:** the user has not yet confirmed whether to start on the RP2350 (recommended) or go straight to the ESP32-P4.
- No code has been written yet. The full implementation plan is in [PLAN.md](PLAN.md).
