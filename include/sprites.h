#ifndef FF1_SPRITES_H
#define FF1_SPRITES_H

/*
 * M9: procedural NES pixel-art sprite & tile atlas (presentation layer).
 * sprites.c builds ONE crisp Texture2D atlas (TEXTURE_FILTER_POINT) from
 * static pixel buffers — no malloc — and exposes blit helpers. Raylib is
 * allowed here (presentation only; core_* modules stay pure C99).
 */

#include "game_types.h"

/* Build the atlas texture. Call once after InitWindow. Idempotent. */
void sprites_init(void);
void sprites_unload(void);
bool sprites_ready(void);

/* Current animation frame (0/1), ~4 Hz from wall-clock time. */
int sprites_anim_frame(void);

/* 16x16 overworld tile at (x, y). frame 0/1 selects the wave phase for
 * animated terrain (ocean / river); other tiles ignore it. */
void sprites_draw_tile(TileType t, int x, int y, int frame);

/* 16x16 hero sprite. cls: HeroClass (0..11).
 * pose: 0 = walk A, 1 = walk B, 2 = attack, 3 = cast, 4 = KO. */
void sprites_draw_hero(HeroClass cls, int x, int y, int pose);

/* 16x16 regular enemy sprite (2-frame idle bob via frame). id: EnemyId. */
void sprites_draw_enemy(EnemyId id, int x, int y, int frame);

/* Boss sprite: 32x32 for the 12 lesser bosses, 48x48 for BOSS_CHAOS.
 * id: BossId. frame 0/1 idle bob. */
void sprites_draw_boss(BossId id, int x, int y, int frame);

/* 16x16 vehicle sprite. v: VEHICLE_SHIP / VEHICLE_CANOE / VEHICLE_AIRSHIP.
 * frame 0/1 animates the airship propeller / ship wake. */
void sprites_draw_vehicle(VehicleType v, int x, int y, int frame);

#endif /* FF1_SPRITES_H */