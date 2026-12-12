#ifndef FF1_CORE_DATA_H
#define FF1_CORE_DATA_H

/*
 * Static data tables for ff1_reimagine (C99, no raylib).
 * All tables are const arrays exposed via accessor functions.
 * ID enums (SpellId, ItemId, EnemyId, BossId, ItemKind, SpellSchool)
 * live in game_types.h so every core module shares one vocabulary.
 */

#include "game_types.h"

/* ---- Class definition (6 starters + 6 promotions) ---- */
typedef struct {
    HeroClass id;
    HeroClass promoted;          /* CLASS_COUNT when no promotion */
    int       start_hp;
    uint8_t   str, agi, intel, vit, luck;
    uint8_t   hit_base, hit_per_lv;
    uint8_t   mdef_base, mdef_per_lv;
    /* Promotion spell access: school + max level + max charges per level.
     * school == SCHOOL_NONE means no spells. */
    SpellSchool promo_school;
    uint8_t   promo_max_lv;
    uint8_t   promo_max_charges;
    /* Base-class spell access (starters only; promoted classes use promo_*). */
    SpellSchool base_school;
    uint8_t   base_max_lv;
    uint8_t   base_max_charges;
} ClassDef;

/* ---- Spell data ---- */
typedef struct {
    SpellId    id;
    const char *name;
    SpellSchool school;      /* SCHOOL_WHITE or SCHOOL_BLACK */
    uint8_t    level;        /* 1..8 */
    uint16_t   base_price;   /* shop price in gil */
    uint8_t    power;        /* base power used by combat formulas */
    uint8_t    accuracy;     /* spell accuracy bonus (0 = auto-hit) */
    uint8_t    effect;       /* StatusFlags applied (0 = none) */
    uint16_t   element;      /* ElementFlags of the damage type */
    uint8_t    effect2;      /* secondary magnitude (e.g. SABR +10 hit) */
    bool       heals;        /* restores HP instead of dealing damage */
    bool       party;        /* affects whole party instead of one target */
    bool       field_only;   /* castable outside battle only */
    bool       cures_status; /* clears non-KO status effects */
} SpellDef;

/* ---- Item data ---- */
typedef struct {
    ItemId   id;
    const char *name;
    ItemKind kind;
    uint16_t price;          /* shop price in gil (0 = not sold / chest) */
    uint8_t  attack_power;   /* weapon: added to D */
    uint8_t  attack_hit;     /* weapon: added to HIT */
    uint8_t  attack_crit;    /* weapon: crit rate bonus */
    uint8_t  abs;            /* armor/shield/helm/gloves: absorb value */
    uint8_t  evade_pen;      /* armor: penalty subtracted from EVA */
    uint16_t element_res;    /* ElementFlags resisted by this gear */
    uint8_t  heal_hp;        /* consumable: HP restored */
    uint8_t  heal_mp;        /* consumable: charges restored */
    bool     cures_status;   /* consumable: cures all status effects */
    bool     full_restore;   /* consumable: full HP + charges */
    bool     save;           /* consumable: saves the party */
} ItemDef;

/* ---- Enemy data ---- */
typedef struct {
    EnemyId  id;
    const char *name;
    uint16_t hp;
    uint8_t  str;            /* attack power */
    uint8_t  hits;           /* attacks per swing */
    uint8_t  agi;
    uint8_t  intel;
    uint8_t  vit;            /* DEF */
    uint8_t  luck;
    uint16_t exp;
    uint16_t gil;
    uint16_t element_res;    /* ElementFlags resisted */
    uint16_t element_weak;   /* ElementFlags weak to */
    uint8_t  status_imm;     /* StatusFlags immune */
    ItemId   drop_id;        /* ITEM_NONE = no drop */
    uint8_t  drop_chance;    /* percent */
} EnemyDef;

/* ---- Boss data ---- */
typedef struct {
    BossId   id;
    const char *name;
    uint16_t hp;
    uint8_t  str;            /* attack power */
    uint8_t  hits;           /* attacks per swing */
    uint8_t  vit;            /* DEF */
    uint8_t  mdef;
    uint16_t exp;
    uint16_t gil;
    uint16_t element_res;    /* ElementFlags resisted */
    uint16_t element_weak;   /* ElementFlags weak to */
    uint8_t  status_imm;     /* StatusFlags immune */
    uint8_t  spell_ids[10];  /* SpellIds cast (unused slots = 0) */
    uint8_t  spell_count;
} BossDef;

/* ---- Table sizes ---- */
#define DATA_CLASS_COUNT   12
#define DATA_SPELL_COUNT   55
#define DATA_ITEM_COUNT    62
#define DATA_ENEMY_COUNT   20
#define DATA_BOSS_COUNT    13

/* ---- Accessor functions ---- */
const ClassDef *data_get_class(HeroClass cls);
const SpellDef *data_get_spell(SpellId id);
const ItemDef  *data_get_item(ItemId id);
const EnemyDef *data_get_enemy(EnemyId id);
const BossDef  *data_get_boss(BossId id);

#endif /* FF1_CORE_DATA_H */