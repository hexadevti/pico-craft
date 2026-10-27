# Third-party notices

pico-craft contains, or is built from, the third-party components listed
below. Each section names what was used, where it lives in this repository,
whether it ends up in the firmware (`picocraft.uf2`), and its license.

| Component | Used for | In this repo | In the firmware | License |
|---|---|---|---|---|
| [Craft](https://github.com/fogleman/craft) | Terrain generator, block table, movement and collision, texture atlas | Adapted into `src/worldgen.c`, `src/item.c/.h`, `src/player.c/.h`, `src/noise.c/.h`; `assets/texture.png` (converted to `src/textures.h`) | Yes | MIT |
| [noise](https://github.com/caseman/noise) | Simplex noise for the terrain and clouds | `src/noise.c`, `src/noise.h` (via Craft) | Yes | MIT |
| [FatFs](http://elm-chan.org/fsw/ff/) R0.16 | FAT file system on the SD card | `lib/fatfs/` | Yes | FatFs license (BSD-style, 1 clause) |
| [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk) 2.1.1 | Hardware drivers, runtime, multicore | Not included; `pico_sdk_import.cmake` is a copy from the SDK | Yes | BSD 3-Clause |
| [TinyUSB](https://github.com/hathach/tinyusb) 0.18.0 | USB serial (debug output), through the Pico SDK | Not included | Yes | MIT |
| [ClockworkPi PicoCalc](https://github.com/clockworkpi/PicoCalc) examples | LCD init sequence and keyboard protocol (`picocalc_helloworld`, `picocalc_keyboard`) | No code copied; `src/platform/lcd.c` and `kbd.c` follow the register values and protocol | Register values only | See the PicoCalc repository |
| PicoMultiLoader | SD card driver and loader handshake | `src/platform/sd.c` is trimmed from its `rp2xxx/src/sdcard.c` | Yes | Same author as pico-craft |

Build-time tools (not part of the firmware): CMake, Ninja, the GNU Arm
toolchain, Python 3 and [Pillow](https://python-pillow.org/) (used by
`tools/make_textures.py`, `tools/make_icon.py` and `tools/ppm2png.py`).

---

## Craft

Portions of `src/noise.c/.h`, `src/item.c/.h`, `src/worldgen.c`,
`src/player.c/.h` and `assets/texture.png` are derived from Craft. The license
is also in [LICENSE-craft](LICENSE-craft).

```
Copyright (C) 2013 Michael Fogleman

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## noise

`src/noise.c` and `src/noise.h` are derived from Casey Duncan's noise library,
by way of Craft. pico-craft changed `seed()` to support random world seeds.

```
Copyright (c) 2008 Casey Duncan

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## FatFs

`lib/fatfs/` is FatFs R0.16 by ChaN, configured in `lib/fatfs/ffconf.h`
(read-write, long file names, no RTC). The full license document is
[lib/fatfs/LICENSE.txt](lib/fatfs/LICENSE.txt).

```
FatFs - Generic FAT Filesystem Module
Copyright (C) 2025, ChaN, all right reserved.

FatFs module is an open source software. Redistribution and use of FatFs in
source and binary forms, with or without modification, are permitted provided
that the following condition is met:

1. Redistributions of source code must retain the above copyright notice,
   this condition and the following disclaimer.

This software is provided by the copyright holder and contributors "AS IS"
and any warranties related to this software are DISCLAIMED.
The copyright owner or contributors be NOT LIABLE for any damages caused
by use of this software.
```

## Raspberry Pi Pico SDK

The firmware is linked against the Pico SDK, and `pico_sdk_import.cmake` is a
copy of the SDK's `external/pico_sdk_import.cmake`.

```
Copyright 2020 (c) 2020 Raspberry Pi (Trading) Ltd.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

3. Neither the name of the copyright holder nor the names of its contributors
   may be used to endorse or promote products derived from this software
   without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## TinyUSB

Linked into the firmware by the Pico SDK for USB serial output.

```
The MIT License (MIT)

Copyright (c) 2018, hathach (tinyusb.org)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

## ClockworkPi PicoCalc examples

The LCD panel init sequence in `src/platform/lcd.c` (gamma, power, VCOM,
MADCTL and the other register values) and the keyboard register protocol in
`src/platform/kbd.c` follow ClockworkPi's `Code/picocalc_helloworld` and
`Code/picocalc_keyboard` in https://github.com/clockworkpi/PicoCalc. No source
files were copied. See that repository for its terms.

## PicoMultiLoader

`src/platform/sd.c` is trimmed from PicoMultiLoader's `rp2xxx/src/sdcard.c`,
and the quit-to-loader handshake in `src/main.c` follows PicoMultiLoader's
README. Both projects have the same author.
