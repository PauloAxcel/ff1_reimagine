/* core_quest.c — the ordered 28-step main quest state machine (M7).
 *
 * Mirrors GAME_DESIGN_BIBLE Section 5 exactly. Each step lists the quest
 * flags that must already be set (requires) and the flags it grants. The
 * chain is strictly ordered, so every step's requires is satisfiable from
 * the grants of earlier steps — that is the zero-softlock property, and
 * quest_check_no_softlock() verifies it from an arbitrary starting state.
 *
 * Pure C99; no raylib. Static data only.
 */

#include "core_quest.h"

/* The 28 steps, in bible order (indices 0..27). */
static const QuestStep QUEST_STEPS[28] = {
    /* 0  Coneria Castle: the King asks for help. (story beat, no flags) */
    { "Coneria Castle: the King's summons",
      QFLAG_NONE, QFLAG_NONE },
    /* 1  Temple of Fiends: defeat Garland. */
    { "Temple of Fiends: defeat Garland",
      QFLAG_NONE, QFLAG_SARA_RESCUED },
    /* 2  Coneria Castle: receive the Lute; the North Bridge opens. */
    { "Coneria Castle: receive the Lute",
      QFLAG_SARA_RESCUED, QFLAG_HAS_LUTE | QFLAG_BRIDGE_BUILT },
    /* 3  Pravoka: defeat the pirates; receive the Ship. */
    { "Pravoka: defeat the pirates",
      QFLAG_BRIDGE_BUILT, QFLAG_HAS_SHIP },
    /* 4  Elfland: learn the Prince is cursed asleep by Astos. */
    { "Elfland: the cursed Prince",
      QFLAG_HAS_SHIP, QFLAG_NONE },
    /* 5  Marsh Cave: recover the Crown. */
    { "Marsh Cave: recover the Crown",
      QFLAG_HAS_SHIP, QFLAG_HAS_CROWN },
    /* 6  Northwest Castle: give the Crown, fell Astos, receive Crystal. */
    { "Northwest Castle: give the Crown, fell Astos",
      QFLAG_HAS_CROWN, QFLAG_ASTOS_DEFEATED | QFLAG_HAS_CRYSTAL },
    /* 7  Matoya's Cave: exchange the Crystal for the Herb. */
    { "Matoya's Cave: exchange the Crystal",
      QFLAG_HAS_CRYSTAL, QFLAG_HAS_HERB },
    /* 8  Elfland: cure the Prince; receive the Mystic Key. */
    { "Elfland: cure the Prince",
      QFLAG_HAS_HERB, QFLAG_HAS_MYSTIC_KEY },
    /* 9  Coneria Castle: open the locked room; receive the TNT. */
    { "Coneria Castle: the locked room",
      QFLAG_HAS_MYSTIC_KEY, QFLAG_HAS_TNT },
    /* 10 Dwarf Cave: give the TNT; the canal opens. */
    { "Dwarf Cave: give the TNT",
      QFLAG_HAS_TNT, QFLAG_CANAL_OPEN },
    /* 11 Earth Cave: defeat the Vampire; receive the Ruby. */
    { "Earth Cave: defeat the Vampire",
      QFLAG_CANAL_OPEN, QFLAG_VAMPIRE_DEFEATED | QFLAG_HAS_RUBY },
    /* 12 Titan's Tunnel: feed the Titan; Sarda gives the Rod. */
    { "Titan's Tunnel: feed the Titan",
      QFLAG_HAS_RUBY, QFLAG_TITAN_FED | QFLAG_HAS_ROD },
    /* 13 Earth Cave B5: use the Rod; light the Earth Orb. */
    { "Earth Cave: light the Earth Orb",
      QFLAG_HAS_ROD, QFLAG_ORB_EARTH },
    /* 14 Crescent Lake: the sages grant the Canoe. */
    { "Crescent Lake: the sages' gift",
      QFLAG_ORB_EARTH, QFLAG_HAS_CANOE },
    /* 15 Gurgu Volcano: defeat Kary; light the Fire Orb. */
    { "Gurgu Volcano: defeat Kary",
      QFLAG_HAS_CANOE, QFLAG_ORB_FIRE },
    /* 16 Ice Cave: defeat the Eye; receive the Floater. */
    { "Ice Cave: defeat the Eye",
      QFLAG_ORB_FIRE, QFLAG_HAS_FLOATER },
    /* 17 Ryukahn: use the Floater; summon the Airship. */
    { "Ryukahn: summon the Airship",
      QFLAG_HAS_FLOATER, QFLAG_HAS_AIRSHIP },
    /* 18 Citadel of Trials: grab the Rat's Tail. */
    { "Citadel of Trials: the Rat's Tail",
      QFLAG_HAS_AIRSHIP, QFLAG_HAS_RAT_TAIL },
    /* 19 Cardia: give the Rat's Tail to Bahamut; class change. */
    { "Cardia: Bahamut's boon",
      QFLAG_HAS_RAT_TAIL, QFLAG_CLASS_CHANGED },
    /* 20 Desert Caravan: buy the Bottle. */
    { "Desert Caravan: purchase the Bottle",
      QFLAG_CLASS_CHANGED, QFLAG_HAS_BOTTLE },
    /* 21 Gaia: fill the Bottle at the spring. */
    { "Gaia: fill the Bottle",
      QFLAG_HAS_BOTTLE, QFLAG_HAS_OXYALE },
    /* 22 Sea Shrine: board with Oxyale; Slab + Kraken + Water Orb. */
    { "Sea Shrine: the Water Orb",
      QFLAG_HAS_OXYALE, QFLAG_ORB_WATER | QFLAG_HAS_SLAB },
    /* 23 Melmond: give the Slab; learn Lefeinish. */
    { "Melmond: learn Lefeinish",
      QFLAG_HAS_SLAB, QFLAG_LEFEINISH },
    /* 24 Lefein: the villagers grant the Chime. */
    { "Lefein: the villagers' Chime",
      QFLAG_LEFEINISH, QFLAG_HAS_CHIME },
    /* 25 Waterfall Cavern: the Robot grants the Cube. */
    { "Waterfall Cavern: the Robot's Cube",
      QFLAG_HAS_CHIME, QFLAG_HAS_CUBE },
    /* 26 Mirage Tower: defeat Tiamat; light the Wind Orb. */
    { "Mirage Tower: defeat Tiamat",
      QFLAG_HAS_CUBE, QFLAG_ORB_WIND },
    /* 27 Temple of Fiends II: four Orbs + Lute; defeat Chaos. */
    { "Temple of Fiends II: defeat Chaos",
      QFLAG_ORB_EARTH | QFLAG_ORB_FIRE | QFLAG_ORB_WATER |
      QFLAG_ORB_WIND | QFLAG_HAS_LUTE,
      QFLAG_GAME_CLEAR },
};

#define QUEST_STEP_COUNT ((int)(sizeof(QUEST_STEPS) / sizeof(QUEST_STEPS[0])))

int quest_step_count(void) { return QUEST_STEP_COUNT; }

const QuestStep *quest_step(int i) {
    if (i < 0 || i >= QUEST_STEP_COUNT) return NULL;
    return &QUEST_STEPS[i];
}

uint32_t quest_missing_bits(const PartyState *ps, int i) {
    const QuestStep *st = quest_step(i);
    if (!st || !ps) return 0xFFFFFFFFu;
    return st->requires & ~ps->quest_flags;
}

bool quest_step_ready(const PartyState *ps, int i) {
    const QuestStep *st = quest_step(i);
    if (!st || !ps) return false;
    return (st->requires & ~ps->quest_flags) == 0;
}

bool quest_step_done(const PartyState *ps, int i) {
    const QuestStep *st = quest_step(i);
    if (!st || !ps) return false;
    return (st->grants & ~ps->quest_flags) == 0;
}

bool quest_complete_step(PartyState *ps, int i) {
    const QuestStep *st = quest_step(i);
    if (!st || !ps) return false;
    if ((st->requires & ~ps->quest_flags) != 0) return false;
    ps->quest_flags |= st->grants;
    return true;
}

int quest_next_pending(const PartyState *ps) {
    if (!ps) return -1;
    for (int i = 0; i < QUEST_STEP_COUNT; i++) {
        const QuestStep *st = &QUEST_STEPS[i];
        if ((st->grants & ~ps->quest_flags) != 0) return i;
    }
    return -1;
}

int quest_check_no_softlock(const PartyState *start) {
    PartyState ps = *start;
    for (int i = 0; i < QUEST_STEP_COUNT; i++) {
        const QuestStep *st = &QUEST_STEPS[i];
        /* A step is either already done or must be ready to complete. */
        bool done = (st->grants & ~ps.quest_flags) == 0;
        bool ready = (st->requires & ~ps.quest_flags) == 0;
        if (!done && !ready) return i;      /* soft-lock */
        ps.quest_flags |= st->grants;
    }
    return (ps.quest_flags & QFLAG_GAME_CLEAR) ? -1 : QUEST_STEP_COUNT;
}