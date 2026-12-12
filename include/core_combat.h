#ifndef FF1_CORE_COMBAT_H
#define FF1_CORE_COMBAT_H

/*
 * Turn-based combat engine for ff1_reimagine (C99, no raylib).
 * Implements GAME_DESIGN_BIBLE.md Section 2.2 (physical), 2.3 (magic),
 * 2.4 (status ailments) and the battle state machine from PLAN.md M3.
 */

#include "game_types.h"
#include "core_party.h"

/* ---- Setup ---- */

/* Start a random battle against `count` enemies (EnemyIds in enemy_ids). */
void battle_start(BattleState *bs, const int *enemy_ids, int count);

/* Start a boss battle (unrunnable). Escorts are regular EnemyIds (may be 0). */
void battle_start_boss(BattleState *bs, BossId boss_id,
                       const int *escort_ids, int escort_count);

/* Clear all queued hero commands (call after each round). */
void battle_reset_commands(BattleState *bs);

/* ---- Deterministic formula helpers (testable, bible Sections 2.2/2.3) ---- */

/* Number of swings after FAST (x2) / SLOW (halve, min 1). */
int combat_hit_count(int base_hits, uint32_t status);

/* Full physical attack resolution (bible 2.2).
 * Returns total damage dealt (0 = every swing missed).
 * weapon_elem: element of the attacker's weapon (ELEM_NONE = none).
 * out_landed / out_crits: optional swing counters. */
int combat_phys_attack(const DerivedStats *d, uint32_t atk_status,
                       int tgt_abs, int tgt_eva, uint32_t tgt_status,
                       int crit_rate, int weapon_elem, uint16_t tgt_weak,
                       int *out_landed, int *out_crits);

/* Magic resolution (bible 2.3) for one target.
 * Returns damage (>0) or heal amount (>0); 0 = spell had no effect.
 * out_status receives any StatusFlags inflicted (0 = none). */
int combat_magic(const SpellDef *sd, int caster_int, int tgt_mdef,
                 uint16_t tgt_res, uint16_t tgt_weak, uint32_t tgt_status,
                 uint32_t *out_status);

/* Pure modifier chain for magic damage: resist halves, weak x3/2,
 * successful non-resisted roll doubles. Exposed for tests. */
int combat_magic_mods(int dmg, bool resists, bool weak, bool roll_ok);

/* ---- Round execution ---- */

/* Execute one full round: build AGI turn order, run every living unit's
 * action (heroes follow bs->cmds; enemies/bosses use AI), tick statuses,
 * then check victory / defeat / flee. Returns the battle result after the
 * round (BRES_ONGOING while the battle continues). */
BattleResult battle_round(BattleState *bs, PartyState *ps);

/* Clear battle-only statuses (DARK/SLEEP/MUTE/STUN/CONF/FAST/SLOW) from the
 * party after a battle ends. POISON/STONE/DEAD persist. */
void battle_clear_battle_statuses(PartyState *ps);

#endif /* FF1_CORE_COMBAT_H */
