#include "core_dungeon.h"
#include "core_data.h"
#include <stdio.h>
#include <string.h>

/* ============================================================================
 * M6 — story dungeons. Each dungeon is a stack of floors built by a small
 * deterministic room-and-corridor generator (seeded per dungeon+floor, so
 * layouts never disturb the global encounter RNG). Every floor is connected
 * by construction: rooms form a chain joined by L-corridors.
 * ==========================================================================*/

/* ---- local deterministic PRNG (xorshift32, isolated from global rng) ---- */
static uint32_t dseed_state;
static void dseed(uint32_t s) { dseed_state = s ? s : 0x9E3779B9u; }
static uint32_t dnext(void) {
    uint32_t x = dseed_state;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    dseed_state = x;
    return x;
}
static int dpick(int lo, int hi) {           /* inclusive */
    return lo + (int)(dnext() % (uint32_t)(hi - lo + 1));
}

/* ---- key item -> quest flag mapping (ITEM_LUTE..ITEM_CUBE) ---- */
uint32_t item_key_flag(ItemId item) {
    switch (item) {
    case ITEM_LUTE:       return QFLAG_HAS_LUTE;
    case ITEM_CROWN:      return QFLAG_HAS_CROWN;
    case ITEM_CRYSTAL:    return QFLAG_HAS_CRYSTAL;
    case ITEM_HERB:       return QFLAG_HAS_HERB;
    case ITEM_MYSTIC_KEY: return QFLAG_HAS_MYSTIC_KEY;
    case ITEM_TNT:        return QFLAG_HAS_TNT;
    case ITEM_RUBY:       return QFLAG_HAS_RUBY;
    case ITEM_ROD:        return QFLAG_HAS_ROD;
    case ITEM_FLOATER:    return QFLAG_HAS_FLOATER;
    case ITEM_RAT_TAIL:   return QFLAG_HAS_RAT_TAIL;
    case ITEM_BOTTLE:     return QFLAG_HAS_BOTTLE;
    case ITEM_OXYALE:     return QFLAG_HAS_OXYALE;
    case ITEM_SLAB:       return QFLAG_HAS_SLAB;
    case ITEM_CHIME:      return QFLAG_HAS_CHIME;
    case ITEM_CUBE:       return QFLAG_HAS_CUBE;
    default:              return 0;
    }
}

/* ---- the 12 story dungeons (PLAN.md M6 list, bible Section 5 steps) ----
 * Field order: name, kind, floors, boss, boss_floor, boss2, boss2_floor,
 * door_flag, chest_item, chest_floor, orb_flag, clear_flag, pool_tier. */
static const DungeonDef DUNGEON_TABLE[] = {
    /* 0  Temple of Fiends — Garland (B3) */
    { "TEMPLE OF FIENDS", DK_TEMPLE, 3, BOSS_GARLAND, 2, BOSS_NONE, -1, 0,
      ITEM_NONE, -1, 0, QFLAG_SARA_RESCUED, 1 },
    /* 1  Marsh Cave — Crown chest on B3 (Wizards: scripted fight, M7) */
    { "MARSH CAVE", DK_CAVE, 3, BOSS_NONE, -1, BOSS_NONE, -1, 0,
      ITEM_CROWN, 2, 0, 0, 2 },
    /* 2  Northwest Castle — Astos (B3) */
    { "NORTHWEST CASTLE", DK_CASTLE, 3, BOSS_ASTOS, 2, BOSS_NONE, -1, 0,
      ITEM_NONE, -1, 0, QFLAG_ASTOS_DEFEATED, 2 },
    /* 3  Earth Cave — Vampire + Ruby chest (B3); Rod door -> Lich (B5),
     *    Earth Orb (bible steps 12 & 14) */
    { "EARTH CAVE", DK_CAVE, 5, BOSS_LICH_1, 4, BOSS_VAMPIRE, 2,
      QFLAG_HAS_ROD, ITEM_RUBY, 2, QFLAG_ORB_EARTH, QFLAG_ORB_EARTH, 2 },
    /* 4  Titan's Tunnel — passage toward Sarda's Cave (M7) */
    { "TITAN'S TUNNEL", DK_CAVE, 2, BOSS_NONE, -1, BOSS_NONE, -1, 0,
      ITEM_NONE, -1, 0, 0, 2 },
    /* 5  Gurgu Volcano — Kary (B5), Fire Orb */
    { "GURGU VOLCANO", DK_VOLCANO, 5, BOSS_KARY_1, 4, BOSS_NONE, -1, 0,
      ITEM_NONE, -1, QFLAG_ORB_FIRE, QFLAG_ORB_FIRE, 3 },
    /* 6  Ice Cave — Eye (B2), Floater chest (B2) */
    { "ICE CAVE", DK_CAVE, 2, BOSS_EYE, 1, BOSS_NONE, -1, 0,
      ITEM_FLOATER, 1, 0, 0, 3 },
    /* 7  Citadel of Trials — Rat's Tail (B3) */
    { "CITADEL OF TRIALS", DK_TOWER, 4, BOSS_NONE, -1, BOSS_NONE, -1, 0,
      ITEM_RAT_TAIL, 2, 0, 0, 3 },
    /* 8  Sea Shrine — Rosetta Slab chest (B3); Kraken (B4), Water Orb */
    { "SEA SHRINE", DK_SHRINE, 4, BOSS_KRAKEN_1, 3, BOSS_NONE, -1, 0,
      ITEM_SLAB, 2, QFLAG_ORB_WATER, QFLAG_ORB_WATER, 3 },
    /* 9  Waterfall Cavern — Warp Cube (B2; Robot dialogue: M7) */
    { "WATERFALL CAVERN", DK_CAVE, 3, BOSS_NONE, -1, BOSS_NONE, -1, 0,
      ITEM_CUBE, 1, 0, 0, 3 },
    /* 10 Mirage Tower — Tiamat (B6), Wind Orb */
    { "MIRAGE TOWER", DK_TOWER, 6, BOSS_TIAMAT_1, 5, BOSS_NONE, -1, 0,
      ITEM_NONE, -1, QFLAG_ORB_WIND, QFLAG_ORB_WIND, 3 },
    /* 11 Temple of Fiends Revisited — Chaos (B5); four fiend rematches
     *    are scripted fights in M7 */
    { "TEMPLE OF FIENDS II", DK_TEMPLE, 5, BOSS_CHAOS, 4, BOSS_NONE, -1, 0,
      ITEM_NONE, -1, 0, QFLAG_GAME_CLEAR, 3 },
};
#define DUNGEON_COUNT ((int)(sizeof(DUNGEON_TABLE) / sizeof(DUNGEON_TABLE[0])))

int dungeon_count(void) { return DUNGEON_COUNT; }

const DungeonDef *dungeon_def(int id) {
    if (id < 0 || id >= DUNGEON_COUNT) return NULL;
    return &DUNGEON_TABLE[id];
}

/* Landmark coordinates for every story dungeon (bible Section 6 grid). */
static const struct { int wx, wy; int id; } DUNGEON_SPOTS[] = {
    { 32, 30,  0 },  /* Temple of Fiends */
    { 25, 59,  1 },  /* Marsh Cave */
    { 26, 49,  2 },  /* Northwest Castle (one tile south of the castle town;
                      * (26,48) is occupied by the North Castle town entry) */
    { 16, 46,  3 },  /* Earth Cave */
    { 11, 43,  4 },  /* Titan's Tunnel */
    { 47, 51,  5 },  /* Gurgu Volcano */
    { 49, 46,  6 },  /* Ice Cave */
    { 32, 11,  7 },  /* Citadel of Trials */
    { 13, 15,  8 },  /* Sea Shrine (beside Onrac) */
    { 12,  6,  9 },  /* Waterfall Cavern */
    { 48, 14, 10 },  /* Mirage Tower */
    { 32, 30, 11 },  /* Temple of Fiends Revisited (same landmark) */
};
#define SPOT_COUNT ((int)(sizeof(DUNGEON_SPOTS) / sizeof(DUNGEON_SPOTS[0])))

const DungeonDef *dungeon_at(int wx, int wy, uint32_t qf) {
    const uint32_t ALL_ORBS = QFLAG_ORB_EARTH | QFLAG_ORB_FIRE |
                              QFLAG_ORB_WATER | QFLAG_ORB_WIND;
    int found = -1;
    for (int i = 0; i < SPOT_COUNT; i++) {
        if (DUNGEON_SPOTS[i].wx != wx || DUNGEON_SPOTS[i].wy != wy) continue;
        int id = DUNGEON_SPOTS[i].id;
        /* The revisited Temple replaces the first Temple once all four
         * orbs are lit (checked even when the first Temple matches first). */
        if (id == 11 && (qf & ALL_ORBS) == ALL_ORBS)
            return &DUNGEON_TABLE[11];
        if (found < 0) found = id;
    }
    return found >= 0 ? &DUNGEON_TABLE[found] : NULL;
}

/* ---- floor generator -----------------------------------------------------
 * Four fixed 8x6 rooms at (1,1),(13,1),(1,11),(13,11); a seeded chain order
 * joins them with L-corridors (horizontal-then-vertical), so every floor is
 * connected by construction. The entrance/exit tile is fixed at (11,18) and
 * always linked to the chain head. Stairs, chest, bosses and the locked door
 * occupy distinct rooms; the chest may share the main-boss room at an offset
 * position that no corridor ever crosses.
 * -------------------------------------------------------------------------*/

static const int ROOM_X[4] = { 1, 13, 1, 13 };
static const int ROOM_Y[4] = { 1, 1, 11, 11 };

static void carve_rect(DungeonTile t[DUNGEON_H][DUNGEON_W],
                       int x, int y, int w, int h, DungeonTile v) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            if (i >= 0 && i < DUNGEON_W && j >= 0 && j < DUNGEON_H)
                t[j][i] = v;
}

static void carve_line(DungeonTile t[DUNGEON_H][DUNGEON_W],
                       int x0, int y0, int x1, int y1, DungeonTile v) {
    int x = x0, y = y0;
    t[y][x] = v;
    while (x != x1) { x += (x1 > x) ? 1 : -1; t[y][x] = v; }
    while (y != y1) { y += (y1 > y) ? 1 : -1; t[y][x] = v; }
}

static void room_center(int r, int *cx, int *cy) {
    *cx = ROOM_X[r] + 3;
    *cy = ROOM_Y[r] + 2;
}

static bool inside_room(int x, int y) {
    for (int r = 0; r < 4; r++)
        if (x >= ROOM_X[r] && x < ROOM_X[r] + 8 &&
            y >= ROOM_Y[r] && y < ROOM_Y[r] + 6)
            return true;
    return false;
}

/* Claim the first free room in the chain order (rooms[order[1..3]]),
 * marking it used; returns its room index. */
static int claim_room(bool used[4], const int order[4]) {
    for (int i = 1; i < 4; i++)
        if (!used[order[i]]) { used[order[i]] = true; return order[i]; }
    used[order[3]] = true;   /* pathological: overlap allowed */
    return order[3];
}

/* Build one floor. `ds` must already carry def_id/floor/chest_taken/
 * door_open/orb_lit/boss state as derived by dungeon_enter. */
static void build_floor(DungeonState *ds, const DungeonDef *dd, int floor) {
    DungeonTile (*tiles)[DUNGEON_W] = ds->tiles;
    uint32_t seed = (uint32_t)(ds->def_id + 1) * 2654435761u
                  + (uint32_t)(floor + 1) * 97u + 12345u;
    dseed(seed);

    /* walls everywhere, then four rooms */
    for (int y = 0; y < DUNGEON_H; y++)
        for (int x = 0; x < DUNGEON_W; x++)
            tiles[y][x] = DT_WALL;
    for (int r = 0; r < 4; r++)
        carve_rect(tiles, ROOM_X[r], ROOM_Y[r], 8, 6, DT_FLOOR);

    /* seeded chain order of the four rooms */
    int order[4] = { 0, 1, 2, 3 };
    for (int i = 3; i > 0; i--) {
        int j = dpick(0, i);
        int tmp = order[i]; order[i] = order[j]; order[j] = tmp;
    }

    /* L-corridors between consecutive chain rooms */
    for (int i = 0; i < 3; i++) {
        int ax, ay, bx, by;
        room_center(order[i], &ax, &ay);
        room_center(order[i + 1], &bx, &by);
        carve_line(tiles, ax, ay, bx, by, DT_FLOOR);
    }

    /* entrance corridor: fixed exit tile (11,18) to the chain head */
    int hx, hy;
    room_center(order[0], &hx, &hy);
    carve_line(tiles, 11, 18, hx, hy, DT_FLOOR);
    tiles[18][11] = DT_EXIT;

    /* feature placement on distinct rooms; the chain head stays reserved
     * for the entrance link so the exit is never sealed behind a feature. */
    bool used[4] = { false, false, false, false };
    used[order[0]] = true;

    ds->up_x = ds->up_y = ds->down_x = ds->down_y = -1;

    /* main boss first, so the chest fallback can hide inside its room */
    if (dd->boss != BOSS_NONE && floor == dd->boss_floor && ds->boss_alive) {
        int r = claim_room(used, order);
        int cx, cy; room_center(r, &cx, &cy);
        tiles[cy][cx] = DT_BOSS;
    }
    if (dd->boss2 != BOSS_NONE && floor == dd->boss2_floor && ds->boss2_alive) {
        int r = claim_room(used, order);
        int cx, cy; room_center(r, &cx, &cy);
        tiles[cy][cx] = DT_BOSS2;
    }
    if (floor > 0) {
        int r = claim_room(used, order);
        int cx, cy; room_center(r, &cx, &cy);
        ds->up_x = cx; ds->up_y = cy;
        tiles[cy][cx] = DT_STAIRS_UP;
    }
    if (floor < dd->floors - 1) {
        int r = claim_room(used, order);
        int cx, cy; room_center(r, &cx, &cy);
        ds->down_x = cx; ds->down_y = cy;
        tiles[cy][cx] = DT_STAIRS_DOWN;
    }

    /* chest: own room when free, else an offset inside a boss room (the
     * point (cx-2, cy+2) sits inside the room and no L-corridor ever
     * crosses it, since corridors stop at room centers). */
    if (dd->chest_item != ITEM_NONE && floor == dd->chest_floor &&
        !ds->chest_taken) {
        int r = -1;
        for (int i = 1; i < 4; i++)
            if (!used[order[i]]) { r = order[i]; break; }
        if (r >= 0) {
            used[r] = true;
            int cx, cy; room_center(r, &cx, &cy);
            tiles[cy][cx] = DT_CHEST;
        } else {
            /* fall back: offset inside a room that holds a boss tile */
            int br = -1;
            for (int i = 1; i < 4 && br < 0; i++) {
                int rr = order[i];
                int cx, cy; room_center(rr, &cx, &cy);
                if (tiles[cy][cx] == DT_BOSS || tiles[cy][cx] == DT_BOSS2)
                    br = rr;
            }
            if (br < 0) br = order[1];
            int cx, cy; room_center(br, &cx, &cy);
            tiles[cy + 2][cx - 2] = DT_CHEST;
        }
    }
#undef CLAIM_ROOM

    /* locked door: every corridor tile orthogonally adjacent to the main
     * boss room, when the door flag is set and the door is not open. When
     * open, those tiles remain plain floor. */
    if (dd->door_flag != 0 && !ds->door_open &&
        dd->boss != BOSS_NONE && floor == dd->boss_floor) {
        /* find the boss room index: the room whose center holds DT_BOSS */
        for (int r = 0; r < 4; r++) {
            int cx, cy; room_center(r, &cx, &cy);
            if (tiles[cy][cx] != DT_BOSS) continue;
            /* lock adjacent corridor tiles (outside all rooms).
             * Perimeter of an 8x6 room = 8 + 8 + 6 + 6 = 28 edge slots:
             * [0,8) top, [8,16) bottom, [16,22) left, [22,28) right. */
            for (int e = 0; e < 28; e++) {
                int ex, ey;
                if (e < 8) { ex = ROOM_X[r] + e; ey = ROOM_Y[r] - 1; }
                else if (e < 16) { ex = ROOM_X[r] + (e - 8); ey = ROOM_Y[r] + 6; }
                else if (e < 16 + 6) { ex = ROOM_X[r] - 1; ey = ROOM_Y[r] + (e - 16); }
                else { ex = ROOM_X[r] + 8; ey = ROOM_Y[r] + (e - 22); }
                if (tiles[ey][ex] == DT_FLOOR && !inside_room(ex, ey))
                    tiles[ey][ex] = DT_LOCKED_DOOR;
            }
            break;
        }
    }
}

/* ============================================================================
 * M6 engine section 2 — entry, movement, boss resolution, warp spells.
 * ==========================================================================*/

void dungeon_enter(DungeonState *ds, int def_id, const PartyState *ps) {
    const DungeonDef *dd = dungeon_def(def_id);
    memset(ds, 0, sizeof(*ds));
    ds->def_id = def_id;
    ds->floor = 0;
    if (!dd) {
        ds->px = 11; ds->py = 18;
        snprintf(ds->message, sizeof(ds->message), "A DARK PLACE...");
        return;
    }

    /* Derive all runtime state from quest flags (never saved separately). */
    uint32_t qf = ps->quest_flags;
    ds->chest_taken = (dd->chest_item != ITEM_NONE) &&
                      (qf & item_key_flag(dd->chest_item)) != 0;
    ds->door_open = (dd->door_flag != 0) && (qf & dd->door_flag) != 0;
    ds->orb_lit = (dd->orb_flag != 0) && (qf & dd->orb_flag) != 0;
    ds->boss_alive = (dd->boss != BOSS_NONE) &&
                     (dd->clear_flag == 0 || (qf & dd->clear_flag) == 0);
    ds->boss2_alive = (dd->boss2 != BOSS_NONE);

    build_floor(ds, dd, 0);

    /* Party starts on the entrance tile. */
    ds->px = 11; ds->py = 18;
    snprintf(ds->message, sizeof(ds->message), "YOU ENTER %s.", dd->name);
}

bool dungeon_move(DungeonState *ds, int dx, int dy, PartyState *ps,
                  BossId *boss_out) {
    const DungeonDef *dd = dungeon_def(ds->def_id);
    if (!dd) return false;
    if (boss_out) *boss_out = BOSS_NONE;

    int nx = ds->px + dx, ny = ds->py + dy;
    if (nx < 0 || nx >= DUNGEON_W || ny < 0 || ny >= DUNGEON_H) return false;
    DungeonTile t = ds->tiles[ny][nx];

    if (t == DT_WALL) return false;
    if (t == DT_LOCKED_DOOR) {
        snprintf(ds->message, sizeof(ds->message),
                 "THE DOOR IS MAGICALLY LOCKED.");
        return false;
    }

    ds->px = nx; ds->py = ny;

    if (t == DT_CHEST) {
        ds->chest_taken = true;
        uint32_t kf = item_key_flag(dd->chest_item);
        if (kf != 0) ps->quest_flags |= kf;
        snprintf(ds->message, sizeof(ds->message), "YOU OPENED A CHEST!");
        return true;
    }
    /* Boss triggers only while the boss is alive; a defeated boss leaves
     * its tile as walkable floor (no re-trigger on revisit). */
    if (t == DT_BOSS) {
        if (ds->boss_alive && boss_out) *boss_out = dd->boss;
        return true;
    }
    if (t == DT_BOSS2) {
        if (ds->boss2_alive && boss_out) *boss_out = dd->boss2;
        return true;
    }

    if (t == DT_STAIRS_DOWN && ds->floor < dd->floors - 1) {
        ds->floor++;
        build_floor(ds, dd, ds->floor);
        ds->px = ds->up_x; ds->py = ds->up_y;   /* appear on the up-stairs */
        if (ds->px < 0) { ds->px = 11; ds->py = 18; }
        return true;
    }
    if (t == DT_STAIRS_UP && ds->floor > 0) {
        ds->floor--;
        build_floor(ds, dd, ds->floor);
        ds->px = ds->down_x; ds->py = ds->down_y; /* appear on down-stairs */
        if (ds->px < 0) { ds->px = 11; ds->py = 18; }
        return true;
    }
    return true; /* plain floor / door / exit tile */
}

void dungeon_boss_defeated(DungeonState *ds, PartyState *ps) {
    const DungeonDef *dd = dungeon_def(ds->def_id);
    if (!dd) return;

    if (ds->boss_alive) {
        ds->boss_alive = false;
        if (dd->orb_flag != 0) {
            ds->orb_lit = true;
            ps->quest_flags |= dd->orb_flag;
        }
        if (dd->clear_flag != 0) ps->quest_flags |= dd->clear_flag;
        const BossDef *bd = data_get_boss(dd->boss);
        snprintf(ds->message, sizeof(ds->message), "%s IS DEFEATED!",
                 bd ? bd->name : "THE GUARDIAN");
        if (dd->orb_flag != 0)
            snprintf(ds->message, sizeof(ds->message),
                     "AN ORB GLOWS WITH LIGHT!");
    } else if (ds->boss2_alive) {
        ds->boss2_alive = false;
        const BossDef *bd = data_get_boss(dd->boss2);
        snprintf(ds->message, sizeof(ds->message), "%s IS DEFEATED!",
                 bd ? bd->name : "THE GUARDIAN");
    }
}

bool dungeon_cast_exit(DungeonState *ds) {
    /* The party's overworld position is untouched; the caller switches
     * back to field mode. */
    if (ds->def_id < 0) return false;
    snprintf(ds->message, sizeof(ds->message), "YOU LEAVE THE DUNGEON.");
    return true;
}

bool dungeon_cast_warp(DungeonState *ds) {
    const DungeonDef *dd = dungeon_def(ds->def_id);
    if (!dd || ds->floor <= 0) return false;
    ds->floor--;
    build_floor(ds, dd, ds->floor);
    /* Appear on the down-stairs of the higher floor. */
    if (ds->down_x >= 0) { ds->px = ds->down_x; ds->py = ds->down_y; }
    else { ds->px = 11; ds->py = 18; }
    snprintf(ds->message, sizeof(ds->message), "A WARP SURROUNDS YOU!");
    return true;
}