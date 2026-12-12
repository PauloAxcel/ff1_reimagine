#ifndef FF1_GAME_TYPES_H
#define FF1_GAME_TYPES_H

/*
 * Single unified types header for ff1_reimagine (C99).
 * RULE: NEVER #include "raylib.h" in this file or any core_*.h / core_*.c!
 */

#include <stdbool.h>
#include <stdint.h>

#define NES_WIDTH          256
#define NES_HEIGHT         240
#define NES_SCALE          4
#define TILE_SIZE          16

#define PARTY_SIZE         4
#define MAX_SPELL_LEVELS   8
#define MAX_SPELLS_PER_LV  3
#define MAX_SPELL_CHARGES  9
#define MAX_ENEMIES_BATTLE 9
#define MAX_INVENTORY      64
#define MAX_CHESTS         64
#define MAX_OVERWORLD_W    64
#define MAX_OVERWORLD_H    64

typedef enum {
    SCREEN_TITLE = 0,
    SCREEN_PARTY_CREATE,
    SCREEN_OVERWORLD,
    SCREEN_MAP_INTERIOR,
    SCREEN_BATTLE,
    SCREEN_PARTY_MENU,
    SCREEN_SHOP,
    SCREEN_DIALOGUE,
    SCREEN_GAME_OVER,
    SCREEN_ENDING,
    SCREEN_DUNGEON,       /* M6: story-dungeon exploration */
    SCREEN_FIELD_SPELLS,  /* M6: field magic menu (EXIT/WARP + white magic) */
    SCREEN_ORB            /* M6: orb-lighting cutscene */
} ScreenState;

typedef enum {
    CLASS_FIGHTER = 0,
    CLASS_THIEF,
    CLASS_BLACK_BELT,
    CLASS_RED_MAGE,
    CLASS_WHITE_MAGE,
    CLASS_BLACK_MAGE,
    CLASS_KNIGHT,
    CLASS_NINJA,
    CLASS_MASTER,
    CLASS_RED_WIZARD,
    CLASS_WHITE_WIZARD,
    CLASS_BLACK_WIZARD,
    CLASS_COUNT
} HeroClass;

typedef enum {
    STATUS_NONE   = 0,
    STATUS_POISON = (1u << 0),
    STATUS_DARK   = (1u << 1),
    STATUS_SLEEP  = (1u << 2),
    STATUS_MUTE   = (1u << 3),
    STATUS_STUN   = (1u << 4),
    STATUS_CONF   = (1u << 5),
    STATUS_STONE  = (1u << 6),
    STATUS_DEAD   = (1u << 7),
    STATUS_SLOW   = (1u << 8),  /* battle-only debuff: halves hits */
    STATUS_FAST   = (1u << 9)   /* battle-only buff: doubles hits */
} StatusFlags;

typedef enum {
    ELEM_NONE   = 0,
    ELEM_FIRE   = (1u << 0),
    ELEM_ICE    = (1u << 1),
    ELEM_LIT    = (1u << 2),
    ELEM_EARTH  = (1u << 3),
    ELEM_POISON = (1u << 4),
    ELEM_DEATH  = (1u << 5),
    ELEM_STATUS = (1u << 6),
    ELEM_TIME   = (1u << 7),
    ELEM_DIA    = (1u << 8)
} ElementFlags;

/* Spell catalog IDs (55 core spells: 28 White + 27 Black). */
typedef enum {
    SPELL_NONE = -1,
    /* --- White Magic (24) --- */
    SPELL_CURE = 0,   /* Lv1 heal 16-32          */
    SPELL_HARM,       /* Lv1 20-80 vs undead     */
    SPELL_RUSE,       /* Lv1 +80 EVA self        */
    SPELL_FOG,        /* Lv1 +8 ABS ally         */
    SPELL_LAMP,       /* Lv2 cure DARK           */
    SPELL_MUTE,       /* Lv2 inflict MUTE        */
    SPELL_ALIT,       /* Lv2 resist lightning    */
    SPELL_INVS,       /* Lv2 +40 EVA ally        */
    SPELL_CUR2,       /* Lv3 heal 33-66          */
    SPELL_HRM2,       /* Lv3 40-160 vs undead    */
    SPELL_AFIR,       /* Lv3 resist fire         */
    SPELL_HEAL,       /* Lv3 party heal 12-24    */
    SPELL_PURE,       /* Lv4 cure POISON         */
    SPELL_AICE,       /* Lv4 resist ice          */
    SPELL_AMUT,       /* Lv4 cure MUTE           */
    SPELL_CUR3,       /* Lv5 heal 66-132         */
    SPELL_LIFE,       /* Lv5 revive at 1 HP      */
    SPELL_HEL2,       /* Lv5 party heal 24-48    */
    SPELL_SOFT,       /* Lv6 cure STONE          */
    SPELL_EXIT,       /* Lv6 warp out of dungeon */
    SPELL_FOG2,       /* Lv6 party +12 ABS       */
    SPELL_INV2,       /* Lv6 party +40 EVA       */
    SPELL_CUR4,       /* Lv7 full HP + cure      */
    SPELL_HEL3,       /* Lv7 party heal 48-96    */
    SPELL_ARUB,       /* Lv7 resist death        */
    SPELL_LIF2,       /* Lv8 revive at full HP   */
    SPELL_FADE,       /* Lv8 80-320 non-elem     */
    SPELL_WALL,       /* Lv8 resist all          */
    /* --- Black Magic (27) --- */
    SPELL_FIRE,       /* Lv1 fire 10-40          */
    SPELL_LIT,        /* Lv1 lightning 10-40     */
    SPELL_SLEP,       /* Lv1 inflict SLEEP       */
    SPELL_ICE,        /* Lv2 ice 20-80           */
    SPELL_DARK,       /* Lv2 inflict DARK        */
    SPELL_TMPR,       /* Lv2 +14 damage rating   */
    SPELL_SLOW,       /* Lv2 halve enemy hits    */
    SPELL_FIR2,       /* Lv3 fire 30-120 all     */
    SPELL_LIT2,       /* Lv3 lightning 30-120    */
    SPELL_HOLD,       /* Lv3 inflict STUN        */
    SPELL_FAST,       /* Lv4 double ally hits    */
    SPELL_ICE2,       /* Lv4 ice 40-160 all      */
    SPELL_CONF,       /* Lv4 inflict CONF        */
    SPELL_FIR3,       /* Lv5 fire 50-200 all     */
    SPELL_BANE,       /* Lv5 poison instant KO   */
    SPELL_WARP,       /* Lv5 warp back 1 floor   */
    SPELL_LIT3,       /* Lv6 lightning 60-240    */
    SPELL_QAKE,       /* Lv6 earth instant KO    */
    SPELL_RUB,        /* Lv6 death instant KO    */
    SPELL_STUN,       /* Lv6 auto-STUN HP<=300   */
    SPELL_ICE3,       /* Lv7 ice 70-280 all      */
    SPELL_BRAK,       /* Lv7 petrify             */
    SPELL_SABR,       /* Lv7 +16D/+10H self      */
    SPELL_NUKE,       /* Lv8 100-400 non-elem    */
    SPELL_STOP,       /* Lv8 paralyze all        */
    SPELL_ZAP,        /* Lv8 time instant KO     */
    SPELL_XXXX,       /* Lv8 auto-KO HP<=300     */
    SPELL_COUNT = 55  /* 28 White (0-27) + 27 Black (28-54) */
} SpellId;

typedef enum {
    SCHOOL_NONE = 0,
    SCHOOL_WHITE,
    SCHOOL_BLACK
} SpellSchool;

typedef enum {
    ITEM_NONE = -1,
    /* Weapons (id 0..16) */
    ITEM_WOODEN_STAFF = 0,
    ITEM_SMALL_KNIFE,
    ITEM_RAPIER,
    ITEM_WOODEN_NUNCHUCK,
    ITEM_SCIMTAR,
    ITEM_SHORT_SWORD,
    ITEM_IRON_HAMMER,
    ITEM_SILVER_KNIFE,
    ITEM_SILVER_SWORD,
    ITEM_SILVER_AXE,
    ITEM_FLAME_SWORD,
    ITEM_ICE_SWORD,
    ITEM_SUN_SWORD,
    ITEM_KATANA,
    ITEM_DEFENSE,
    ITEM_EXCALIBUR,
    ITEM_MASAMUNE,
    /* Body armor (17..29) */
    ITEM_CLOTH,
    ITEM_WOODEN_ARMOR,
    ITEM_CHAIN_ARMOR,
    ITEM_IRON_ARMOR,
    ITEM_SILVER_ARMOR,
    ITEM_COPPER_BRACELET,
    ITEM_SILVER_BRACELET,
    ITEM_GOLD_BRACELET,
    ITEM_OPAL_BRACELET,
    ITEM_FLAME_ARMOR,
    ITEM_ICE_ARMOR,
    ITEM_OPAL_ARMOR,
    ITEM_DRAGON_ARMOR,
    /* Shields (30..34) */
    ITEM_WOODEN_SHIELD,
    ITEM_IRON_SHIELD,
    ITEM_SILVER_SHIELD,
    ITEM_OPAL_SHIELD,
    ITEM_AEGIS,
    /* Helms (35..38) */
    ITEM_CAP,
    ITEM_IRON_HELM,
    ITEM_OPAL_HELM,
    ITEM_RIBBON,
    /* Hands (39..40) */
    ITEM_GLOVES,
    ITEM_PRO_RING,
    /* Consumables (41..46) */
    ITEM_HEAL_POTION,
    ITEM_PURE_DROP,
    ITEM_SOFT,
    ITEM_TENT,
    ITEM_CABIN,
    ITEM_HOUSE,
    /* Key items (47..62) */
    ITEM_LUTE = 47,
    ITEM_CROWN,
    ITEM_CRYSTAL,
    ITEM_HERB,
    ITEM_MYSTIC_KEY,
    ITEM_TNT,
    ITEM_RUBY,
    ITEM_ROD,
    ITEM_FLOATER,
    ITEM_RAT_TAIL,
    ITEM_BOTTLE,
    ITEM_OXYALE,
    ITEM_SLAB,
    ITEM_CHIME,
    ITEM_CUBE,
    ITEM_KEY_COUNT = 62  /* IDs 0..61: 17 wpn + 13 arm + 5 shld + 4 helm + 2 hnd + 6 cons + 15 key */
} ItemId;

typedef enum {
    KIND_NONE = 0,
    KIND_WEAPON,
    KIND_ARMOR,
    KIND_SHIELD,
    KIND_HELM,
    KIND_GLOVES,
    KIND_CONSUMABLE,
    KIND_KEY
} ItemKind;

typedef enum {
    ENEMY_NONE = -1,
    /* Tier 1 (Coneria/Pravoka/Elfland/Temple/Marsh) */
    ENEMY_IMP = 0,
    ENEMY_WOLF,
    ENEMY_BONE,
    ENEMY_PIRATE,
    ENEMY_CREEP,
    ENEMY_MAD_PONY,
    /* Tier 2 (Ocean/Elfland/Earth/Marsh/Volcano) */
    ENEMY_SAHAG,
    ENEMY_SHARK,
    ENEMY_OGRE,
    ENEMY_SHADOW,
    ENEMY_GHOUL,
    ENEMY_WIZARD,
    ENEMY_EARTH,
    ENEMY_FIRE,
    ENEMY_RED_GIANT,
    /* Tier 3 (Ice/Sky/Ordeal/Mirage) */
    ENEMY_SORCERER,
    ENEMY_FROST_DRAGON,
    ENEMY_BLUE_DRAGON,
    ENEMY_GAS_DRAGON,
    ENEMY_WAR_MECH,
    ENEMY_COUNT = 20
} EnemyId;

typedef enum {
    BOSS_NONE = -1,
    BOSS_GARLAND = 0,
    BOSS_ASTOS,
    BOSS_VAMPIRE,
    BOSS_LICH_1,
    BOSS_KARY_1,
    BOSS_KRAKEN_1,
    BOSS_TIAMAT_1,
    BOSS_LICH_2,
    BOSS_KARY_2,
    BOSS_KRAKEN_2,
    BOSS_TIAMAT_2,
    BOSS_CHAOS,
    BOSS_EYE,      /* 13th boss: Ice Cave B2 (quest step 17) */
    BOSS_COUNT = 13
} BossId;

typedef enum {
    VEHICLE_FOOT = 0,
    VEHICLE_SHIP,
    VEHICLE_CANOE,
    VEHICLE_AIRSHIP
} VehicleType;

typedef enum {
    TILE_OCEAN = 0,
    TILE_RIVER,
    TILE_GRASS,
    TILE_FOREST,
    TILE_DESERT,
    TILE_MARSH,
    TILE_MOUNTAIN,
    TILE_BRIDGE,
    TILE_CANAL_BLOCKED,
    TILE_TOWN,
    TILE_CASTLE,
    TILE_CAVE,
    TILE_VOLCANO,
    TILE_TOWER
} TileType;

typedef enum {
    QFLAG_NONE             = 0,
    QFLAG_SARA_RESCUED     = (1u << 0),
    QFLAG_BRIDGE_BUILT     = (1u << 1),
    QFLAG_HAS_LUTE         = (1u << 2),
    QFLAG_HAS_SHIP         = (1u << 3),
    QFLAG_HAS_CROWN        = (1u << 4),
    QFLAG_ASTOS_DEFEATED   = (1u << 5),
    QFLAG_HAS_CRYSTAL      = (1u << 6),
    QFLAG_HAS_HERB         = (1u << 7),
    QFLAG_HAS_MYSTIC_KEY   = (1u << 8),
    QFLAG_HAS_TNT          = (1u << 9),
    QFLAG_CANAL_OPEN       = (1u << 10),
    QFLAG_VAMPIRE_DEFEATED = (1u << 11),
    QFLAG_HAS_RUBY         = (1u << 12),
    QFLAG_TITAN_FED        = (1u << 13),
    QFLAG_HAS_ROD          = (1u << 14),
    QFLAG_ORB_EARTH        = (1u << 15),
    QFLAG_HAS_CANOE        = (1u << 16),
    QFLAG_ORB_FIRE         = (1u << 17),
    QFLAG_HAS_FLOATER      = (1u << 18),
    QFLAG_HAS_AIRSHIP      = (1u << 19),
    QFLAG_HAS_RAT_TAIL     = (1u << 20),
    QFLAG_CLASS_CHANGED    = (1u << 21),
    QFLAG_HAS_BOTTLE       = (1u << 22),
    QFLAG_HAS_OXYALE       = (1u << 23),
    QFLAG_HAS_SLAB         = (1u << 24),
    QFLAG_ORB_WATER        = (1u << 25),
    QFLAG_LEFEINISH        = (1u << 26),
    QFLAG_HAS_CHIME        = (1u << 27),
    QFLAG_HAS_CUBE         = (1u << 28),
    QFLAG_ORB_WIND         = (1u << 29),
    QFLAG_GAME_CLEAR       = (1u << 30)
} QuestFlags;

/* Battle-only temporary buffs (cleared by battle_clear_battle_statuses).
 * FAST/SLOW live in Hero.status as STATUS_FAST/STATUS_SLOW bits. */
typedef struct {
    int      dmg_bonus;   /* TMPR / SABR: added to damage rating */
    int      hit_bonus;   /* SABR: added to HIT */
    int      eva_bonus;   /* RUSE / INVS / INV2: added to EVA */
    int      abs_bonus;   /* FOG / FOG2: added to ABS */
    uint16_t resist;      /* ALIT/AFIR/AICE/ARUB/WALL: resisted elements */
} HeroBattleBuffs;

typedef struct {
    char      name[16];
    HeroClass hero_class;
    int       level;
    int       exp;
    int       hp;
    int       max_hp;
    int       str;
    int       agi;
    int       intel;
    int       vit;
    int       luck;
    int       base_hit;
    int       base_mdef;
    uint32_t  status;
    int       weapon_id;   /* -1 = unarmed */
    int       armor_id;    /* -1 = unarmored */
    int       shield_id;   /* -1 = none */
    int       helm_id;     /* -1 = none */
    int       gloves_id;   /* -1 = none */
    int       spell_slots[MAX_SPELL_LEVELS];
    int       spell_slots_max[MAX_SPELL_LEVELS];
    int       spells_known[MAX_SPELL_LEVELS][MAX_SPELLS_PER_LV]; /* -1 = empty */
    HeroBattleBuffs buffs; /* battle-only buffs (zeroed after battle) */
} Hero;

typedef struct {
    Hero        heroes[PARTY_SIZE];
    int         gil;
    int         consumables[8]; /* HEAL, PURE, SOFT, TENT, CABIN, HOUSE */
    uint32_t    quest_flags;
    bool        chests_opened[MAX_CHESTS];
    int         world_x;
    int         world_y;
    VehicleType vehicle;
    int         ship_x, ship_y;
    int         airship_x, airship_y;
    double      playtime_sec;
} PartyState;

/* ---- Battle engine types (M3) ---- */

typedef enum {
    BACT_NONE = 0,   /* no command: hero auto-attacks */
    BACT_ATTACK,
    BACT_MAGIC,
    BACT_ITEM,
    BACT_RUN
} BattleAction;

typedef enum {
    BRES_ONGOING = 0,
    BRES_VICTORY,
    BRES_DEFEAT,
    BRES_FLED
} BattleResult;

/* M11: per-round event feed. battle_round() appends one event per meaningful
 * action so the renderer can drive juice (damage numbers, element flashes,
 * lunges, shake). Pure data; no raylib. Unit ids: 0..3 heroes, 4+ enemies. */
typedef enum {
    BEV_NONE  = 0,
    BEV_HIT,      /* physical strike landed (amount = damage) */
    BEV_MISS,     /* swing whiffed */
    BEV_SPELL,    /* spell cast (element set; amount = damage if any) */
    BEV_ITEM,     /* consumable used on a hero */
    BEV_FLEE      /* party escaped */
} BattleEventKind;

#define BATTLE_EVENT_MAX 64

typedef struct {
    int kind;      /* BattleEventKind */
    int actor;     /* unit id (-1 = environment, e.g. poison tick) */
    int target;    /* unit id (-1 = whole side) */
    int amount;    /* damage dealt (BEV_HIT/BEV_SPELL) */
    int element;   /* ElementFlags (weapon or spell element) */
    int status;    /* StatusFlags inflicted (0 when none) */
} BattleEvent;

/* One enemy (regular or boss) inside a battle. */
typedef struct {
    bool        is_boss;
    int         enemy_id;      /* EnemyId (ENEMY_NONE when boss-only) */
    int         boss_id;       /* BossId  (BOSS_NONE when regular)   */
    int         hp, max_hp;
    int         str;           /* attack power */
    int         hits;          /* swings per attack */
    int         agi;           /* turn order + hit rating */
    int         vit;           /* enemy DEF (absorb value) */
    int         mdef;          /* magic defense */
    int         luck;
    uint32_t    status;        /* StatusFlags */
    uint32_t    status_imm;    /* StatusFlags immune to infliction */
    uint16_t    element_res;
    uint16_t    element_weak;
    int         exp, gil;
    int         drop_id;       /* ItemId or ITEM_NONE */
    int         drop_chance;   /* percent */
    int         spell_ids[10]; /* boss spell rotation (SpellIds) */
    int         spell_count;
    int         spell_next;    /* rotation index */
    bool        alive;
} BattleEnemy;

/* One hero's queued command for the current round. */
typedef struct {
    int          hero_idx;     /* 0..3 */
    BattleAction action;
    int          target;       /* enemy idx (attack) or hero idx (magic/item) */
    int          spell;        /* SpellId when action == BACT_MAGIC */
    int          item;         /* ItemId when action == BACT_ITEM */
} HeroCommand;

/* Full battle state machine. Unit ids: 0..3 = heroes, 4..(4+enemies) = enemies. */
typedef struct {
    int          phase;        /* 0 = awaiting commands, 1 = round running, 2 = done */
    BattleEnemy  enemies[MAX_ENEMIES_BATTLE];
    int          enemy_count;
    bool         unrunnable;   /* boss battles: flee always fails */
    int          round;
    int          turn_order[PARTY_SIZE + MAX_ENEMIES_BATTLE];
    int          turn_count;
    int          turn_idx;
    HeroCommand  cmds[PARTY_SIZE];
    BattleResult result;
    int          total_exp;    /* victory rewards (already banked) */
    int          total_gil;
    int          levelups[PARTY_SIZE];
    /* M11 juice feed: events produced by the round just resolved. */
    BattleEvent  events[BATTLE_EVENT_MAX];
    int          event_count;
} BattleState;

typedef struct {
    ScreenState screen;
    PartyState  party;
    bool        muted;
    bool        show_debug;
} GameState;

/* Deterministic PRNG (src/core_rng.c) */
void     rng_seed(uint32_t seed);
uint32_t rng_u32(void);
int      rng_range(int min_val, int max_val);

#endif /* FF1_GAME_TYPES_H */
