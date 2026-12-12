#include "core_party.h"
#include <string.h>

/* ---- Class helpers ---- */
static bool is_black_belt_or_master(HeroClass c) {
    return c == CLASS_BLACK_BELT || c == CLASS_MASTER;
}
static bool is_black_magic_user(HeroClass c) {
    return c == CLASS_BLACK_MAGE || c == CLASS_BLACK_WIZARD;
}
static bool is_unarmed_black_belt(const Hero *h) {
    return is_black_belt_or_master(h->hero_class) && h->weapon_id == ITEM_NONE;
}
static int clamp_i(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

/* ---- EXP curve (bible Section 2.5) ---- */
int party_exp_to_next(int level) {
    if (level <= 0)  return 0;
    if (level == 1)  return 40;
    if (level <= 28) return 39 * level * level;
    return 32800; /* L = 29..49 flat */
}

/* ---- Party initialization ---- */
void party_init(PartyState *ps) {
    memset(ps, 0, sizeof(*ps));
    ps->gil = 300; /* starting gil per FF1 */
    ps->world_x = 32;
    ps->world_y = 46;
    ps->vehicle = VEHICLE_FOOT;

    static const HeroClass defaults[PARTY_SIZE] = {
        CLASS_FIGHTER, CLASS_THIEF, CLASS_WHITE_MAGE, CLASS_BLACK_MAGE
    };
    static const char *names[PARTY_SIZE] = {
        "WARRIOR", "THIEF", "WHITE MAGE", "BLACK MAGE"
    };

    for (int i = 0; i < PARTY_SIZE; i++) {
        Hero *h = &ps->heroes[i];
        const ClassDef *cd = data_get_class(defaults[i]);
        memset(h, 0, sizeof(*h));
        strncpy(h->name, names[i], sizeof(h->name) - 1);
        h->hero_class = defaults[i];
        h->level = 1;
        h->exp   = 0;
        h->hp    = cd->start_hp;
        h->max_hp = cd->start_hp;
        h->str   = cd->str;
        h->agi   = cd->agi;
        h->intel = cd->intel;
        h->vit   = cd->vit;
        h->luck  = cd->luck;
        h->base_hit  = cd->hit_base;
        h->base_mdef = cd->mdef_base;
        h->status = STATUS_NONE;
        h->weapon_id = ITEM_NONE;
        h->armor_id  = ITEM_NONE;
        h->shield_id = ITEM_NONE;
        h->helm_id   = ITEM_NONE;
        h->gloves_id = ITEM_NONE;

        /* Initialize Vancian slots: mages get their level-1 spell. */
        for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++) {
            h->spell_slots[lv]     = 0;
            h->spell_slots_max[lv] = 0;
            for (int s = 0; s < MAX_SPELLS_PER_LV; s++)
                h->spells_known[lv][s] = SPELL_NONE;
        }
        if (cd->base_school == SCHOOL_WHITE) {
            h->spell_slots[0]     = 1;
            h->spell_slots_max[0] = 1;
            h->spells_known[0][0] = SPELL_CURE;
        } else if (cd->base_school == SCHOOL_BLACK) {
            h->spell_slots[0]     = 1;
            h->spell_slots_max[0] = 1;
            h->spells_known[0][0] = SPELL_FIRE;
        }
    }
}

/* ---- Derived stats (bible Section 2.1) ---- */
void party_derive(const Hero *h, DerivedStats *out) {
    int weapon_dmg = 0, weapon_hit = 0, weapon_crit = 0;
    if (h->weapon_id != ITEM_NONE) {
        const ItemDef *w = data_get_item(h->weapon_id);
        weapon_dmg  = w->attack_power;
        weapon_hit  = w->attack_hit;
        weapon_crit = w->attack_crit;
    }

    /* D — damage rating */
    if (is_unarmed_black_belt(h)) {
        out->dmg = h->level * 2;
    } else if (is_black_magic_user(h->hero_class) ||
               (is_black_belt_or_master(h->hero_class) && h->weapon_id != ITEM_NONE)) {
        out->dmg = (h->str / 2) + 1 + weapon_dmg;
    } else {
        out->dmg = (h->str / 2) + weapon_dmg;
    }

    /* HIT — clamp(base_hit + weapon_hit, 0, 255). base_hit is the hero's
     * stored rating (set at init, grown on level-up / class change). */
    out->hit = clamp_i(h->base_hit + weapon_hit, 0, 255);

    /* ABS — sum of gear absorb, or level for unarmored BB/Master or level > armor_abs */
    int armor_abs = 0;
    if (h->armor_id != ITEM_NONE)
        armor_abs = data_get_item(h->armor_id)->abs;
    int abs_sum = armor_abs;
    if (h->shield_id != ITEM_NONE) abs_sum += data_get_item(h->shield_id)->abs;
    if (h->helm_id   != ITEM_NONE) abs_sum += data_get_item(h->helm_id)->abs;
    if (h->gloves_id != ITEM_NONE) abs_sum += data_get_item(h->gloves_id)->abs;

    if (is_unarmed_black_belt(h) || h->level > armor_abs) {
        out->abs = h->level;
    } else {
        out->abs = abs_sum;
    }

    /* EVA — clamp(48 + AGI - sum(armor_evade_penalty), 0, 255) */
    int evade_pen = 0;
    if (h->armor_id != ITEM_NONE)  evade_pen += data_get_item(h->armor_id)->evade_pen;
    if (h->shield_id != ITEM_NONE) evade_pen += data_get_item(h->shield_id)->evade_pen;
    if (h->helm_id   != ITEM_NONE) evade_pen += data_get_item(h->helm_id)->evade_pen;
    if (h->gloves_id != ITEM_NONE) evade_pen += data_get_item(h->gloves_id)->evade_pen;
    out->eva = clamp_i(48 + h->agi - evade_pen, 0, 255);

    /* Hits — 1 + HIT/32, doubled for unarmed BB/Master */
    out->hits = 1 + (out->hit / 32);
    if (is_unarmed_black_belt(h))
        out->hits *= 2;

    /* Crit — level*2 for unarmed BB/Master; weapon crit otherwise */
    if (is_unarmed_black_belt(h)) {
        out->crit = h->level * 2;
    } else {
        out->crit = weapon_crit;
    }
}

/* ---- Equipment ---- */
bool party_equip(Hero *h, int slot, ItemId item_id) {
    /* slot: 0=weapon, 1=armor, 2=shield, 3=helm, 4=gloves */
    if (slot < 0 || slot > 4) return false;
    if (item_id != ITEM_NONE && item_id >= ITEM_KEY_COUNT) return false;

    int *slot_ptr = NULL;
    ItemKind expected = KIND_NONE;
    switch (slot) {
        case 0: slot_ptr = &h->weapon_id; expected = KIND_WEAPON;     break;
        case 1: slot_ptr = &h->armor_id;  expected = KIND_ARMOR;      break;
        case 2: slot_ptr = &h->shield_id; expected = KIND_SHIELD;     break;
        case 3: slot_ptr = &h->helm_id;   expected = KIND_HELM;       break;
        case 4: slot_ptr = &h->gloves_id; expected = KIND_GLOVES;     break;
    }

    if (item_id == ITEM_NONE) {
        *slot_ptr = ITEM_NONE;
        return true;
    }

    const ItemDef *it = data_get_item(item_id);
    if (it == NULL || it->kind != expected) return false;

    *slot_ptr = (int)item_id;
    return true;
}

/* ---- Consumables ---- */
bool party_use_item(PartyState *ps, ItemId item, int target) {
    if (item < ITEM_HEAL_POTION || item > ITEM_HOUSE) return false;
    if (target < 0 || target >= PARTY_SIZE) return false;

    const ItemDef *it = data_get_item(item);
    Hero *h = &ps->heroes[target];

    /* Check if hero is alive (except HOUSE which works on dead too) */
    if (h->status & (STATUS_DEAD | STATUS_STONE)) {
        if (item != ITEM_HOUSE) return false;
    }

    if (it->heal_hp > 0) {
        int heal = it->heal_hp;
        h->hp = clamp_i(h->hp + heal, 0, h->max_hp);
    }
    if (it->heal_mp > 0) {
        /* Restore spell charges (not used by standard consumables) */
    }
    if (it->cures_status) {
        h->status &= ~(STATUS_POISON | STATUS_DARK | STATUS_SLEEP |
                       STATUS_MUTE | STATUS_STUN | STATUS_CONF |
                       STATUS_STONE);
    }
    if (it->full_restore) {
        h->hp = h->max_hp;
        for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++)
            h->spell_slots[lv] = h->spell_slots_max[lv];
        h->status &= ~(STATUS_POISON | STATUS_DARK | STATUS_SLEEP |
                       STATUS_MUTE | STATUS_STUN | STATUS_CONF |
                       STATUS_STONE | STATUS_DEAD);
    }
    if (it->save) {
        /* Save flag handled by caller (M8 save system) */
    }

    /* Decrement consumable count */
    int idx = (int)item - (int)ITEM_HEAL_POTION;
    if (idx >= 0 && idx < 8) {
        if (ps->consumables[idx] > 0)
            ps->consumables[idx]--;
    }
    return true;
}

/* ---- Field magic: white support + dungeon warps (EXIT/WARP) ---- */
bool party_cast_field(PartyState *ps, SpellId spell, int target) {
    if (target < 0 || target >= PARTY_SIZE) return false;
    const SpellDef *sd = data_get_spell(spell);
    if (sd == NULL) return false;
    if (sd->school != SCHOOL_WHITE && spell != SPELL_EXIT &&
        spell != SPELL_WARP)
        return false;

    /* Find a hero who knows this spell and has charges */
    Hero *caster = NULL;
    int lv_idx = (int)sd->level - 1;
    for (int i = 0; i < PARTY_SIZE; i++) {
        Hero *h = &ps->heroes[i];
        if (h->status & (STATUS_DEAD | STATUS_STONE | STATUS_MUTE)) continue;
        for (int s = 0; s < MAX_SPELLS_PER_LV; s++) {
            if (h->spells_known[lv_idx][s] == (int)spell &&
                h->spell_slots[lv_idx] > 0) {
                caster = h;
                break;
            }
        }
        if (caster) break;
    }
    if (!caster) return false;

    /* Consume a charge */
    caster->spell_slots[lv_idx]--;

    Hero *h = &ps->heroes[target];

    /* Apply spell effect */
    if (sd->heals) {
        int heal = sd->power; /* base power as heal amount */
        if (sd->party) {
            for (int i = 0; i < PARTY_SIZE; i++) {
                Hero *t = &ps->heroes[i];
                if (!(t->status & (STATUS_DEAD | STATUS_STONE)))
                    t->hp = clamp_i(t->hp + heal, 0, t->max_hp);
            }
        } else {
            h->hp = clamp_i(h->hp + heal, 0, h->max_hp);
        }
    }

    /* Cure status effects */
    if (sd->cures_status) {
        uint32_t cure_mask = 0;
        if (spell == SPELL_PURE)  cure_mask = STATUS_POISON;
        if (spell == SPELL_LAMP)  cure_mask = STATUS_DARK;
        if (spell == SPELL_AMUT)  cure_mask = STATUS_MUTE;
        if (spell == SPELL_SOFT)  cure_mask = STATUS_STONE;
        if (spell == SPELL_CUR4)  cure_mask = STATUS_POISON | STATUS_DARK |
                                        STATUS_SLEEP | STATUS_MUTE |
                                        STATUS_STUN | STATUS_CONF | STATUS_STONE;
        h->status &= ~cure_mask;
    }

    /* LIFE — revive dead hero at 1 HP */
    if (spell == SPELL_LIFE) {
        if (h->status & STATUS_DEAD) {
            h->status &= ~STATUS_DEAD;
            h->hp = 1;
        }
    }

    return true;
}

/* ---- EXP award (bible Section 2.5) ---- */
void party_gain_exp(PartyState *ps, int total_exp) {
    /* Count living heroes (not DEAD or STONE) */
    int living = 0;
    for (int i = 0; i < PARTY_SIZE; i++) {
        const Hero *h = &ps->heroes[i];
        if (!(h->status & (STATUS_DEAD | STATUS_STONE)))
            living++;
    }
    if (living == 0) return;

    /* Award the split; level-up application is a separate concern
     * (party_check_level_up), called by the combat engine after victory. */
    int exp_each = total_exp / living;
    for (int i = 0; i < PARTY_SIZE; i++) {
        Hero *h = &ps->heroes[i];
        if (h->status & (STATUS_DEAD | STATUS_STONE)) continue;
        h->exp += exp_each;
    }
}

/* ---- Level-up (bible Section 2.5) ---- */
int party_check_level_up(Hero *h) {
    int levels_gained = 0;
    const ClassDef *cd = data_get_class(h->hero_class);

    while (h->level < 50) {
        int needed = party_exp_to_next(h->level);
        if (h->exp < needed) break;

        h->exp -= needed;
        h->level++;
        levels_gained++;

        /* HP gain: (VIT / 4) + 1 + milestone bonus every 2-3 levels */
        int hp_gain = (h->vit / 4) + 1;
        if (h->level % 3 == 0) hp_gain += 20; /* strong-HP milestone */
        else if (h->level % 2 == 0) hp_gain += 15;
        h->max_hp += hp_gain;
        h->hp = h->max_hp; /* full heal on level up */

        /* Keep base hit/mdef in sync with the class growth curve */
        h->base_hit  = cd->hit_base + (int)cd->hit_per_lv * (h->level - 1);
        h->base_mdef = cd->mdef_base + (int)cd->mdef_per_lv * (h->level - 1);

        /* Primary stat +1 guaranteed, secondary 25% chance */
        /* For simplicity: STR and VIT are primary for most classes */
        h->str += 1;
        if (rng_range(1, 4) == 1) h->vit += 1; /* 25% chance */

        /* Vancian spell charges: increment along class curve */
        SpellSchool school = (cd->base_school != SCHOOL_NONE) ? cd->base_school : cd->promo_school;
        uint8_t max_lv = (cd->base_school != SCHOOL_NONE) ? cd->base_max_lv : cd->promo_max_lv;
        uint8_t max_charges = (cd->base_school != SCHOOL_NONE) ? cd->base_max_charges : cd->promo_max_charges;

        if (school != SCHOOL_NONE && max_lv > 0) {
            /* Increase charges for known spell levels */
            for (int lv = 0; lv < max_lv && lv < MAX_SPELL_LEVELS; lv++) {
                if (h->spell_slots_max[lv] > 0) {
                    int new_max = clamp_i(h->spell_slots_max[lv] + 1, 1,
                                         (int)max_charges);
                    h->spell_slots_max[lv] = new_max;
                    h->spell_slots[lv] = new_max; /* refill on level up */
                }
            }
        }
    }

    return levels_gained;
}

/* ---- Bahamut class change ---- */
void party_class_change(Hero *h, HeroClass new_cls) {
    if (new_cls < 0 || new_cls >= CLASS_COUNT) return;

    const ClassDef *new_cd = data_get_class(new_cls);

    /* Preserve level and exp */
    int old_level = h->level;

    /* Update class */
    h->hero_class = new_cls;

    /* Update base stats from new class (keep level-appropriate bonuses) */
    h->base_hit  = new_cd->hit_base + (int)new_cd->hit_per_lv * (old_level - 1);
    h->base_mdef = new_cd->mdef_base + (int)new_cd->mdef_per_lv * (old_level - 1);

    /* Restore HP to max */
    h->hp = h->max_hp;

    /* Update spell access: grant new school spells */
    SpellSchool school = new_cd->promo_school;
    if (school == SCHOOL_NONE) school = new_cd->base_school;
    uint8_t max_lv = new_cd->promo_max_lv;
    if (max_lv == 0) max_lv = new_cd->base_max_lv;
    uint8_t max_charges = new_cd->promo_max_charges;
    if (max_charges == 0) max_charges = new_cd->base_max_charges;

    if (school != SCHOOL_NONE && max_lv > 0) {
        /* Grant level-1 spell of the new school if hero has none */
        int lv_idx = 0;
        bool has_spell = false;
        for (int s = 0; s < MAX_SPELLS_PER_LV; s++) {
            if (h->spells_known[lv_idx][s] != SPELL_NONE) {
                has_spell = true;
                break;
            }
        }
        if (!has_spell) {
            /* Find first spell of the new school at level 1 */
            for (int sid = 0; sid < DATA_SPELL_COUNT; sid++) {
                const SpellDef *sd = data_get_spell((SpellId)sid);
                if (sd->school == school && sd->level == 1) {
                    h->spells_known[lv_idx][0] = (int)sid;
                    h->spell_slots[lv_idx] = 1;
                    h->spell_slots_max[lv_idx] = 1;
                    break;
                }
            }
        }
    }
}