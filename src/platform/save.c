// Saves are files on the SD card: /picocraft.sav for world 1 and
// /picocraftN.sav for world N, each a 40-byte header and then the edit list.
// Menu settings go to /picocraft.cfg. Nothing is written to flash, which
// under PicoMultiLoader also holds the loader's Wi-Fi files.
//
// A save is written to a .tmp file and then renamed, so a power cut leaves
// either the old save or the new one. If it hits between removing the old
// file and the rename, the load falls back to the .tmp file.
#include <stdio.h>
#include <string.h>
#include "ff.h"
#include "../config.h"
#include "../world.h"
#include "save.h"
#include "sd.h"

#define SETTINGS_PATH "/picocraft.cfg"
#define SAVE_MAGIC_V2 0x50435232u   // "PCR2": 32-byte header, seed 0
#define SAVE_MAGIC 0x50435233u      // "PCR3"
#define SETTINGS_MAGIC 0x50435331u  // "PCS1"

typedef struct {
    uint32_t magic;
    uint32_t count;
    float x, y, z, rx, ry;
    int32_t flying;
    uint32_t seed;        // PCR3 only
    float time_of_day;    // PCR3 only
} Header;

#define HEADER_V2_SIZE 32
_Static_assert(sizeof(Header) == 40, "header layout changed");

typedef struct {
    uint32_t magic;
    uint8_t slot, view, time_mode, clouds, stats, pad[3];
} SettingsFile;

static void slot_path(char *buf, int len, int slot, const char *ext) {
    if (slot <= 1) {
        snprintf(buf, len, "/picocraft.%s", ext);
    }
    else {
        snprintf(buf, len, "/picocraft%d.%s", slot, ext);
    }
}

static bool write_file(const char *path, const Header *h) {
    FIL f;
    if (f_open(&f, path, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) {
        return false;
    }
    UINT n, size = h->count * sizeof(Edit);
    bool ok = f_write(&f, h, sizeof(*h), &n) == FR_OK && n == sizeof(*h) &&
        f_write(&f, world_edits, size, &n) == FR_OK && n == size;
    return f_close(&f) == FR_OK && ok;
}

bool save_write(int slot, const Player *p, const SaveInfo *info) {
    if (!sd_mount()) {
        return false;
    }
    char save[32], temp[32];
    slot_path(save, sizeof(save), slot, "sav");
    slot_path(temp, sizeof(temp), slot, "tmp");
    Header h = {
        .magic = SAVE_MAGIC,
        .count = world_edit_count,
        .x = p->x, .y = p->y, .z = p->z,
        .rx = p->rx, .ry = p->ry,
        .flying = p->flying,
        .seed = info->seed,
        .time_of_day = info->time_of_day,
    };
    if (!write_file(temp, &h)) {
        return false;
    }
    FRESULT fr = f_unlink(save);
    if (fr != FR_OK && fr != FR_NO_FILE) {
        return false;
    }
    if (f_rename(temp, save) != FR_OK) {
        return false;
    }
    world_edits_dirty = 0;
    return true;
}

static bool read_file(const char *path, Player *p, SaveInfo *info) {
    FIL f;
    if (f_open(&f, path, FA_READ) != FR_OK) {
        return false;
    }
    Header h;
    UINT n;
    bool ok = f_read(&f, &h, HEADER_V2_SIZE, &n) == FR_OK &&
        n == HEADER_V2_SIZE && h.count <= MAX_EDITS;
    if (ok && h.magic == SAVE_MAGIC) {
        UINT rest = sizeof(h) - HEADER_V2_SIZE;
        ok = f_read(&f, (uint8_t *)&h + HEADER_V2_SIZE, rest, &n) == FR_OK &&
            n == rest;
    }
    else if (ok && h.magic == SAVE_MAGIC_V2) {
        h.seed = 0;
        h.time_of_day = 0.4f;
    }
    else {
        ok = false;
    }
    if (ok) {
        UINT size = h.count * sizeof(Edit);
        ok = f_read(&f, world_edits, size, &n) == FR_OK && n == size;
    }
    f_close(&f);
    if (!ok) {
        return false;
    }
    world_edit_count = h.count;
    world_edits_dirty = 0;
    p->x = h.x;
    p->y = h.y;
    p->z = h.z;
    p->rx = h.rx;
    p->ry = h.ry;
    p->dy = 0;
    p->flying = h.flying;
    info->seed = h.seed;
    info->time_of_day = h.time_of_day;
    return true;
}

bool save_load(int slot, Player *p, SaveInfo *info) {
    world_edit_count = 0;
    world_edits_dirty = 0;
    if (!sd_mount()) {
        return false;
    }
    char save[32], temp[32];
    slot_path(save, sizeof(save), slot, "sav");
    slot_path(temp, sizeof(temp), slot, "tmp");
    // A failed read may have left part of an edit list behind.
    if (read_file(save, p, info) || read_file(temp, p, info)) {
        return true;
    }
    world_edit_count = 0;
    return false;
}

bool settings_load(Settings *s) {
    *s = settings_default();
    if (!sd_mount()) {
        return false;
    }
    FIL f;
    if (f_open(&f, SETTINGS_PATH, FA_READ) != FR_OK) {
        return false;
    }
    SettingsFile sf;
    UINT n;
    bool ok = f_read(&f, &sf, sizeof(sf), &n) == FR_OK && n == sizeof(sf) &&
        sf.magic == SETTINGS_MAGIC;
    f_close(&f);
    if (!ok) {
        return false;
    }
    if (sf.slot >= 1 && sf.slot <= WORLD_SLOTS) s->slot = sf.slot;
    if (sf.view < VIEW_COUNT) s->view = sf.view;
    if (sf.time_mode < TIME_COUNT) s->time_mode = sf.time_mode;
    s->clouds = sf.clouds != 0;
    s->stats = sf.stats != 0;
    return true;
}

// 16-bit color is left out on purpose: if the panel does not support it the
// picture is garbage, and a reboot must bring back a working display.
bool settings_save(const Settings *s) {
    if (!sd_mount()) {
        return false;
    }
    SettingsFile sf = {
        .magic = SETTINGS_MAGIC,
        .slot = s->slot, .view = s->view, .time_mode = s->time_mode,
        .clouds = s->clouds, .stats = s->stats,
    };
    FIL f;
    if (f_open(&f, SETTINGS_PATH, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) {
        return false;
    }
    UINT n;
    bool ok = f_write(&f, &sf, sizeof(sf), &n) == FR_OK && n == sizeof(sf);
    return f_close(&f) == FR_OK && ok;
}
