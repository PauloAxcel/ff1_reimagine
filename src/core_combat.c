#include "core_combat.h"
#include <string.h>
#include <stdlib.h>

/* BossDef has no AGI field: fixed turn-order rating for bosses. */
#define BOSS_AGI 40
/* WALL grants resistance to every element bit (ELEM_* 0..8). */
#define RESIST_ALL 0x1FFu

static int clamp_i(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}
static bool is_ko(uint32_t status) {
    return (status & (STATUS_DEAD | STATUS_STONE)) != 0;
}
static bool enemy_alive(const BattleEnemy *e) {
    return e->alive && e->hp > 0 && !is_ko(e->status);
}

/* Mark an enemy defeated and bank its EXP/gil rewards (bible 2.5). */
static void kill_enemy(BattleState *bs, int eidx) {
    BattleEnemy *e = &bs->enemies[eidx];
    e->hp = 0;
    e->alive = false;
    bs->total_exp += e->exp;
    bs->total_gil += e->gil;
}

/* M11: append one juice event for the renderer (capped, never allocates). */
static void emit_event(BattleState *bs, int kind, int actor, int target,
                       int amount, int element, int status) {
    if (bs->event_count >= BATTLE_EVENT_MAX) return;
    BattleEvent *ev = &bs->events[bs->event_count++];
    ev->kind    = kind;
    ev->actor   = actor;
    ev->target  = target;
    ev->amount  = amount;
    ev->element = element;
    ev->status  = status;
}

/* Static weapon element mapping: ItemDef.element_res is 0 for weapons,
 * so element bonuses are pinned here (bible Section 2.2 weakness rule). */
static uint16_t weapon_element(int weapon_id) {
    if (weapon_id == ITEM_FLAME_SWORD) return ELEM_FIRE;
    if (weapon_id == ITEM_ICE_SWORD)   return ELEM_ICE;
    return ELEM_NONE; /* Sun Sword: undead-only, no element bonus */
}

/* Hero effective element resist: spell buffs + armor's resistance. */
static uint16_t hero_resist(const Hero *h) {
    uint16_t r = h->buffs.resist;
    if (h->armor_id != ITEM_NONE)
        r |= data_get_item(h->armor_id)->element_res;
    return r;
}

/* Derived stats plus battle buffs (TMPR/SABR/RUSE/INVS/FOG/FOG2). */
static void hero_derive_buffed(const Hero *h, DerivedStats *out) {
    party_derive(h, out);
    out->dmg += h->buffs.dmg_bonus;
    out->hit  = clamp_i(out->hit + h->buffs.hit_bonus, 0, 255);
    out->eva  = clamp_i(out->eva + h->buffs.eva_bonus, 0, 255);
    out->abs += h->buffs.abs_bonus;
}

/* ---- Formula helpers (bible Sections 2.2 / 2.3) ---- */

int combat_hit_count(int base_hits, uint32_t status) {
    int h = base_hits;
    if (status & STATUS_FAST) h *= 2;
    if (status & STATUS_SLOW) h /= 2;
    if (h < 1) h = 1;
    return h;
}

int combat_phys_attack(const DerivedStats *d, uint32_t atk_status,
                       int tgt_abs, int tgt_eva, uint32_t tgt_status,
                       int crit_rate, int weapon_elem, uint16_t tgt_weak,
                       int *out_landed, int *out_crits) {
    int landed = 0, crits = 0, total = 0;

    int base = 168;
    if (atk_status & STATUS_DARK) base -= 40;
    if (tgt_status & (STATUS_DARK | STATUS_SLEEP | STATUS_STUN)) base += 40;

    bool weak_match = (weapon_elem != ELEM_NONE) &&
                      ((weapon_elem & (int)tgt_weak) != 0);
    int D = d->dmg + (weak_match ? 4 : 0);
    int threshold = clamp_i(base + d->hit - tgt_eva + (weak_match ? 40 : 0),
                            0, 255);

    int hits = combat_hit_count(d->hits, atk_status);
    for (int i = 0; i < hits; i++) {
        int r = rng_range(0, 200);
        bool hit = (r == 0) || (r != 200 && r <= threshold);
        if (!hit) continue;
        landed++;
        int raw = rng_range(D, 2 * D);
        int dmg = raw - tgt_abs;
        if (dmg < 1) dmg = 1;
        if (r <= crit_rate) {
            crits++;
            dmg += rng_range(D, 2 * D); /* crit bonus ignores absorb */
        }
        total += dmg;
    }
    if (out_landed) *out_landed = landed;
    if (out_crits)  *out_crits  = crits;
    return total;
}

int combat_magic_mods(int dmg, bool resists, bool weak, bool roll_ok) {
    if (resists) dmg /= 2;
    if (weak)    dmg = (dmg * 3) / 2;
    if (roll_ok && !resists) dmg *= 2;
    return dmg;
}

int combat_magic(const SpellDef *sd, int caster_int, int tgt_mdef,
                 uint16_t tgt_res, uint16_t tgt_weak, uint32_t tgt_status,
                 uint32_t *out_status) {
    if (out_status) *out_status = 0;

    /* Healing spells: no MDef check (bible 2.3). */
    if (sd->heals) {
        int eff = sd->power;
        return rng_range(eff, 2 * eff);
    }
    /* Cure spells: the caller clears the cured status; no damage. */
    if (sd->cures_status) return 0;

    bool weak = (sd->element != ELEM_NONE) &&
                ((sd->element & (int)tgt_weak) != 0);
    bool res  = (sd->element != ELEM_NONE) &&
                ((sd->element & (int)tgt_res) != 0);

    int base = 148 + (weak ? 40 : 0); /* resists add no bonus */
    int threshold = clamp_i(base + sd->accuracy - tgt_mdef, 0, 255);
    int r = rng_range(0, 200);
    bool roll_ok = (r == 0) || (r != 200 && r <= threshold);

    /* Status infliction (bible 2.3): needs a successful roll, blocked by
     * resistance and by DEAD/STONE targets. accuracy == 0 auto-hits. */
    if (sd->effect != STATUS_NONE) {
        if (is_ko(tgt_status)) return 0;
        if (res) return 0;
        if (sd->accuracy != 0 && !roll_ok) return 0;
        if (out_status) *out_status = sd->effect;
        return 0;
    }

    /* Damage spell: optional clean INT bonus, then the modifier chain. */
    int eff = sd->power + caster_int / 8;
    int dmg = rng_range(eff, 2 * eff);
    return combat_magic_mods(dmg, res, weak, roll_ok);
}

/* ---- Battle lifecycle ---- */

static void fill_regular(BattleEnemy *e, int enemy_id) {
    const EnemyDef *ed = data_get_enemy((EnemyId)enemy_id);
    memset(e, 0, sizeof(*e));
    e->is_boss   = false;
    e->enemy_id  = enemy_id;
    e->boss_id   = BOSS_NONE;
    e->hp        = e->max_hp = ed->hp;
    e->str       = ed->str;
    e->hits      = ed->hits;
    e->agi       = ed->agi;
    e->vit       = ed->vit;
    e->mdef      = ed->intel; /* EnemyDef has no MDef: use INT as proxy */
    e->luck      = ed->luck;
    e->element_res  = ed->element_res;
    e->element_weak = ed->element_weak;
    e->status_imm   = ed->status_imm;
    e->exp        = ed->exp;
    e->gil        = ed->gil;
    e->drop_id    = ed->drop_id;
    e->drop_chance = ed->drop_chance;
    e->alive      = true;
}

void battle_start(BattleState *bs, const int *enemy_ids, int count) {
    memset(bs, 0, sizeof(*bs));
    if (count > MAX_ENEMIES_BATTLE) count = MAX_ENEMIES_BATTLE;
    if (count < 1) count = 1;
    bs->enemy_count = count;
    for (int i = 0; i < count; i++)
        fill_regular(&bs->enemies[i], enemy_ids[i]);
    bs->phase  = 0;
    bs->result = BRES_ONGOING;
}

void battle_start_boss(BattleState *bs, BossId boss_id,
                       const int *escort_ids, int escort_count) {
    memset(bs, 0, sizeof(*bs));
    const BossDef *bd = data_get_boss(boss_id);

    BattleEnemy *e = &bs->enemies[0];
    memset(e, 0, sizeof(*e));
    e->is_boss = true;
    e->boss_id = boss_id;
    e->enemy_id = ENEMY_NONE;
    e->hp   = e->max_hp = bd->hp;
    e->str  = bd->str;
    e->hits = bd->hits;
    e->agi  = BOSS_AGI;
    e->vit  = bd->vit;
    e->mdef = bd->mdef;
    e->element_res  = bd->element_res;
    e->element_weak = bd->element_weak;
    e->status_imm   = bd->status_imm;
    e->exp = bd->exp;
    e->gil = bd->gil;
    int n = bd->spell_count;
    if (n > 10) n = 10;
    for (int i = 0; i < n; i++) e->spell_ids[i] = bd->spell_ids[i];
    e->spell_count = n;
    e->alive = true;

    bs->enemy_count = 1;
    bs->unrunnable  = true;

    if (escort_count < 0) escort_count = 0;
    if (escort_count > MAX_ENEMIES_BATTLE - 1)
        escort_count = MAX_ENEMIES_BATTLE - 1;
    for (int i = 0; i < escort_count; i++)
        fill_regular(&bs->enemies[1 + i], escort_ids[i]);
    bs->enemy_count = 1 + escort_count;

    bs->phase  = 0;
    bs->result = BRES_ONGOING;
}

void battle_reset_commands(BattleState *bs) {
    memset(bs->cmds, 0, sizeof(bs->cmds));
}

void battle_clear_battle_statuses(PartyState *ps) {
    for (int i = 0; i < PARTY_SIZE; i++) {
        Hero *h = &ps->heroes[i];
        h->status &= ~(STATUS_DARK | STATUS_SLEEP | STATUS_MUTE |
                       STATUS_STUN | STATUS_CONF | STATUS_FAST | STATUS_SLOW);
        memset(&h->buffs, 0, sizeof(h->buffs));
    }
}
/* ---- Turn order: living units, AGI descending, ties by unit id ---- */
typedef struct {
    int  id;   /* unit id: 0..3 heroes, 4..4+count enemies */
    int  agi;
} TurnUnit;

static int unit_agi(const PartyState *ps, const BattleState *bs, int unit_id) {
    if (unit_id < PARTY_SIZE)
        return ps->heroes[unit_id].agi;
    return bs->enemies[unit_id - PARTY_SIZE].agi;
}

static int unit_alive(const PartyState *ps, const BattleState *bs, int unit_id) {
    if (unit_id < PARTY_SIZE)
        return !is_ko(ps->heroes[unit_id].status);
    return enemy_alive(&bs->enemies[unit_id - PARTY_SIZE]);
}

static bool all_enemies_dead(const BattleState *bs) {
    for (int i = 0; i < bs->enemy_count; i++)
        if (enemy_alive(&bs->enemies[i])) return false;
    return true;
}

static bool all_heroes_ko(const PartyState *ps) {
    for (int i = 0; i < PARTY_SIZE; i++)
        if (!is_ko(ps->heroes[i].status)) return false;
    return true;
}

/* Random living hero index, or -1. */
static int random_living_hero(const PartyState *ps) {
    int living = 0;
    for (int i = 0; i < PARTY_SIZE; i++)
        if (!is_ko(ps->heroes[i].status)) living++;
    if (living == 0) return -1;
    int pick = rng_range(0, living - 1);
    for (int i = 0; i < PARTY_SIZE; i++) {
        if (is_ko(ps->heroes[i].status)) continue;
        if (pick-- == 0) return i;
    }
    return -1;
}

static int cmp_turn_unit(const void *pa, const void *pb) {
    const TurnUnit *a = (const TurnUnit *)pa;
    const TurnUnit *b = (const TurnUnit *)pb;
    if (b->agi != a->agi) return b->agi - a->agi; /* AGI descending */
    return a->id - b->id;                         /* stable: heroes first */
}

/* First living enemy index, or -1. */
static int first_living_enemy(const BattleState *bs) {
    for (int i = 0; i < bs->enemy_count; i++)
        if (enemy_alive(&bs->enemies[i]))
            return i;
    return -1;
}

/* Random living enemy index, or -1 (used by CONF confusion). */
static int random_living_enemy(const BattleState *bs) {
    int living = 0;
    for (int i = 0; i < bs->enemy_count; i++)
        if (enemy_alive(&bs->enemies[i])) living++;
    if (living == 0) return -1;
    int pick = rng_range(0, living - 1);
    for (int i = 0; i < bs->enemy_count; i++) {
        if (!enemy_alive(&bs->enemies[i])) continue;
        if (pick-- == 0) return i;
    }
    return -1;
}

/* ---- Enemy / boss AI ---- */

/* One enemy swings at one hero. Enemy D == STR, hit rating == AGI. */
static void enemy_hits_hero(PartyState *ps, BattleState *bs, int eidx, int hidx) {
    BattleEnemy *e = &bs->enemies[eidx];
    Hero *h = &ps->heroes[hidx];
    DerivedStats ed, hd;
    hero_derive_buffed(h, &hd);
    memset(&ed, 0, sizeof(ed));
    ed.dmg  = e->str;
    ed.hits = e->hits;
    ed.hit  = e->agi;
    ed.crit = e->luck;

    int landed = 0, crits = 0;
    int dmg = combat_phys_attack(&ed, e->status, hd.abs, hd.eva, h->status,
                                 ed.crit, ELEM_NONE, 0, &landed, &crits);
    if (landed > 0) {
        /* A physical hit wakes the target and snaps it out of confusion. */
        h->status &= ~(STATUS_SLEEP | STATUS_STUN | STATUS_CONF);
        h->hp -= dmg;
        if (h->hp <= 0) { h->hp = 0; h->status |= STATUS_DEAD; }
        emit_event(bs, BEV_HIT, PARTY_SIZE + eidx, hidx, dmg, ELEM_NONE, 0);
    } else {
        emit_event(bs, BEV_MISS, PARTY_SIZE + eidx, hidx, 0, ELEM_NONE, 0);
    }
}

static void enemy_take_turn(PartyState *ps, BattleState *bs, int eidx) {
    BattleEnemy *e = &bs->enemies[eidx];
    if (e->status & (STATUS_STUN | STATUS_SLEEP)) return;
    int hidx = random_living_hero(ps);
    if (hidx < 0) return;
    enemy_hits_hero(ps, bs, eidx, hidx);
}

/* Bosses have no INT field: use MDef as the spell-power proxy. */
static void boss_take_turn(PartyState *ps, BattleState *bs, int eidx) {
    BattleEnemy *b = &bs->enemies[eidx];
    if (b->status & (STATUS_STUN | STATUS_SLEEP)) return;

    if (b->spell_count <= 0 || b->spell_next >= b->spell_count) {
        enemy_take_turn(ps, bs, eidx);
        return;
    }
    SpellId sid = (SpellId)b->spell_ids[b->spell_next];
    b->spell_next = (b->spell_next + 1) % b->spell_count;
    const SpellDef *sd = data_get_spell(sid);
    if (!sd) { enemy_take_turn(ps, bs, eidx); return; }

    /* SLOW / FAST: self-buff on the boss. */
    if (sid == SPELL_SLOW || sid == SPELL_FAST) {
        int acc = sd->accuracy ? (int)sd->accuracy : 128;
        if (rng_range(0, 255) < acc) {
            if (sid == SPELL_FAST)
                b->status = (b->status & ~STATUS_SLOW) | STATUS_FAST;
            else
                b->status = (b->status & ~STATUS_FAST) | STATUS_SLOW;
        }
        return;
    }

    /* CUR4: heal every living enemy. */
    if (sid == SPELL_CUR4 && sd->heals) {
        int heal = sd->power ? (int)sd->power : b->max_hp / 4;
        for (int i = 0; i < bs->enemy_count; i++) {
            if (!enemy_alive(&bs->enemies[i])) continue;
            bs->enemies[i].hp += heal;
            if (bs->enemies[i].hp > bs->enemies[i].max_hp)
                bs->enemies[i].hp = bs->enemies[i].max_hp;
        }
        return;
    }

    /* Everything else targets a random living hero. */
    int hidx = random_living_hero(ps);
    if (hidx < 0) { enemy_take_turn(ps, bs, eidx); return; }
    Hero *t = &ps->heroes[hidx];

    uint32_t st = 0;
    int dmg = combat_magic(sd, b->mdef, t->base_mdef, hero_resist(t), 0,
                           t->status, &st);
    if (dmg > 0) {
        t->hp -= dmg;
        if (t->hp <= 0) { t->hp = 0; t->status |= STATUS_DEAD; }
        emit_event(bs, BEV_SPELL, PARTY_SIZE + eidx, hidx, dmg,
                   (int)sd->element, st ? (int)st : 0);
        return;
    }
    if (st)
        t->status |= st;
    emit_event(bs, BEV_SPELL, PARTY_SIZE + eidx, hidx, 0,
               (int)sd->element, st ? (int)st : 0);
}

/* ---- Hero action execution ---- */

/* Hard-coded undead set (EnemyDef/BossDef carry no undead flag). */
static bool is_undead(const BattleEnemy *e) {
    if (e->is_boss)
        return e->boss_id == BOSS_LICH_1 || e->boss_id == BOSS_LICH_2 ||
               e->boss_id == BOSS_KARY_1 || e->boss_id == BOSS_KARY_2;
    return e->enemy_id == ENEMY_BONE || e->enemy_id == ENEMY_SHADOW ||
           e->enemy_id == ENEMY_GHOUL;
}

/* Hero-targeted battle spell: heals, cures, revives and battle buffs.
 * `target` is a hero index chosen by the caller (defaults to the caster). */
static void apply_hero_spell(PartyState *ps, SpellId sid, int target) {
    const SpellDef *sd = data_get_spell(sid);
    if (!sd) return;
    if (target < 0 || target >= PARTY_SIZE) return;
    Hero *t = &ps->heroes[target];

    /* Revives: LIFE at 1 HP, LIF2 at full HP. */
    if (sid == SPELL_LIFE || sid == SPELL_LIF2) {
        if (t->status & STATUS_DEAD) {
            t->status &= ~STATUS_DEAD;
            t->hp = (sid == SPELL_LIFE) ? 1 : t->max_hp;
        }
        return;
    }

    /* CUR4: full HP plus every non-KO cure. */
    if (sid == SPELL_CUR4) {
        t->hp = t->max_hp;
        t->status &= ~(STATUS_POISON | STATUS_DARK | STATUS_SLEEP |
                       STATUS_MUTE | STATUS_STUN | STATUS_CONF);
        return;
    }

    /* Specific cures (LAMP/PURE/AMUT/SOFT): clear the cured bit only. */
    if (sd->cures_status) {
        t->status &= ~(uint32_t)sd->effect;
        return;
    }

    /* Single-target heal (CURE/CUR2/CUR3): rng(power, 2*power), capped. */
    if (sd->heals && !sd->party) {
        t->hp += rng_range((int)sd->power, 2 * (int)sd->power);
        if (t->hp > t->max_hp) t->hp = t->max_hp;
        return;
    }

    /* Party heal (HEAL/HEL2/HEL3): every living hero. */
    if (sd->heals && sd->party) {
        for (int i = 0; i < PARTY_SIZE; i++) {
            Hero *a = &ps->heroes[i];
            if (is_ko(a->status)) continue;
            a->hp += rng_range((int)sd->power, 2 * (int)sd->power);
            if (a->hp > a->max_hp) a->hp = a->max_hp;
        }
        return;
    }

    /* FAST: double the target's swing count for the rest of the battle. */
    if (sid == SPELL_FAST) {
        t->status = (t->status & ~STATUS_SLOW) | STATUS_FAST;
        return;
    }

    /* Battle buffs: party spells hit every living hero, the rest one target.
     * Magnitudes come from the spell data (power / effect2). */
    int dmg_b = 0, hit_b = 0, eva_b = 0, abs_b = 0;
    uint16_t resist = 0;
    switch (sid) {
    case SPELL_RUSE: eva_b = (int)sd->power;               break; /* +80 EVA */
    case SPELL_INVS: eva_b = (int)sd->power;               break; /* +40 EVA */
    case SPELL_INV2: eva_b = (int)sd->power;               break; /* +40 EVA */
    case SPELL_FOG:  abs_b = (int)sd->power;               break; /* +8 ABS  */
    case SPELL_FOG2: abs_b = (int)sd->power;               break; /* +12 ABS */
    case SPELL_TMPR: dmg_b = (int)sd->power;               break; /* +14 D   */
    case SPELL_SABR: dmg_b = (int)sd->power;
                   hit_b = (int)sd->effect2;               break; /* +16/+10 */
    case SPELL_ALIT: resist = sd->power;                   break; /* ELEM_LIT */
    case SPELL_AFIR: resist = sd->power;                   break; /* ELEM_FIRE */
    case SPELL_AICE: resist = sd->power;                   break; /* ELEM_ICE */
    case SPELL_ARUB: resist = sd->power;                   break; /* ELEM_DEATH */
    case SPELL_WALL: resist = RESIST_ALL;                  break; /* all elements */
    default: return;
    }

    if (sd->party) {
        for (int i = 0; i < PARTY_SIZE; i++) {
            Hero *a = &ps->heroes[i];
            if (is_ko(a->status)) continue;
            a->buffs.dmg_bonus += dmg_b;
            a->buffs.hit_bonus += hit_b;
            a->buffs.eva_bonus += eva_b;
            a->buffs.abs_bonus += abs_b;
            a->buffs.resist    |= resist;
        }
    } else {
        t->buffs.dmg_bonus += dmg_b;
        t->buffs.hit_bonus += hit_b;
        t->buffs.eva_bonus += eva_b;
        t->buffs.abs_bonus += abs_b;
        t->buffs.resist    |= resist;
    }
}

/* One hero's physical strike at enemy `eidx` (bible Section 2.2). */
static void hero_phys_strike(PartyState *ps, BattleState *bs,
                             int hidx, int eidx) {
    Hero *h = &ps->heroes[hidx];
    BattleEnemy *e = &bs->enemies[eidx];
    DerivedStats hd;
    hero_derive_buffed(h, &hd); /* party_derive already folds weapon stats */

    int landed = 0, crits = 0;
    int elem = (int)weapon_element(h->weapon_id);
    int dmg = combat_phys_attack(&hd, h->status, e->vit, e->agi, e->status,
                                 hd.crit, weapon_element(h->weapon_id),
                                 e->element_weak, &landed, &crits);
    if (landed > 0) {
        /* A physical hit wakes the target and snaps it out of confusion. */
        e->status &= ~(STATUS_SLEEP | STATUS_STUN | STATUS_CONF);
        e->hp -= dmg;
        if (e->hp <= 0) kill_enemy(bs, eidx);
        emit_event(bs, BEV_HIT, hidx, PARTY_SIZE + eidx, dmg, elem, 0);
    } else {
        emit_event(bs, BEV_MISS, hidx, PARTY_SIZE + eidx, 0, elem, 0);
    }
}

static void hero_take_turn(PartyState *ps, BattleState *bs, int idx) {
    Hero *h = &ps->heroes[idx];
    const HeroCommand *cmd = &bs->cmds[idx];

    /* STUN / SLEEP skip the turn entirely. */
    if (h->status & (STATUS_STUN | STATUS_SLEEP)) return;

    /* CONF: the hero strikes a random enemy instead of the chosen one. */
    bool conf = (h->status & STATUS_CONF) != 0;

    switch (cmd->action) {
    case BACT_NONE: {
        int e = conf ? random_living_enemy(bs) : first_living_enemy(bs);
        if (e < 0) return;
        hero_phys_strike(ps, bs, idx, e);
        return;
    }
    case BACT_ATTACK: {
        int e;
        if (conf) {
            e = random_living_enemy(bs);
        } else {
            e = cmd->target;
            if (e < 0 || e >= bs->enemy_count || !enemy_alive(&bs->enemies[e]))
                e = first_living_enemy(bs);
        }
        if (e < 0) return;
        hero_phys_strike(ps, bs, idx, e);
        return;
    }
    case BACT_ITEM: {
        if (cmd->item < ITEM_HEAL_POTION || cmd->item > ITEM_HOUSE) return;
        int target = cmd->target;
        if (target < 0 || target >= PARTY_SIZE) target = idx;
        party_use_item(ps, (ItemId)cmd->item, target);
        emit_event(bs, BEV_ITEM, idx, target, 0, ELEM_NONE, 0);
        return;
    }
    case BACT_RUN: {
        if (bs->unrunnable) return; /* bosses cannot be fled */
        int chance = clamp_i(h->luck, 20, 95);
        if (rng_range(0, (h->level > 0 ? h->level : 1) + 15) < chance) {
            bs->result = BRES_FLED;
            emit_event(bs, BEV_FLEE, idx, -1, 0, ELEM_NONE, 0);
        }
        return;
    }
    case BACT_MAGIC: {
        SpellId sid = (SpellId)cmd->spell;
        if (sid < SPELL_CURE || sid >= SPELL_COUNT) return;
        if (h->status & STATUS_MUTE) return;

        const SpellDef *sd = data_get_spell(sid);
        if (sd->field_only) return; /* EXIT/WARP: no effect in battle */

        /* Vancian check: must know the spell and hold a charge. */
        int lv_idx = -1;
        for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++) {
            for (int s = 0; s < MAX_SPELLS_PER_LV; s++) {
                if (h->spells_known[lv][s] == (int)sid) { lv_idx = lv; break; }
            }
            if (lv_idx >= 0) break;
        }
        if (lv_idx < 0 || h->spell_slots[lv_idx] <= 0) return;
        h->spell_slots[lv_idx]--; /* consumed on the cast attempt */

        /* SLOW: one accuracy roll halves the hits of every living enemy. */
        if (sid == SPELL_SLOW) {
            if (rng_range(0, 255) < (int)sd->accuracy) {
                for (int i = 0; i < bs->enemy_count; i++) {
                    BattleEnemy *e = &bs->enemies[i];
                    if (!enemy_alive(e)) continue;
                    if (e->status_imm & STATUS_SLOW) continue;
                    e->status = (e->status & ~STATUS_FAST) | STATUS_SLOW;
                }
            }
            return;
        }

        /* STUN / XXXX: auto-hit while target HP <= 300 and not immune. */
        if (sid == SPELL_STUN || sid == SPELL_XXXX) {
            int e = cmd->target;
            if (e < 0 || e >= bs->enemy_count || !enemy_alive(&bs->enemies[e]))
                e = first_living_enemy(bs);
            if (e < 0) return;
            BattleEnemy *te = &bs->enemies[e];
            if (te->hp <= 300 && !(te->status_imm & sd->effect)) {
                if (sd->effect == STATUS_DEAD) kill_enemy(bs, e);
                else te->status |= sd->effect;
            }
            return;
        }

        /* Hero-targeted: heals, cures, revives, battle buffs. */
        if (sd->heals || sd->cures_status ||
            (sd->effect == STATUS_NONE && sd->accuracy == 0)) {
            int target = cmd->target;
            if (target < 0 || target >= PARTY_SIZE) target = idx;
            apply_hero_spell(ps, sid, target);
            emit_event(bs, BEV_SPELL, idx, target, 0, (int)sd->element, 0);
            return;
        }

        /* FADE: dungeon-exit teleport — no battle effect. */
        if (sid == SPELL_FADE) return;

        /* Enemy-targeted damage / status infliction. */
        bool undead_only = (sd->element == ELEM_DIA) &&
                           sd->effect == STATUS_NONE && !sd->heals &&
                           !sd->cures_status; /* HARM / HRM2 */
        if (sd->party) {
            for (int i = 0; i < bs->enemy_count; i++) {
                BattleEnemy *e = &bs->enemies[i];
                if (!enemy_alive(e)) continue;
                if (undead_only && !is_undead(e)) continue;
                uint32_t st = 0;
                int dmg = combat_magic(sd, h->intel, e->mdef, e->element_res,
                                       e->element_weak, e->status, &st);
                if (dmg > 0) {
                    e->hp -= dmg;
                    if (e->hp <= 0) kill_enemy(bs, i);
                }
                if (st && !(e->status_imm & st)) e->status |= st;
                emit_event(bs, BEV_SPELL, idx, PARTY_SIZE + i, dmg,
                           (int)sd->element, st ? (int)st : 0);
            }
            return;
        }

        int e = cmd->target;
        if (e < 0 || e >= bs->enemy_count || !enemy_alive(&bs->enemies[e]))
            e = first_living_enemy(bs);
        if (e < 0) return;
        BattleEnemy *te = &bs->enemies[e];
        if (undead_only && !is_undead(te)) return; /* HARM/HRM2 fizzle */
        uint32_t st = 0;
        int dmg = combat_magic(sd, h->intel, te->mdef, te->element_res,
                               te->element_weak, te->status, &st);
        if (dmg > 0) {
            te->hp -= dmg;
            if (te->hp <= 0) kill_enemy(bs, e);
        }
        if (st && !(te->status_imm & st)) te->status |= st;
        emit_event(bs, BEV_SPELL, idx, PARTY_SIZE + e, dmg,
                   (int)sd->element, st ? (int)st : 0);
        return;
    }
    default:
        return;
    }
}

/* ---- Full round: turn order, actions, end-of-round ticks, banking ---- */
BattleResult battle_round(BattleState *bs, PartyState *ps) {
    bs->phase  = 1;
    bs->result = BRES_ONGOING;
    bs->event_count = 0; /* M11: fresh juice feed for this round */

    /* Build turn order from living units: AGI descending, id ascending. */
    TurnUnit units[PARTY_SIZE + MAX_ENEMIES_BATTLE];
    int n = 0;
    int total_units = PARTY_SIZE + bs->enemy_count;
    for (int u = 0; u < total_units; u++) {
        if (!unit_alive(ps, bs, u)) continue;
        units[n].id  = u;
        units[n].agi = unit_agi(ps, bs, u);
        n++;
    }
    if (n > 0) qsort(units, (size_t)n, sizeof(TurnUnit), cmp_turn_unit);
    bs->turn_count = n;
    for (int i = 0; i < n; i++) bs->turn_order[i] = units[i].id;

    for (int i = 0; i < n; i++) {
        int u = bs->turn_order[i];
        bs->turn_idx = i + 1;
        if (!unit_alive(ps, bs, u)) continue; /* died or fled earlier */
        if (u < PARTY_SIZE) {
            hero_take_turn(ps, bs, u);
            if (bs->result != BRES_ONGOING) break;   /* fled */
            if (all_heroes_ko(ps)) { bs->result = BRES_DEFEAT; break; }
            if (all_enemies_dead(bs)) { bs->result = BRES_VICTORY; break; }
        } else {
            int eidx = u - PARTY_SIZE;
            if (bs->enemies[eidx].is_boss) boss_take_turn(ps, bs, eidx);
            else                            enemy_take_turn(ps, bs, eidx);
            if (all_enemies_dead(bs)) { bs->result = BRES_VICTORY; break; }
            if (all_heroes_ko(ps))  { bs->result = BRES_DEFEAT; break; }
        }
    }

    /* End-of-round status ticks (bible 2.4) while the battle continues. */
    if (bs->result == BRES_ONGOING) {
        for (int i = 0; i < PARTY_SIZE; i++) {
            Hero *h = &ps->heroes[i];
            if (is_ko(h->status)) continue;
            if (h->status & STATUS_POISON) {
                int tick = h->max_hp / 20;
                if (tick < 1) tick = 1;
                h->hp -= tick;
                if (h->hp <= 0) { h->hp = 0; h->status |= STATUS_DEAD; }
                emit_event(bs, BEV_HIT, -1, i, tick, ELEM_POISON, 0);
            }
            /* SLEEP / STUN: 25% chance to shake off each round. */
            if ((h->status & (STATUS_SLEEP | STATUS_STUN)) && rng_range(0, 3) == 0)
                h->status &= ~(uint32_t)(STATUS_SLEEP | STATUS_STUN);
        }
        if (all_heroes_ko(ps)) bs->result = BRES_DEFEAT;
    }

    bs->phase = 2;
    bs->round++;

    /* Victory rewards: EXP split, gil bank, level-ups, drops. */
    if (bs->result == BRES_VICTORY) {
        party_gain_exp(ps, bs->total_exp);
        ps->gil += bs->total_gil;
        for (int i = 0; i < PARTY_SIZE; i++) {
            Hero *h = &ps->heroes[i];
            if (h->status & (STATUS_DEAD | STATUS_STONE)) continue;
            bs->levelups[i] = party_check_level_up(h);
        }
        /* Drops: bank consumables; equipment drops land when M5 adds storage. */
        for (int i = 0; i < bs->enemy_count; i++) {
            BattleEnemy *e = &bs->enemies[i];
            if (e->drop_id <= ITEM_NONE || e->drop_chance <= 0) continue;
            if (rng_range(0, 99) >= e->drop_chance) continue;
            if (e->drop_id >= ITEM_HEAL_POTION && e->drop_id <= ITEM_HOUSE)
                ps->consumables[e->drop_id - ITEM_HEAL_POTION]++;
        }
    }

    return bs->result;
}