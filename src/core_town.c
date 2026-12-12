#include "core_town.h"
#include "core_data.h"
#include "core_party.h"
#include <stdio.h>
#include <string.h>

/* =====================================================================
 * M5 — Town interiors, shops, Inns, Clinics, NPC dialogue (C99, no
 * raylib). Implements GAME_DESIGN_BIBLE.md Section 4 services and
 * PLAN.md M5. Everything is static memory; interior generation is
 * deterministic from the TownDef.
 * ===================================================================== */

/* ---- Shop sets per town (bible Section 4 + magic price table) ---- */

static const ShopSet SHOPS_CONERIA = { 2, {
    { 4, 4, SRV_ITEM, 0 },
    { 8, 4, SRV_MAGIC, 1 }
} };

static const ShopSet SHOPS_PRAVOKA = { 2, {
    { 4, 4, SRV_ITEM, 0 },
    { 8, 4, SRV_MAGIC, 2 }
} };

static const ShopSet SHOPS_ELFLAND = { 3, {
    { 4, 4, SRV_ITEM, 0 },
    { 8, 4, SRV_MAGIC, 3 },
    { 12, 4, SRV_MAGIC, 4 }
} };

static const ShopSet SHOPS_MELMOND = { 3, {
    { 4, 4, SRV_ITEM, 0 },
    { 8, 4, SRV_WEAPON, 0 },
    { 12, 4, SRV_MAGIC, 5 }
} };

static const ShopSet SHOPS_CRESCENT = { 2, {
    { 4, 4, SRV_ITEM, 0 },
    { 8, 4, SRV_MAGIC, 6 }
} };

static const ShopSet SHOPS_ONRAC = { 2, {
    { 4, 4, SRV_ITEM, 0 },
    { 8, 4, SRV_MAGIC, 7 }
} };

static const ShopSet SHOPS_GAIA = { 3, {
    { 4, 4, SRV_ITEM, 0 },
    { 8, 4, SRV_MAGIC, 7 },
    { 12, 4, SRV_MAGIC, 8 }
} };

static const ShopSet SHOPS_LEFEIN = { 1, {
    { 8, 4, SRV_MAGIC, 8 }
} };

static const ShopSet SHOPS_CARAVAN = { 1, {
    { 8, 4, SRV_ITEM, 0 }
} };

/* ---- NPC dialogue tables ---- */

static const Npc NPCS_CONERIA[] = {
    { 6, 8, 0, QFLAG_NONE,
      "The King asks for your help. Princess Sara is missing.",
      "Thanks to you, the Princess is safe. Visit the Inn.", -1 },
    { 4, 5, 1, QFLAG_NONE, "Potions and spellbooks, finest in Coneria!",
      NULL, 0 },
    { 8, 5, 2, QFLAG_NONE, "Books of White Magic, level 1 today!",
      NULL, 1 }
};

static const Npc NPCS_CASTLE[] = {
    { 6, 8, 0, QFLAG_SARA_RESCUED,
      "Guards line the hall. The Princess is not here.",
      "The Princess thanks you kindly, Warrior of Light.", -1 }
};

static const Npc NPCS_NWCASTLE[] = {
    { 6, 8, 0, QFLAG_ASTOS_DEFEATED,
      "A dark presence waits in the north castle.",
      "The castle is quiet. Astos has fallen.", -1 }
};

static const Npc NPCS_PRAVOKA[] = {
    { 6, 8, 0, QFLAG_NONE,
      "Pirates trouble these waters. Buy supplies before you sail.",
      "The harbor is safe thanks to you.", -1 },
    { 4, 5, 1, QFLAG_NONE, "Supplies for the open sea!", NULL, 0 },
    { 8, 5, 2, QFLAG_NONE, "Black Magic tomes, level 2 only!", NULL, 1 }
};

static const Npc NPCS_ELFLAND[] = {
    { 6, 8, 0, QFLAG_NONE,
      "Elfland is the home of the pointed hats. Magic is cheap here.",
      "The elders nod in respect, Warrior of Light.", -1 },
    { 4, 5, 1, QFLAG_NONE, "Provisions for your quest!", NULL, 0 },
    { 8, 5, 2, QFLAG_NONE, "White Magic, level 3 tomes!", NULL, 1 },
    { 12, 5, 3, QFLAG_NONE, "White Magic, level 4 tomes!", NULL, 2 }
};

static const Npc NPCS_MELMOND[] = {
    { 6, 8, 0, QFLAG_NONE,
      "Melmond trades in weapons and armor for the brave.",
      "Melmond's forge burns for you, Warrior of Light.", -1 },
    { 4, 5, 1, QFLAG_NONE, "Provisions for the road!", NULL, 0 },
    { 8, 5, 2, QFLAG_NONE, "Steel and hide, finest in Melmond!", NULL, 1 },
    { 12, 5, 3, QFLAG_NONE, "Black Magic, level 5 tomes!", NULL, 2 }
};

static const Npc NPCS_CRESCENT[] = {
    { 6, 8, 0, QFLAG_NONE,
      "Crescent Lake hides old secrets beneath its waters.",
      "The lake stills at your approach.", -1 },
    { 4, 5, 1, QFLAG_NONE, "Supplies before the deep waters!", NULL, 0 },
    { 8, 5, 2, QFLAG_NONE, "Black Magic, level 6 tomes!", NULL, 1 }
};

static const Npc NPCS_ONRAC[] = {
    { 6, 8, 0, QFLAG_NONE,
      "Onrac clings to the northern cliff. Storms never rest here.",
      "Onrac's people trust the Warrior of Light.", -1 },
    { 4, 5, 1, QFLAG_NONE, "Supplies for storm and sea!", NULL, 0 },
    { 8, 5, 2, QFLAG_NONE, "Black Magic, level 7 tomes!", NULL, 1 }
};

static const Npc NPCS_GAIA[] = {
    { 6, 8, 0, QFLAG_NONE,
      "Gaia is the last town before the final trials.",
      "Gaia honors its defender.", -1 },
    { 4, 5, 1, QFLAG_NONE, "Last supplies before the end!", NULL, 0 },
    { 8, 5, 2, QFLAG_NONE, "Black Magic, level 7 tomes!", NULL, 1 },
    { 12, 5, 3, QFLAG_NONE, "Black Magic, level 8 tomes!", NULL, 2 }
};

static const Npc NPCS_LEFEIN[] = {
    { 6, 8, 0, QFLAG_HAS_AIRSHIP,
      "A hidden village. Only the trusted may enter.",
      "The villagers offer you the secrets of the sky.", -1 },
    { 8, 5, 1, QFLAG_NONE, "The final tomes of Black Magic!", NULL, 0 }
};

static const Npc NPCS_CARDIA[] = {
    { 6, 8, 0, QFLAG_ASTOS_DEFEATED,
      "The Cardia islands wait in silence.",
      "Bahamut stirring: \"Seek the Temple of Fiends, if you dare.\"", -1 }
};

static const Npc NPCS_CARAVAN[] = {
    { 6, 8, 0, QFLAG_NONE,
      "A wandering caravan sells provisions in the desert.",
      "The caravan master waves you onward.", -1 },
    { 8, 5, 1, QFLAG_NONE, "Provisions for the desert crossing!", NULL, 0 }
};

static const Npc NPCS_MATOYA[] = {
    { 6, 8, 0, QFLAG_NONE,
      "An old crone mutters of crystals and darkness.",
      "Matoya cackles: \"The crystals dim, Warrior of Light.\"", -1 }
};

static const Npc NPCS_DWARF[] = {
    { 6, 8, 0, QFLAG_HAS_LUTE,
      "Dwarves sulk here. They want something beautiful.",
      "The dwarves dance! \"Take the word PROCOLOPTERY!\"", -1 }
};

static const Npc NPCS_SARDA[] = {
    { 6, 8, 0, QFLAG_NONE,
      "Sarda's Cave echoes with old magic.",
      "The cave whispers: \"SARA\" — the Princess's name.", -1 }
};

/* ---- Town table (coords match src/core_world.c landmarks) ---- */

#define NPCS_COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

static const TownDef TOWN_TABLE[] = {
    { 0,  TILE_TOWN,  38, 40, "Coneria",        30,  40,  &SHOPS_CONERIA,  NPCS_COUNT(NPCS_CONERIA), NPCS_CONERIA, false },
    { 1,  TILE_CASTLE,38, 38, "Coneria Castle", 30,  40,  NULL,            NPCS_COUNT(NPCS_CASTLE),   NPCS_CASTLE,   false },
    { 2,  TILE_CASTLE,26, 48, "North Castle",   0,   0,   NULL,            NPCS_COUNT(NPCS_NWCASTLE), NPCS_NWCASTLE, false },
    { 3,  TILE_TOWN,  52, 37, "Pravoka",        50,  80,  &SHOPS_PRAVOKA,  NPCS_COUNT(NPCS_PRAVOKA),  NPCS_PRAVOKA,  false },
    { 4,  TILE_TOWN,  34, 55, "Elfland",        100, 200, &SHOPS_ELFLAND,  NPCS_COUNT(NPCS_ELFLAND),  NPCS_ELFLAND,  false },
    { 5,  TILE_TOWN,  20, 40, "Melmond",        100, 0,   &SHOPS_MELMOND,  NPCS_COUNT(NPCS_MELMOND),  NPCS_MELMOND,  false },
    { 6,  TILE_TOWN,  55, 54, "Crescent Lake",  200, 400, &SHOPS_CRESCENT, NPCS_COUNT(NPCS_CRESCENT), NPCS_CRESCENT, false },
    { 7,  TILE_TOWN,  15, 14, "Onrac",          300, 750, &SHOPS_ONRAC,    NPCS_COUNT(NPCS_ONRAC),    NPCS_ONRAC,    false },
    { 8,  TILE_TOWN,  55,  7, "Gaia",           500, 750, &SHOPS_GAIA,     NPCS_COUNT(NPCS_GAIA),     NPCS_GAIA,     false },
    { 9,  TILE_TOWN,  59, 24, "Lefein",         0,   0,   &SHOPS_LEFEIN,   NPCS_COUNT(NPCS_LEFEIN),   NPCS_LEFEIN,   false },
    { 10, TILE_TOWN,  25, 14, "Cardia",         0,   0,   NULL,            NPCS_COUNT(NPCS_CARDIA),   NPCS_CARDIA,   false },
    { 11, TILE_TOWN,   7, 12, "Desert Caravan", 0,   0,   &SHOPS_CARAVAN,  NPCS_COUNT(NPCS_CARAVAN),  NPCS_CARAVAN,  false },
    { 12, TILE_CAVE,  42, 29, "Matoya's Cave",  0,   0,   NULL,            NPCS_COUNT(NPCS_MATOYA),   NPCS_MATOYA,   true },
    { 13, TILE_CAVE,  27, 41, "Dwarf Cave",     0,   0,   NULL,            NPCS_COUNT(NPCS_DWARF),    NPCS_DWARF,    true },
    { 14, TILE_CAVE,   8, 46, "Sarda's Cave",   0,   0,   NULL,            NPCS_COUNT(NPCS_SARDA),    NPCS_SARDA,    true }
};

#define TOWN_TABLE_COUNT ((int)(sizeof(TOWN_TABLE) / sizeof(TOWN_TABLE[0])))

int town_count(void) { return TOWN_TABLE_COUNT; }

const TownDef *town_def(int index) {
    if (index < 0 || index >= TOWN_TABLE_COUNT) return NULL;
    return &TOWN_TABLE[index];
}

const TownDef *town_at(int wx, int wy) {
    for (int i = 0; i < TOWN_TABLE_COUNT; i++) {
        if (TOWN_TABLE[i].wx == wx && TOWN_TABLE[i].wy == wy) {
            return &TOWN_TABLE[i];
        }
    }
    return NULL;
}

/* =====================================================================
 * Section 2 — Interior lifecycle
 * ===================================================================== */

int interior_enter(InteriorState *st, const TownDef *def) {
    memset(st, 0, sizeof(*st));
    st->town_id  = def->town_id;
    st->npc_talk = -1;

    /* Perimeter walls, open floor inside. */
    for (int y = 0; y < TOWN_INTERIOR_H; y++) {
        for (int x = 0; x < TOWN_INTERIOR_W; x++) {
            bool wall = (x == 0 || x == TOWN_INTERIOR_W - 1 ||
                         y == 0 || y == TOWN_INTERIOR_H - 1);
            st->tiles[x][y] = wall ? TIT_WALL : TIT_FLOOR;
        }
    }

    /* Door in the bottom wall; the party starts one tile inside it. */
    st->door_x = 9;
    st->door_y = TOWN_INTERIOR_H - 1;
    st->tiles[st->door_x][st->door_y] = TIT_DOOR;
    st->px = st->door_x;
    st->py = st->door_y - 1;

    /* Shop counters (service tiles block movement). */
    if (def->shops != NULL) {
        int n = def->shops->count < MAX_SHOP_SPOTS ? def->shops->count
                                                   : MAX_SHOP_SPOTS;
        for (int i = 0; i < n; i++) {
            st->shops.spots[i] = def->shops->spots[i];
            st->tiles[def->shops->spots[i].x][def->shops->spots[i].y] = TIT_SHOP;
        }
        st->shops.count = n;
    }

    /* Inn / Clinic counters at fixed spots when the town offers them. */
    if (def->inn_price > 0)    st->tiles[4][10]  = TIT_INN;
    if (def->clinic_price > 0) st->tiles[8][10]  = TIT_CLINIC;

    /* NPCs (non-walkable tiles). */
    st->npc_count = def->npc_count < MAX_NPCS_PER_TOWN ? def->npc_count
                                                       : MAX_NPCS_PER_TOWN;
    for (int i = 0; i < st->npc_count; i++) {
        st->npcs[i] = def->npcs[i];
        st->tiles[def->npcs[i].x][def->npcs[i].y] = TIT_NPC;
    }

    /* One treasure chest per interior. */
    st->tiles[17][12] = TIT_CHEST;

    st->dialogue_open = false;
    st->shop_active   = false;
    st->shop_service  = SRV_NONE;
    st->message[0]    = '\0';

    return st->door_x | (st->door_y << 8);
}

bool interior_at_door(const InteriorState *st) {
    return st->px == st->door_x && st->py == st->door_y;
}

bool interior_move(InteriorState *st, int dx, int dy) {
    int nx = st->px + dx;
    int ny = st->py + dy;
    if (nx < 0 || nx >= TOWN_INTERIOR_W || ny < 0 || ny >= TOWN_INTERIOR_H)
        return false;

    InteriorTile t = st->tiles[nx][ny];
    if (t != TIT_FLOOR && t != TIT_DOOR && t != TIT_CHEST)
        return false; /* walls, NPCs, service counters block */

    st->px = nx;
    st->py = ny;
    st->message[0] = '\0';

    if (t == TIT_CHEST && !st->chest_taken) {
        st->chest_taken = true;
        snprintf(st->message, sizeof(st->message), "YOU OPENED A CHEST!");
    }
    return true;
}

bool interior_talk(InteriorState *st, const PartyState *ps, int x, int y) {
    for (int i = 0; i < st->npc_count; i++) {
        const Npc *n = &st->npcs[i];
        if (n->x != x || n->y != y) continue;

        /* Gated NPCs are invisible until their quest flag is set. */
        if (n->gate != QFLAG_NONE && !(ps->quest_flags & n->gate))
            return false;

        st->npc_talk = i;

        if (n->shop_at >= 0 && n->shop_at < st->shops.count) {
            /* A clerk opens its shop directly (NES style). */
            const ShopSpot *sp = &st->shops.spots[n->shop_at];
            shop_open(st, sp->service, sp->spell_level);
            return true;
        }

        const char *txt = (n->gate != QFLAG_NONE && n->text_gated != NULL)
                        ? n->text_gated : n->text;
        snprintf(st->dialogue_text, sizeof(st->dialogue_text), "%s", txt);
        st->dialogue_open = true;
        return true;
    }
    return false;
}

bool interior_dialogue_open(const InteriorState *st) {
    return st->dialogue_open;
}

void interior_dialogue_close(InteriorState *st) {
    st->dialogue_open = false;
    st->npc_talk      = -1;
    st->dialogue_text[0] = '\0';
}

/* =====================================================================
 * Section 3 — Inn & Clinic (bible Section 4 services)
 * ===================================================================== */

bool town_do_inn(PartyState *ps, int price) {
    if (price <= 0 || ps->gil < price) return false;
    ps->gil -= price;

    for (int i = 0; i < PARTY_SIZE; i++) {
        Hero *h = &ps->heroes[i];
        h->hp = h->max_hp;                 /* full heal (Dead stay Dead) */
        for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++)
            h->spell_slots[lv] = h->spell_slots_max[lv]; /* Vancian refill */
        /* NOTE: status bits untouched — the Inn never revives the Dead. */
    }
    return true;
}

bool town_do_clinic(PartyState *ps, int price) {
    if (price <= 0 || ps->gil < price) return false;
    ps->gil -= price;

    for (int i = 0; i < PARTY_SIZE; i++) {
        Hero *h = &ps->heroes[i];
        if (h->status & STATUS_DEAD) {     /* revive the KO'd */
            h->status &= ~STATUS_DEAD;
            h->hp = h->max_hp;
        }
        h->status = STATUS_NONE;           /* cure every ailment */
        /* NOTE: spell charges are NOT refilled at the Clinic. */
    }
    return true;
}

/* =====================================================================
 * Section 4 — Spell eligibility & Shops (bible Section 4 + magic prices)
 * ===================================================================== */

/* Derived caster school of a hero: base school first, promo second —
 * the same rule the level-up code uses (core_party.c). */
static SpellSchool hero_school(const Hero *h) {
    const ClassDef *cd = data_get_class(h->hero_class);
    return (cd->base_school != SCHOOL_NONE) ? cd->base_school
                                            : cd->promo_school;
}

static uint8_t hero_school_cap(const Hero *h) {
    const ClassDef *cd = data_get_class(h->hero_class);
    return (cd->base_school != SCHOOL_NONE) ? cd->base_max_lv
                                            : cd->promo_max_lv;
}

bool spell_class_ok(const Hero *h, int spell_id) {
    if (spell_id < 0 || spell_id >= SPELL_COUNT) return false;
    const SpellDef *sd = data_get_spell((SpellId)spell_id);
    SpellSchool school = hero_school(h);
    if (school == SCHOOL_NONE || sd->school != school) return false;
    if (sd->level < 1 || sd->level > hero_school_cap(h)) return false;
    return true;
}

static bool hero_know_spell(const Hero *h, SpellId sid) {
    for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++)
        for (int s = 0; s < MAX_SPELLS_PER_LV; s++)
            if (h->spells_known[lv][s] == (int)sid) return true;
    return false;
}

/* Learn `sid` for hero `h` (3-spell cap per level, 1 charge granted for a
 * brand-new level). Returns false when the hero already knows it or the
 * level's spellbook is full. */
static bool hero_learn_spell(Hero *h, SpellId sid) {
    if (hero_know_spell(h, sid)) return false;
    const SpellDef *sd = data_get_spell(sid);
    int lv = sd->level - 1;                 /* 0-based level index */
    if (lv < 0 || lv >= MAX_SPELL_LEVELS) return false;

    for (int s = 0; s < MAX_SPELLS_PER_LV; s++) {
        if (h->spells_known[lv][s] == SPELL_NONE) {
            h->spells_known[lv][s] = (int)sid;
            if (h->spell_slots_max[lv] == 0) {
                h->spell_slots_max[lv] = 1; /* new level: grant 1 charge */
                h->spell_slots[lv]     = 1;
            }
            return true;
        }
    }
    return false;                            /* all 3 slots of that level full */
}

/* ---- Shop session ---- */

void shop_open(InteriorState *st, ShopService service, int spell_level) {
    st->shop_active      = true;
    st->shop_service     = service;
    st->shop_spell_level = spell_level;
    st->shop_sel         = 0;
    st->shop_mode        = 0;
    st->message[0]       = '\0';
}

void shop_close(InteriorState *st) {
    st->shop_active      = false;
    st->shop_service     = SRV_NONE;
    st->shop_spell_level = 0;
    st->shop_sel         = 0;
    st->shop_mode        = 0;
}

#define SHOP_OFFER_CAP 64

typedef struct {
    int     count;
    ItemId  item[SHOP_OFFER_CAP];   /* consumable / gear offers   */
    SpellId spell[SHOP_OFFER_CAP];  /* magic offers (level-matched) */
} ShopOffers;

static void collect_offers(const InteriorState *st, ShopOffers *o) {
    o->count = 0;
    if (!st->shop_active) return;

    if (st->shop_service == SRV_MAGIC) {
        for (int s = 0; s < SPELL_COUNT && o->count < SHOP_OFFER_CAP; s++) {
            const SpellDef *sd = data_get_spell((SpellId)s);
            if (sd->level == st->shop_spell_level)
                o->spell[o->count++] = (SpellId)s;
        }
        return;
    }

    int lo, hi;
    if (st->shop_service == SRV_ITEM) {
        lo = ITEM_HEAL_POTION;  hi = ITEM_HOUSE;
    } else if (st->shop_service == SRV_WEAPON) {
        lo = 0;                 hi = ITEM_HEAL_POTION - 1; /* gear only */
    } else {
        return;                 /* SRV_NONE / SRV_INN / SRV_CLINIC: no offers */
    }

    for (int it = lo; it <= hi && o->count < SHOP_OFFER_CAP; it++) {
        const ItemDef *d = data_get_item((ItemId)it);
        if (d->price == 0) continue;                 /* chest-only / quest item */
        if (st->shop_service == SRV_WEAPON) {
            if (d->kind != KIND_WEAPON && d->kind != KIND_ARMOR &&
                d->kind != KIND_SHIELD && d->kind != KIND_HELM &&
                d->kind != KIND_GLOVES) continue;
        }
        o->item[o->count++] = (ItemId)it;
    }
}

int shop_offer_count(const InteriorState *st) {
    ShopOffers o;
    collect_offers(st, &o);
    return o.count;
}

int shop_offer_price(const InteriorState *st, int i) {
    ShopOffers o;
    collect_offers(st, &o);
    if (i < 0 || i >= o.count) return 0;
    if (st->shop_service == SRV_MAGIC)
        return data_get_spell(o.spell[i])->base_price;
    return data_get_item(o.item[i])->price;
}

const char *shop_offer_name(const InteriorState *st, int i) {
    ShopOffers o;
    collect_offers(st, &o);
    if (i < 0 || i >= o.count) return NULL;
    if (st->shop_service == SRV_MAGIC)
        return data_get_spell(o.spell[i])->name;
    return data_get_item(o.item[i])->name;
}

/* Map a gear ItemKind to its party_equip slot (0..4). -1 when not gear. */
static int gear_slot(ItemKind k) {
    switch (k) {
    case KIND_WEAPON: return 0;
    case KIND_ARMOR:  return 1;
    case KIND_SHIELD: return 2;
    case KIND_HELM:   return 3;
    case KIND_GLOVES: return 4;
    default:          return -1;
    }
}

bool shop_buy(InteriorState *st, PartyState *ps, int i) {
    ShopOffers o;
    collect_offers(st, &o);
    if (!st->shop_active || i < 0 || i >= o.count) return false;

    int price = 0;
    if (st->shop_service == SRV_MAGIC) price = data_get_spell(o.spell[i])->base_price;
    else                               price = data_get_item(o.item[i])->price;

    if (ps->gil < price) {
        snprintf(st->message, sizeof(st->message), "Not enough gil!");
        return false;
    }

    if (st->shop_service == SRV_MAGIC) {
        SpellId sid = o.spell[i];
        /* Learn by the first eligible hero. */
        for (int h = 0; h < PARTY_SIZE; h++) {
            if (!spell_class_ok(&ps->heroes[h], (int)sid)) continue;
            if (hero_learn_spell(&ps->heroes[h], sid)) {
                ps->gil -= price;
                snprintf(st->message, sizeof(st->message), "Learned %s!",
                         data_get_spell(sid)->name);
                return true;
            }
        }
        snprintf(st->message, sizeof(st->message), "No one can learn it!");
        return false;
    }

    const ItemDef *d = data_get_item(o.item[i]);
    int slot = gear_slot(d->kind);
    if (slot >= 0) {
        /* Gear: stock into the first hero whose slot accepts it. */
        for (int h = 0; h < PARTY_SIZE; h++) {
            if (party_equip(&ps->heroes[h], slot, o.item[i])) {
                ps->gil -= price;
                snprintf(st->message, sizeof(st->message), "Bought %s!", d->name);
                return true;
            }
        }
        snprintf(st->message, sizeof(st->message), "No one can use it!");
        return false;
    }

    /* Consumable: stack into the party inventory. */
    int idx = (int)o.item[i] - ITEM_HEAL_POTION;
    if (idx < 0 || idx >= 8) return false;
    ps->consumables[idx]++;
    ps->gil -= price;
    snprintf(st->message, sizeof(st->message), "Bought %s!", d->name);
    return true;
}

bool shop_sell(InteriorState *st, PartyState *ps, int item) {
    if (!st->shop_active) return false;
    if (item < ITEM_HEAL_POTION || item > ITEM_HOUSE) return false;
    int idx = item - ITEM_HEAL_POTION;
    if (ps->consumables[idx] <= 0) return false;

    int price = data_get_item((ItemId)item)->price;
    ps->consumables[idx]--;
    ps->gil += price / 2;                       /* half price sell-back */
    snprintf(st->message, sizeof(st->message), "Sold for %d gil.", price / 2);
    return true;
}