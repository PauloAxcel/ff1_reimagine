#ifndef CORE_QUEST_H
#define CORE_QUEST_H

#include "game_types.h"

/* One ordered step of the 28-step main quest (GAME_DESIGN_BIBLE Section 5).
 * `requires` are QFLAG bits that must already be set; `grants` are the QFLAG
 * bits applied when the step is completed. Pure data + helpers; no raylib. */
typedef struct QuestStep {
    const char *name;      /* human-readable label */
    uint32_t    requires;  /* AND of QFLAG_* that must be set */
    uint32_t    grants;    /* OR'd into quest_flags on completion */
} QuestStep;

int  quest_step_count(void);
const QuestStep *quest_step(int i);

/* Bits step `i` still lacks (0 = ready). */
uint32_t quest_missing_bits(const PartyState *ps, int i);

/* True when every requirement bit of step `i` is set. */
bool quest_step_ready(const PartyState *ps, int i);

/* True when all of step `i`'s grants are already set. */
bool quest_step_done(const PartyState *ps, int i);

/* Apply step `i`'s grants if all requirements are met. True if applied. */
bool quest_complete_step(PartyState *ps, int i);

/* Index of the first step whose grants are not yet applied, -1 if all done. */
int quest_next_pending(const PartyState *ps);

/* Zero-softlock verification: from `start` flags, walk steps 0..N-1 in
 * order; every step must be ready (or already done) and be applied.
 * Returns the index of the first soft-locked step, or -1 when the whole
 * chain completes with QFLAG_GAME_CLEAR set. */
int quest_check_no_softlock(const PartyState *start);

#endif /* CORE_QUEST_H */