#ifndef FF1_CORE_DUNGEON_H
#define FF1_CORE_DUNGEON_H

/*
 * Story dungeons for ff1_reimagine (C99, no raylib).
 *
 * M6 scope (PLAN.md): every story dungeon from the Temple of Fiends to the
 * Sky Castle & Temple-of-Fiends-Revisited/Chaos, with locked Mystic-Key
 * doors, trapped boss chests, EXIT/WARP field magic, and the 4 Orb
 * pedestals. Each dungeon is a stack of procedurally-built floors
 * (DUNGEON_W x DUNGEON_H tiles): rooms joined by L-corridors, so every
 * floor is fully connected by construction.
 *
 * Persistence: only PartyState is saved (M8). Dungeon progress is derived
 * from quest flags on entry — chest items map to QFLAG_HAS_* flags, boss
 * kills map to clear flags — so no extra save state is required.
 */

#include "game_types.h"

#define DUNGEON_W 24
#define DUNGEON_H 20

/* Dungeon tile grid values (kept separate from town InteriorTile). */
typedef enum {
    DT_WALL = 0,
    DT_FLOOR,
    DT_DOOR,          /* unlocked door */
    DT_LOCKED_DOOR,   /* needs a quest flag (Mystic Key etc.) */
    DT_CHEST,         /* trapped chest: grants its key item */
    DT_BOSS,          /* stepping on it triggers the main boss fight */
    DT_BOSS2,         /* stepping on it triggers the second boss fight */
    DT_ORB,           /* orb pedestal (lit after the boss dies) */
    DT_STAIRS_UP,
    DT_STAIRS_DOWN,
    DT_EXIT           /* dungeon entrance: exit to the overworld */
} DungeonTile;

/* Visual theme of a dungeon (presentation layer only). */
typedef enum {
    DK_CAVE = 0,
    DK_TEMPLE,
    DK_VOLCANO,
    DK_TOWER,
    DK_CASTLE,
    DK_SHRINE
} DungeonKind;

typedef struct {
    const char *name;
    DungeonKind kind;
    int         floors;       /* number of floors (>= 1) */
    BossId      boss;         /* main boss (BOSS_NONE if none) */
    int         boss_floor;   /* floor index holding the main boss */
    BossId      boss2;        /* optional second boss (BOSS_NONE if none) */
    int         boss2_floor;  /* floor index holding the second boss */
    uint32_t    door_flag;    /* quest flag that opens the locked door (0=none) */
    ItemId      chest_item;   /* key item inside the chest (ITEM_NONE for none) */
    int         chest_floor;  /* floor holding the chest (-1 = none) */
    uint32_t    orb_flag;     /* QFLAG_ORB_* lit when the boss dies (0=none) */
    uint32_t    clear_flag;   /* quest flag set when the boss is defeated */
    uint8_t     pool_tier;    /* random-encounter tier inside (1..3) */
} DungeonDef;

/* Runtime state of one dungeon run. Rebuilt on every entry; never saved. */
typedef struct {
    int         def_id;
    int         floor;        /* current floor index */
    DungeonTile tiles[DUNGEON_H][DUNGEON_W];
    int         px, py;       /* party position */
    bool        chest_taken;
    bool        boss_alive;
    bool        boss2_alive;
    bool        door_open;
    bool        orb_lit;
    char        message[64];
    /* Stair positions for the CURRENT floor (valid per floor rules). */
    int         up_x, up_y;       /* stairs up  -> floor-1 (floor > 0 only) */
    int         down_x, down_y;   /* stairs down -> floor+1 (floor < last) */
} DungeonState;

/* Number of dungeons in the table. */
int  dungeon_count(void);

/* Lookup by overworld landmark coordinates; NULL if none. When both the
 * first and revisited Temple of Fiends share a landmark, `qf` selects the
 * revisited one once all four orbs are lit. */
const DungeonDef *dungeon_at(int wx, int wy, uint32_t qf);

/* Lookup by table index (0..dungeon_count()-1); NULL if out of range. */
const DungeonDef *dungeon_def(int id);

/* Enter dungeon `def_id` fresh: builds the current floor, places the party
 * on the entrance tile, and derives chest/door/boss/orb state from `ps`. */
void dungeon_enter(DungeonState *ds, int def_id, const PartyState *ps);

/* Move the party one tile. Returns true when the move happened.
 * Side effects: chest pickup (sets quest flag via `ps`), locked-door
 * messages, stairs travel, and boss triggers. When the move landed the
 * party on a live boss tile, `*boss_out` receives that BossId (main or
 * second boss) and the caller must start the fight. */
bool dungeon_move(DungeonState *ds, int dx, int dy, PartyState *ps,
                  BossId *boss_out);

/* Boss defeated: if the main boss was alive, sets the clear flag and
 * lights the orb; otherwise marks the second boss dead. Writes the
 * celebration message. Called by the main layer on BRES_VICTORY. */
void dungeon_boss_defeated(DungeonState *ds, PartyState *ps);

/* EXIT spell: warp out of the dungeon to the overworld. Returns true if
 * the spell was consumed meaningfully (party was inside a dungeon). */
bool dungeon_cast_exit(DungeonState *ds);

/* WARP spell: travel up one floor (to floor-1). Returns false if already
 * on floor 0. */
bool dungeon_cast_warp(DungeonState *ds);

/* Map a key ItemId (ITEM_LUTE..ITEM_CUBE) to its QFLAG_HAS_* bit, or 0. */
uint32_t item_key_flag(ItemId item);

#endif /* FF1_CORE_DUNGEON_H */