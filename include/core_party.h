#ifndef FF1_CORE_PARTY_H
#define FF1_CORE_PARTY_H

/*
 * Party management for ff1_reimagine (C99, no raylib).
 * Derived stats, equipment, consumables, field magic, EXP/leveling, promotion.
 */

#include "game_types.h"
#include "core_data.h"

/* Derived combat stats computed from Hero + equipment (bible Section 2.1). */
typedef struct {
    int dmg;       /* D — damage rating per swing */
    int hit;       /* HIT — accuracy rating (0..255) */
    int abs;       /* ABS — absorb value */
    int eva;       /* EVA — evade rating (0..255) */
    int hits;      /* base number of swings before FAST/SLOW */
    int crit;      /* crit rate (0..255) */
} DerivedStats;

/* Initialize a 4-hero party with default Light Warriors. */
void party_init(PartyState *ps);

/* Compute derived stats for a hero (bible Section 2.1). */
void party_derive(const Hero *h, DerivedStats *out);

/* Equip gear into a slot. Returns true if equip succeeded. */
bool party_equip(Hero *h, int slot, ItemId item_id);

/* Use a consumable on a target hero. Returns true if used. */
bool party_use_item(PartyState *ps, ItemId item, int target);

/* Cast a field White Magic spell. Returns true if cast succeeded. */
bool party_cast_field(PartyState *ps, SpellId spell, int target);

/* Award EXP to the party (split among living heroes, 0 for DEAD/STONE). */
void party_gain_exp(PartyState *ps, int total_exp);

/* Check and apply level-ups for a hero. Returns number of levels gained. */
int  party_check_level_up(Hero *h);

/* Change a hero's class (Bahamut promotion). Preserves level/exp. */
void party_class_change(Hero *h, HeroClass new_cls);

/* EXP needed to reach (level + 1) from current level. */
int  party_exp_to_next(int level);

#endif /* FF1_CORE_PARTY_H */