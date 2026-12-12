#include "core_world.h"

/* =====================================================================
 * Overworld movement + encounter rules (GAME_DESIGN_BIBLE.md Section 6).
 * Pure C99: no raylib. Map is a deterministic 64x64 wrapping tilemap.
 * ===================================================================== */

int world_wrap_x(int x) {
    int w = ((x % WORLD_W) + WORLD_W) % WORLD_W;
    return w;
}

int world_wrap_y(int y) {
    int h = ((y % WORLD_H) + WORLD_H) % WORLD_H;
    return h;
}

TileType world_tile(const WorldMap m, int x, int y) {
    return (TileType)m[world_wrap_y(y)][world_wrap_x(x)];
}

bool world_can_enter(TileType dest, VehicleType veh, uint32_t qf) {
    bool canal_open = (qf & QFLAG_CANAL_OPEN) != 0;
    switch (dest) {
    case TILE_OCEAN:
        return veh == VEHICLE_SHIP || veh == VEHICLE_AIRSHIP;
    case TILE_RIVER:
        return veh == VEHICLE_CANOE || veh == VEHICLE_AIRSHIP;
    case TILE_CANAL_BLOCKED:
        return canal_open || veh == VEHICLE_AIRSHIP;
    case TILE_MOUNTAIN:
        return veh == VEHICLE_AIRSHIP; /* only the airship crosses peaks */
    default:
        /* GRASS, FOREST, DESERT, MARSH, BRIDGE, TOWN, CASTLE, CAVE,
         * VOLCANO, TOWER: walkable on foot; ship/canoe dock here;
         * airship flies over. Any vehicle can occupy land tiles. */
        return true;
    }
}

bool world_encounter_zone(TileType t) {
    return t == TILE_GRASS || t == TILE_FOREST ||
           t == TILE_DESERT || t == TILE_MARSH;
}

bool world_advance_encounter(int *counter) {
    (*counter)++;
    /* NES-style randomized horizon: a random encounter triggers once the
     * step counter passes a horizon in [8, 32]. One rng draw per step so
     * the sequence is fully deterministic for a given seed. */
    int horizon = 8 + (int)(rng_u32() % 25);
    if (*counter >= horizon) {
        *counter = 0;
        return true;
    }
    return false;
}

int world_poison_step(const Hero *h) {
    if (!(h->status & STATUS_POISON)) return 0;
    int dmg = h->max_hp / 20;
    return dmg > 0 ? dmg : 1; /* min 1 HP per poisoned step (bible line 65) */
}

/* ---- Map construction ---- */

static void stamp_disc(WorldMap m, int cx, int cy, int r, TileType t) {
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            if (dx * dx + dy * dy > r * r) continue;
            int x = world_wrap_x(cx + dx);
            int y = world_wrap_y(cy + dy);
            m[y][x] = (uint8_t)t;
        }
    }
}

static void stamp_rect(WorldMap m, int x0, int y0, int x1, int y1, TileType t) {
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            m[world_wrap_y(y)][world_wrap_x(x)] = (uint8_t)t;
}

void world_init(WorldMap m) {
    /* Base: everything ocean. */
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++)
            m[y][x] = TILE_OCEAN;

    /* Main central continent (Aldi Sea ring region): a broad landmass. */
    stamp_disc(m, 32, 42, 26, TILE_GRASS);
    stamp_disc(m, 20, 42, 14, TILE_GRASS);
    stamp_disc(m, 46, 40, 14, TILE_GRASS);
    stamp_rect(m, 12, 34, 52, 50, TILE_GRASS);

    /* Northern airship continents. */
    stamp_disc(m, 22, 14, 12, TILE_GRASS);
    stamp_disc(m, 48, 12, 12, TILE_GRASS);
    stamp_disc(m, 56, 22, 8,  TILE_GRASS);
    stamp_rect(m, 12, 10, 34, 18, TILE_GRASS);
    stamp_rect(m, 42, 8,  56, 16, TILE_GRASS);

    /* Biome variety: desert (Ryukahn), marsh, forests, mountains. */
    stamp_disc(m, 53, 59, 5, TILE_DESERT);
    stamp_disc(m, 25, 57, 5, TILE_MARSH);
    stamp_disc(m, 34, 52, 4, TILE_FOREST);
    stamp_disc(m, 16, 44, 4, TILE_FOREST);
    stamp_rect(m, 28, 28, 36, 32, TILE_MOUNTAIN); /* peaks north of Coneria */
    stamp_disc(m, 47, 51, 3, TILE_VOLCANO);

    /* Rivers (crossable only by canoe/airship). */
    for (int y = 30; y <= 48; y++) m[world_wrap_y(y)][38] = TILE_RIVER;
    for (int x = 20; x <= 30; x++) m[41][world_wrap_x(x)] = TILE_RIVER;

    /* Bridge over the Coneria river + canal gate near Dwarf Cave. */
    m[37][38] = TILE_BRIDGE;
    m[41][26] = TILE_CANAL_BLOCKED;

    /* Landmarks (bible Section 6 coordinates, 64x64 space). */
    struct { int x, y; TileType t; } landmarks[] = {
        { 38, 40, TILE_TOWN },   /* Coneria */
        { 38, 38, TILE_CASTLE }, /* Coneria Castle */
        { 52, 37, TILE_TOWN },   /* Pravoka */
        { 34, 55, TILE_TOWN },   /* Elfland */
        { 26, 48, TILE_CASTLE }, /* NW Castle town (Astos) */
        { 26, 49, TILE_CAVE   }, /* NW Castle dungeon entrance (M6) */
        { 20, 40, TILE_TOWN },   /* Melmond */
        { 55, 54, TILE_TOWN },   /* Crescent Lake */
        { 15, 14, TILE_TOWN },   /* Onrac */
        { 25, 14, TILE_TOWN },   /* Cardia Islands */
        { 55,  7, TILE_TOWN },   /* Gaia */
        { 59, 24, TILE_TOWN },   /* Lefein */
        {  7, 12, TILE_TOWN },   /* Oasis Caravan */
        { 32, 30, TILE_CAVE },   /* Temple of Fiends */
        { 42, 29, TILE_CAVE },   /* Matoya */
        { 25, 59, TILE_CAVE },   /* Marsh Cave */
        { 27, 41, TILE_CAVE },   /* Dwarf Cave (beside the canal gate) */
        { 16, 46, TILE_CAVE },   /* Earth Cave */
        { 11, 43, TILE_CAVE },   /* Titan's Tunnel */
        {  8, 46, TILE_CAVE },   /* Sarda's Cave */
        { 49, 46, TILE_CAVE },   /* Ice Cave */
        { 32, 11, TILE_TOWER },  /* Citadel of Trials */
        { 48, 14, TILE_TOWER },  /* Mirage Tower */
        { 13, 15, TILE_CAVE },   /* Sea Shrine (beside Onrac) */
        { 12,  6, TILE_CAVE },   /* Waterfall Cavern */
    };
    int n = (int)(sizeof(landmarks) / sizeof(landmarks[0]));
    for (int i = 0; i < n; i++) {
        m[world_wrap_y(landmarks[i].y)][world_wrap_x(landmarks[i].x)] =
            (uint8_t)landmarks[i].t;
    }
}