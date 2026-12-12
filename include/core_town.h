#ifndef FF1_CORE_TOWN_H
#define FF1_CORE_TOWN_H

/*
 * Town interiors, shops, Inns, Clinics and NPC dialogue for ff1_reimagine
 * (C99, no raylib). Implements GAME_DESIGN_BIBLE.md Section 4 (towns,
 * services, shops) and PLAN.md M5.
 *
 * Design: every town/cave landmark in the overworld maps to a TownDef.
 * Entering a landmark spawns an InteriorState holding the 20x16 tilemap,
 * shop state, NPC list and dialogue state. All functions are deterministic
 * and allocate nothing (fixed-size statics).
 */

#include "game_types.h"

#define TOWN_INTERIOR_W    20
#define TOWN_INTERIOR_H    16
#define MAX_SHOP_SPOTS     8   /* max service counters per interior */
#define MAX_NPCS_PER_TOWN  6   /* max NPCs per interior */

/* Services available inside a town interior. */
typedef enum {
    SRV_NONE = 0,
    SRV_INN,     /* full HP + full spell charges + save; NO Dead revive */
    SRV_CLINIC,  /* revive Dead + cure status; NO charges */
    SRV_ITEM,    /* consumables shop */
    SRV_WEAPON,  /* weapon/armor/shield/helm/gloves shop */
    SRV_MAGIC    /* magic shop; level carried by ShopSpot.spell_level */
} ShopService;

/* Interior tile kinds (render maps these to NES tiles). */
typedef enum {
    TIT_FLOOR = 0,   /* walkable interior floor */
    TIT_WALL,        /* solid wall */
    TIT_DOOR,        /* entrance/exit (walkable) */
    TIT_INN,         /* service: Inn */
    TIT_CLINIC,      /* service: Clinic */
    TIT_SHOP,        /* service: shop counter (context decides which) */
    TIT_NPC,         /* non-walkable NPC tile */
    TIT_CHEST        /* walkable treasure spot (empty after taken) */
} InteriorTile;

/* NPC: position, gate, dialogue lines, optional shop association. */
typedef struct {
    int x, y;                  /* interior tile coords */
    int id;                    /* unique NPC id inside this interior */
    QuestFlags gate;           /* QFLAG_NONE = always present */
    const char *text;          /* line while gate flag NOT set */
    const char *text_gated;    /* line once gate quest flag set (NULL = use text) */
    int shop_at;               /* ShopSpot index this clerk staffs, -1 = none */
} Npc;

/* Which shop an interior service tile opens. */
typedef struct {
    int x, y;                  /* interior tile coords of the counter */
    ShopService service;
    int spell_level;           /* magic shops: spell level sold (1..8), else 0 */
} ShopSpot;

typedef struct {
    int count;
    ShopSpot spots[MAX_SHOP_SPOTS];
} ShopSet;

/* A town definition (static, raylib-free). */
typedef struct {
    int town_id;               /* index into TOWN_TABLE */
    TileType landmark;         /* overworld tile that triggers entry */
    int wx, wy;                /* world coords of the landmark */
    const char *name;
    int inn_price;             /* 0 = no Inn */
    int clinic_price;          /* 0 = no Clinic */
    const ShopSet *shops;      /* NULL when no shops */
    int npc_count;
    const Npc *npcs;
    bool underground;          /* cave/dungeon interior palette */
} TownDef;

/* Runtime interior state (owned by the app; engine never mallocs). */
typedef struct InteriorState {
    int town_id;               /* -1 = none */
    InteriorTile tiles[TOWN_INTERIOR_W][TOWN_INTERIOR_H];
    int px, py;                /* party position in interior tiles */
    int door_x, door_y;        /* exit tile */
    Npc npcs[MAX_NPCS_PER_TOWN];
    int npc_count;
    ShopSet shops;
    bool chest_taken;          /* one treasure chest per interior */
    /* dialogue */
    int npc_talk;              /* index of NPC currently talking, -1 none */
    bool dialogue_open;
    char dialogue_text[160];   /* current dialogue body */
    /* shop session */
    bool shop_active;          /* true while a shop UI is open */
    int shop_sel;              /* selected inventory index */
    int shop_mode;             /* 0 browse/buy, 1 sell mode */
    int shop_service;          /* ShopService of open shop */
    int shop_spell_level;      /* spell level sold by open magic shop */
    char message[80];          /* transient feedback ("Not enough gil" etc) */
} InteriorState;

/* ---- Town table ---- */

/* Number of town definitions. */
int town_count(void);

/* Definition lookup by index (pointer to static storage). */
const TownDef *town_def(int index);

/* Definition lookup by world position (NULL if no landmark there). */
const TownDef *town_at(int wx, int wy);

/* ---- Interior lifecycle ---- */

/* Build the interior for a town definition into `st` and place the party
 * one tile inside the door. Returns the door tile (x,y packed: x | y<<8). */
int interior_enter(InteriorState *st, const TownDef *def);

/* True when the party stands on the door tile. */
bool interior_at_door(const InteriorState *st);

/* Try to move the party one interior tile (dx, dy in {-1,0,1}).
 * Returns true if the step happened. Blocked by walls/NPCs/service tiles. */
bool interior_move(InteriorState *st, int dx, int dy);

/* Talk to the NPC at (x, y) with quest flags `qf`.
 * Returns true when something happened (dialogue opened, or a clerk's
 * shop was opened). False when no NPC is there or the NPC is gated off. */
bool interior_talk(InteriorState *st, const PartyState *ps, int x, int y);

/* Advance/clear dialogue: returns true while a dialogue is open. */
bool interior_dialogue_open(const InteriorState *st);
void interior_dialogue_close(InteriorState *st);

/* ---- Inn / Clinic (bible Section 4) ---- */

/* Inn: full HP + full spell charges. Does NOT revive Dead.
 * Returns true when the service was performed (charges gil).
 * NOTE: the app layer persists the save after a true return. */
bool town_do_inn(PartyState *ps, int price);

/* Clinic: revive Dead heroes and cure status ailments. Does NOT refill
 * spell charges. Returns true when performed. */
bool town_do_clinic(PartyState *ps, int price);

/* ---- Shops ---- */

/* True when hero `h` may learn spell `spell_id` in its class (school match
 * against the derived base/promo school + class level cap). */
bool spell_class_ok(const Hero *h, int spell_id);

/* Open a shop at the given service. Resets selection. */
void shop_open(InteriorState *st, ShopService service, int spell_level);
void shop_close(InteriorState *st);

/* Number of purchase offers visible for the open shop. */
int shop_offer_count(const InteriorState *st);

/* Price of offer `i` in the open shop (0 = invalid). */
int shop_offer_price(const InteriorState *st, int i);

/* Name of offer `i` in the open shop (NULL = invalid). */
const char *shop_offer_name(const InteriorState *st, int i);

/* Buy offer `i` for the party. Gear items are stocked into the party's
 * first hero that can use them; magic is learned by the first eligible
 * hero. Returns true when bought. */
bool shop_buy(InteriorState *st, PartyState *ps, int i);

/* Sell one unit of party consumable `item` (ITEM_HEAL_POTION..ITEM_HOUSE).
 * Returns true when sold (party item removed, gil added at half price). */
bool shop_sell(InteriorState *st, PartyState *ps, int item);

#endif /* FF1_CORE_TOWN_H */