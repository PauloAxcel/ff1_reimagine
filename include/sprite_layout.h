#ifndef FF1_SPRITE_LAYOUT_H
#define FF1_SPRITE_LAYOUT_H

/*
 * M9: pure slot-layout arithmetic for the sprite atlas (no raylib —
 * included by sprites.c and unit-tested headlessly).
 *
 * Allocation order: tiles (2 frames each) -> heroes (5 poses each) ->
 * enemies -> vehicles (ship/canoe/airship, 2 frames; FOOT unused) -> bosses.
 */

#include "game_types.h"

#define SPRITE_ATLAS_W 256
#define SPRITE_ATLAS_H 256

enum {
    NSPR_TILE  = (TILE_TOWER + 1) * 2, /* 14 tile types x 2 frames = 28 */
    NSPR_HERO  = CLASS_COUNT * 5,      /* 12 classes x 5 poses    = 60 */
    NSPR_ENEMY = ENEMY_COUNT,          /*                           20 */
    NSPR_VEH   = 6,                    /* 3 vehicles x 2 frames       6 */
    NSPR_BOSS  = BOSS_COUNT,           /*                          13 */
    NSPR_TOTAL = NSPR_TILE + NSPR_HERO + NSPR_ENEMY + NSPR_VEH + NSPR_BOSS
};

#define TILE_SLOT(t, f)   ((t) * 2 + (f))
#define HERO_SLOT(c, p)   (NSPR_TILE + (c) * 5 + (p))
#define ENEMY_SLOT(id)    (NSPR_TILE + NSPR_HERO + (id))
#define VEH_SLOT(v, f)    (NSPR_TILE + NSPR_HERO + NSPR_ENEMY + ((v) - 1) * 2 + (f))
#define BOSS_SLOT(id)     (NSPR_TILE + NSPR_HERO + NSPR_ENEMY + NSPR_VEH + (id))

#endif /* FF1_SPRITE_LAYOUT_H */