cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico2_w CACHE STRING "Board type")
# The picotool that the SDK fetches and builds with the local WinLibs gcc
# crashes, so don't use it; tools/elf2uf2.py makes the UF2 instead.
set(PICO_NO_PICOTOOL 1)
include(pico_sdk_import.cmake)

project(picocraft C CXX ASM)
# One version for the UF2's binary_info and the PicoMultiLoader app.ini.
set(PICOCRAFT_VERSION 1.0.0)
set(PICOCRAFT_AUTHOR "pico-craft" CACHE STRING "Author shown by app loaders")
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

add_executable(picocraft
    src/main.c
    src/hud.c
    src/item.c
    src/menu.c
    src/noise.c
    src/player.c
    src/raycast.c
    src/world.c
    src/worldgen.c
    src/platform/kbd.c
    src/platform/lcd.c
    src/platform/save.c
    src/platform/sd.c
    lib/fatfs/ff.c
    lib/fatfs/ffunicode.c
)
target_include_directories(picocraft PRIVATE lib/fatfs)

target_compile_definitions(picocraft PRIVATE
    PICOCRAFT_DEVICE=1
    PICO_CLOCK_ADJUST_PERI_CLOCK_WITH_SYS_CLOCK=1
)
target_compile_options(picocraft PRIVATE -O2 -Wall -Wextra)

target_link_libraries(picocraft
    pico_stdlib
    pico_multicore
    pico_rand
    hardware_spi
    hardware_dma
    hardware_i2c
    hardware_vreg
    hardware_clocks
    hardware_watchdog
)

pico_enable_stdio_usb(picocraft 1)
pico_enable_stdio_uart(picocraft 0)
pico_add_extra_outputs(picocraft)
# Loaders show these from the binary itself (PicoMultiLoader's details screen,
# picotool info).
pico_set_program_name(picocraft "PicoCraft")
pico_set_program_version(picocraft "${PICOCRAFT_VERSION}")
pico_set_program_description(picocraft "Minecraft-style voxel sandbox for the PicoCalc")

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(TARGET picocraft POST_BUILD
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tools/elf2uf2.py
        $<TARGET_FILE:picocraft> ${CMAKE_CURRENT_BINARY_DIR}/picocraft.uf2
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:picocraft>
    VERBATIM)

# App folder for the SD card: build/PicoCraft/ with app.ini, icon.bmp and the
# UF2, plus PicoCraft.zip of it. PicoMultiLoader reads app.ini and the icon;
# other loaders just see picocraft.uf2 in a folder.
set(PML_DIR ${CMAKE_CURRENT_BINARY_DIR}/PicoCraft)
configure_file(pml/app.ini.in ${PML_DIR}/app.ini @ONLY NEWLINE_STYLE UNIX)
add_custom_command(TARGET picocraft POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/pml/icon.bmp ${PML_DIR}/icon.bmp
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_BINARY_DIR}/picocraft.uf2 ${PML_DIR}/picocraft.uf2
    COMMAND ${CMAKE_COMMAND} -E tar cf PicoCraft.zip --format=zip PicoCraft
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    VERBATIM)
