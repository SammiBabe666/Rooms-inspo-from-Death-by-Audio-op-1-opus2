/* rooms_presets.h: ROOMS's twelve presets, recalled on the effect page with shift + orange.
 * Each is the eight parameters: FREQ, DEPTH, TIME, DRY/FX (0..32767), MODE (0 room, 1 digit, 2 peak, 3 gate,
 * 4 wave, 5 gong), TONE (16384 flat), FREEZE (0/1), and its own number (1..12, for the page's caption).
 * The single source: docs/PRESETS.md and the tests read this file. Copyright (C) 2026 Nola Drift. GPL-3.0-or-later. */
#ifndef ROOMS_PRESETS_H
#define ROOMS_PRESETS_H
#include <stdint.h>

#define RM_PRESETS 12

typedef struct { const char *name; int16_t par[8]; } rm_preset;

static const rm_preset rm_presets[RM_PRESETS] = {
    /*  name                       freq   depth  time   mix    mode tone  frz  no */
    { "empty hall",              { 18000,  6000, 24000, 14000, 0, 15000, 0,  1 } },
    { "fluorescent sleep",       {  4000, 12000, 26000, 18000, 4, 12000, 0,  2 } },
    { "broken reception",        {  9000, 20000, 10000, 15000, 1, 20000, 0,  3 } },
    { "endless corridor",        { 26000, 26000, 22000, 16000, 1, 14000, 0,  4 } },
    { "cathedral without walls", { 22000, 14000, 32767, 20000, 0, 17000, 0,  5 } },
    { "the locked door",         { 20000,  4000, 16000, 17000, 3, 16384, 0,  6 } },
    { "digital ghost",           { 24000,  6000, 20000, 15000, 5, 18000, 0,  7 } },
    { "afterimage",              { 14000, 26000, 22000, 16000, 2, 16384, 0,  8 } },
    { "frozen chamber",          { 16000, 22000, 31000, 18000, 3, 15000, 0,  9 } },
    { "metallic dream",          {  9000, 24000, 24000, 15000, 5, 16384, 0, 10 } },
    { "the last room",           {  5000, 18000, 28000, 20000, 2, 10000, 0, 11 } },
    { "spaces between",          { 14000, 22000, 30000, 22000, 4, 18000, 0, 12 } },
};

#endif
