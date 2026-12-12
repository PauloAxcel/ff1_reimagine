#ifndef FF1_CORE_WORLD_H
#define FF1_CORE_WORLD_H

/*
 * Overworld map + movement rules for ff1_reimagine (C99, no raylib).
 * Canonical 64x64 wrapping tilemap scaled 1:4 from the NES 256x256 world
 * (GAME_DESIGN_BIBLE.md Section 6). Terrain movement, vehicle gating,
 * random-encounter step counter, and overworld poison step damage live here.
 */

#include "game_types.h"

#define WORLD_W MAX_OVERWORLD_W   /* 64 */
#define WORLD_H MAX_OVERWORLD_H   /* 64 */

typedef uint8_t WorldMap[WORLD_H][WORLD_W];

/* Deterministically build the canonical overworld (landmarks + terrain). */
void world_init(WorldMap m);

/* Wrap a coordinate into [0, WORLD_W) / [0, WORLD_H). */
int  world_wrap_x(int x);
int  world_wrap_y(int y);

/* Wrapping tile lookup. */
TileType world_tile(const WorldMap m, int x, int y);

/* Movement rule (bible Section 6): may a unit riding `veh` with quest flags
 * `qf` enter destination tile `dest`? */
bool world_can_enter(TileType dest, VehicleType veh, uint32_t qf);

/* Whether a tile is a random-encounter zone (grass/forest/desert/marsh). */
bool world_encounter_zone(TileType t);

/* Advance the overworld encounter counter one step. Returns true when a
 * random encounter triggers (counter is reset). Deterministic under rng. */
bool world_advance_encounter(int *counter);

/* Overworld poison step damage: HP lost this step (min 1 while poisoned). */
int world_poison_step(const Hero *h);

#endif /* FF1_CORE_WORLD_H */