#!/bin/sh
# Build and run the host harness: screenshots land in out/*.png.
set -e
cd "$(dirname "$0")/.."
mkdir -p build-host out
gcc -std=c11 -O2 -Wall -Wextra -o build-host/picocraft_host \
    src/host/host_main.c src/raycast.c src/world.c src/worldgen.c \
    src/player.c src/item.c src/hud.c src/menu.c src/noise.c -lm
./build-host/picocraft_host
python tools/ppm2png.py
