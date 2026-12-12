#include "core_data.h"

/* =====================================================================
 * Section 1 — Classes (6 starters + 6 promotions).
 * Stats per GAME_DESIGN_BIBLE.md Section 1 table (lines 14-19).
 * promo_*  = spell access granted by the promotion.
 * base_*   = spell access of the starter class (starters only).
 * ===================================================================== */
static const ClassDef g_classes[DATA_CLASS_COUNT] = {
    /* id, promoted, hp, str, agi, int, vit, luck, hit+/lv, mdef+/lv,
     * promo school/lv/charges, base school/lv/charges */
    { CLASS_FIGHTER, CLASS_KNIGHT, 35, 20, 5, 1, 10, 5, 10, 3, 15, 3,
      SCHOOL_WHITE, 3, 4, SCHOOL_NONE, 0, 0 },
    { CLASS_THIEF, CLASS_NINJA, 30, 5, 10, 5, 5, 15, 5, 2, 15, 2,
      SCHOOL_BLACK, 4, 4, SCHOOL_NONE, 0, 0 },
    { CLASS_BLACK_BELT, CLASS_MASTER, 33, 5, 5, 5, 20, 5, 5, 3, 10, 4,
      SCHOOL_NONE, 0, 0, SCHOOL_NONE, 0, 0 },
    { CLASS_RED_MAGE, CLASS_RED_WIZARD, 30, 10, 10, 10, 5, 5, 7, 2, 20, 2,
      SCHOOL_WHITE, 7, 7, SCHOOL_WHITE, 5, 5 },
    { CLASS_WHITE_MAGE, CLASS_WHITE_WIZARD, 28, 5, 5, 15, 10, 5, 5, 1, 20, 2,
      SCHOOL_WHITE, 8, 9, SCHOOL_WHITE, 7, 7 },
    { CLASS_BLACK_MAGE, CLASS_BLACK_WIZARD, 25, 1, 10, 20, 1, 10, 5, 1, 20, 2,
      SCHOOL_BLACK, 8, 9, SCHOOL_BLACK, 7, 7 },
    /* Promoted classes: no further promotion; spell access via promo_*. */
    { CLASS_KNIGHT, CLASS_COUNT, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      SCHOOL_WHITE, 3, 4, SCHOOL_NONE, 0, 0 },
    { CLASS_NINJA, CLASS_COUNT, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      SCHOOL_BLACK, 4, 4, SCHOOL_NONE, 0, 0 },
    { CLASS_MASTER, CLASS_COUNT, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      SCHOOL_NONE, 0, 0, SCHOOL_NONE, 0, 0 },
    { CLASS_RED_WIZARD, CLASS_COUNT, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      SCHOOL_WHITE, 7, 7, SCHOOL_NONE, 0, 0 },
    { CLASS_WHITE_WIZARD, CLASS_COUNT, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      SCHOOL_WHITE, 8, 9, SCHOOL_NONE, 0, 0 },
    { CLASS_BLACK_WIZARD, CLASS_COUNT, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      SCHOOL_BLACK, 8, 9, SCHOOL_NONE, 0, 0 },
};

const ClassDef *data_get_class(HeroClass cls) {
    if (cls < CLASS_FIGHTER || cls >= CLASS_COUNT) {
        return &g_classes[CLASS_FIGHTER];
    }
    return &g_classes[cls];
}

/* =====================================================================
 * Section 3 — Vancian Spell Catalog (24 White + 24 Black).
 * Prices by level: L1=100 L2=400 L3=1500 L4=4000 L5=8000 L6=20000
 *                  L7=45000 L8=60000.
 * power = base effect magnitude; accuracy = spell hit bonus (0 = auto).
 * ===================================================================== */
#define P_L1 100u
#define P_L2 400u
#define P_L3 1500u
#define P_L4 4000u
#define P_L5 8000u
#define P_L6 20000u
#define P_L7 45000u
#define P_L8 60000u

static const SpellDef g_spells[DATA_SPELL_COUNT] = {
    /* ---- White Magic (28) ---- */
    /* id, name, school, lv, price, power, acc, effect, elem, eff2,
     * heals, party, field_only, cures_status */
    { SPELL_CURE, "CURE", SCHOOL_WHITE, 1, P_L1, 16, 0, 0, ELEM_NONE, 0,
      true, false, false, false },
    { SPELL_HARM, "HARM", SCHOOL_WHITE, 1, P_L1, 20, 24, 0, ELEM_DIA, 0,
      false, false, false, false },
    { SPELL_RUSE, "RUSE", SCHOOL_WHITE, 1, P_L1, 80, 0, 0, ELEM_NONE, 0,
      false, false, false, false },
    { SPELL_FOG, "FOG", SCHOOL_WHITE, 1, P_L1, 8, 0, 0, ELEM_NONE, 0,
      false, false, false, false },
    { SPELL_LAMP, "LAMP", SCHOOL_WHITE, 2, P_L2, 0, 0, STATUS_DARK, ELEM_NONE, 0,
      false, false, false, true },
    { SPELL_MUTE, "MUTE", SCHOOL_WHITE, 2, P_L2, 0, 64, STATUS_MUTE, ELEM_NONE, 0,
      false, true, false, false },
    { SPELL_ALIT, "ALIT", SCHOOL_WHITE, 2, P_L2, ELEM_LIT, 0, 0, ELEM_NONE, 0,
      false, true, false, false },
    { SPELL_INVS, "INVS", SCHOOL_WHITE, 2, P_L2, 40, 0, 0, ELEM_NONE, 0,
      false, false, false, false },
    { SPELL_CUR2, "CUR2", SCHOOL_WHITE, 3, P_L3, 33, 0, 0, ELEM_NONE, 0,
      true, false, false, false },
    { SPELL_HRM2, "HRM2", SCHOOL_WHITE, 3, P_L3, 40, 24, 0, ELEM_DIA, 0,
      false, false, false, false },
    { SPELL_AFIR, "AFIR", SCHOOL_WHITE, 3, P_L3, ELEM_FIRE, 0, 0, ELEM_NONE, 0,
      false, true, false, false },
    { SPELL_HEAL, "HEAL", SCHOOL_WHITE, 3, P_L3, 12, 0, 0, ELEM_NONE, 0,
      true, true, false, false },
    { SPELL_PURE, "PURE", SCHOOL_WHITE, 4, P_L4, 0, 0, STATUS_POISON, ELEM_NONE, 0,
      false, false, false, true },
    { SPELL_AICE, "AICE", SCHOOL_WHITE, 4, P_L4, ELEM_ICE, 0, 0, ELEM_NONE, 0,
      false, true, false, false },
    { SPELL_AMUT, "AMUT", SCHOOL_WHITE, 4, P_L4, 0, 0, STATUS_MUTE, ELEM_NONE, 0,
      false, false, false, true },
    { SPELL_CUR3, "CUR3", SCHOOL_WHITE, 5, P_L5, 66, 0, 0, ELEM_NONE, 0,
      true, false, false, false },
    { SPELL_LIFE, "LIFE", SCHOOL_WHITE, 5, P_L5, 0, 0, STATUS_DEAD, ELEM_NONE, 0,
      false, false, false, true },
    { SPELL_HEL2, "HEL2", SCHOOL_WHITE, 5, P_L5, 24, 0, 0, ELEM_NONE, 0,
      true, true, false, false },
    { SPELL_SOFT, "SOFT", SCHOOL_WHITE, 6, P_L6, 0, 0, STATUS_STONE, ELEM_NONE, 0,
      false, false, false, true },
    { SPELL_EXIT, "EXIT", SCHOOL_WHITE, 6, P_L6, 0, 0, 0, ELEM_NONE, 0,
      false, true, true, false },
    { SPELL_FOG2, "FOG2", SCHOOL_WHITE, 6, P_L6, 12, 0, 0, ELEM_NONE, 0,
      false, true, false, false },
    { SPELL_INV2, "INV2", SCHOOL_WHITE, 6, P_L6, 40, 0, 0, ELEM_NONE, 0,
      false, true, false, false },
    { SPELL_CUR4, "CUR4", SCHOOL_WHITE, 7, P_L7, 0, 0, 0, ELEM_NONE, 0,
      true, false, false, true },
    { SPELL_HEL3, "HEL3", SCHOOL_WHITE, 7, P_L7, 48, 0, 0, ELEM_NONE, 0,
      true, true, false, false },
    { SPELL_ARUB, "ARUB", SCHOOL_WHITE, 7, P_L7, ELEM_DEATH, 0, 0, ELEM_NONE, 0,
      false, true, false, false },
    { SPELL_LIF2, "LIF2", SCHOOL_WHITE, 8, P_L8, 0, 0, STATUS_DEAD, ELEM_NONE, 0,
      false, false, false, true },
    { SPELL_FADE, "FADE", SCHOOL_WHITE, 8, P_L8, 80, 107, 0, ELEM_NONE, 0,
      false, true, false, false },
    { SPELL_WALL, "WALL", SCHOOL_WHITE, 8, P_L8, 0, 0, 0, ELEM_NONE, 0,
      false, false, false, false },

    /* ---- Black Magic (27) ---- */
    { SPELL_FIRE, "FIRE", SCHOOL_BLACK, 1, P_L1, 10, 24, 0, ELEM_FIRE, 0,
      false, false, false, false },
    { SPELL_LIT, "LIT", SCHOOL_BLACK, 1, P_L1, 10, 24, 0, ELEM_LIT, 0,
      false, false, false, false },
    { SPELL_SLEP, "SLEP", SCHOOL_BLACK, 1, P_L1, 0, 24, STATUS_SLEEP, ELEM_NONE, 0,
      false, true, false, false },
    { SPELL_ICE, "ICE", SCHOOL_BLACK, 2, P_L2, 20, 24, 0, ELEM_ICE, 0,
      false, false, false, false },
    { SPELL_DARK, "DARK", SCHOOL_BLACK, 2, P_L2, 0, 24, STATUS_DARK, ELEM_NONE, 0,
      false, true, false, false },
    { SPELL_TMPR, "TMPR", SCHOOL_BLACK, 2, P_L2, 14, 0, 0, ELEM_NONE, 0,
      false, false, false, false },
    { SPELL_SLOW, "SLOW", SCHOOL_BLACK, 2, P_L2, 0, 64, 0, ELEM_NONE, 0,
      false, true, false, false },
    { SPELL_FIR2, "FIR2", SCHOOL_BLACK, 3, P_L3, 30, 24, 0, ELEM_FIRE, 0,
      false, true, false, false },
    { SPELL_LIT2, "LIT2", SCHOOL_BLACK, 3, P_L3, 30, 24, 0, ELEM_LIT, 0,
      false, true, false, false },
    { SPELL_HOLD, "HOLD", SCHOOL_BLACK, 3, P_L3, 0, 64, STATUS_STUN, ELEM_NONE, 0,
      false, false, false, false },
    { SPELL_FAST, "FAST", SCHOOL_BLACK, 4, P_L4, 2, 0, 0, ELEM_NONE, 0,
      false, false, false, false },
    { SPELL_ICE2, "ICE2", SCHOOL_BLACK, 4, P_L4, 40, 24, 0, ELEM_ICE, 0,
      false, true, false, false },
    { SPELL_CONF, "CONF", SCHOOL_BLACK, 4, P_L4, 0, 40, STATUS_CONF, ELEM_NONE, 0,
      false, true, false, false },
    { SPELL_FIR3, "FIR3", SCHOOL_BLACK, 5, P_L5, 50, 24, 0, ELEM_FIRE, 0,
      false, true, false, false },
    { SPELL_BANE, "BANE", SCHOOL_BLACK, 5, P_L5, 0, 24, STATUS_POISON, ELEM_NONE, 0,
      false, true, false, false },
    { SPELL_WARP, "WARP", SCHOOL_BLACK, 5, P_L5, 0, 0, 0, ELEM_NONE, 0,
      false, true, true, false },
    { SPELL_LIT3, "LIT3", SCHOOL_BLACK, 6, P_L6, 60, 24, 0, ELEM_LIT, 0,
      false, true, false, false },
    { SPELL_QAKE, "QAKE", SCHOOL_BLACK, 6, P_L6, 0, 24, STATUS_DEAD, ELEM_EARTH, 0,
      false, true, false, false },
    { SPELL_RUB, "RUB", SCHOOL_BLACK, 6, P_L6, 0, 24, STATUS_DEAD, ELEM_DEATH, 0,
      false, false, false, false },
    { SPELL_STUN, "STUN", SCHOOL_BLACK, 6, P_L6, 0, 0, STATUS_STUN, ELEM_NONE, 0,
      false, false, false, false },
    { SPELL_ICE3, "ICE3", SCHOOL_BLACK, 7, P_L7, 70, 24, 0, ELEM_ICE, 0,
      false, true, false, false },
    { SPELL_BRAK, "BRAK", SCHOOL_BLACK, 7, P_L7, 0, 24, STATUS_STONE, ELEM_NONE, 0,
      false, false, false, false },
    { SPELL_SABR, "SABR", SCHOOL_BLACK, 7, P_L7, 16, 0, 0, ELEM_NONE, 10,
      false, false, false, false },
    { SPELL_NUKE, "NUKE", SCHOOL_BLACK, 8, P_L8, 100, 107, 0, ELEM_NONE, 0,
      false, true, false, false },
    { SPELL_STOP, "STOP", SCHOOL_BLACK, 8, P_L8, 0, 48, STATUS_STUN, ELEM_NONE, 0,
      false, true, false, false },
    { SPELL_ZAP, "ZAP!", SCHOOL_BLACK, 8, P_L8, 0, 24, STATUS_DEAD, ELEM_TIME, 0,
      false, true, false, false },
    { SPELL_XXXX, "XXXX", SCHOOL_BLACK, 8, P_L8, 0, 0, STATUS_DEAD, ELEM_NONE, 0,
      false, false, false, false },
};

const SpellDef *data_get_spell(SpellId id) {
    if (id < SPELL_CURE || id >= SPELL_COUNT) {
        return &g_spells[SPELL_CURE];
    }
    return &g_spells[id];
}

/* =====================================================================
 * Section 4 — Items. Weapons (dmg/hit/crit/price), armor (abs/eva_pen),
 * shields/helms/hands, consumables, key items.
 * ===================================================================== */
static const ItemDef g_items[DATA_ITEM_COUNT] = {
    /* ---- Weapons: id, name, kind, price, atk_pow, atk_hit, atk_crit,
     *      abs, evade_pen, elem_res, heal_hp, heal_mp, cures, full, save ---- */
    { ITEM_WOODEN_STAFF, "Wooden Staff", KIND_WEAPON, 5, 6, 0, 5, 0,0,0, 0,0, false,false,false },
    { ITEM_SMALL_KNIFE, "Small Knife", KIND_WEAPON, 5, 5, 10, 5, 0,0,0, 0,0, false,false,false },
    { ITEM_RAPIER, "Rapier", KIND_WEAPON, 10, 9, 10, 5, 0,0,0, 0,0, false,false,false },
    { ITEM_WOODEN_NUNCHUCK, "Wooden Nunchuck", KIND_WEAPON, 10, 12, 0, 5, 0,0,0, 0,0, false,false,false },
    { ITEM_SCIMTAR, "Scimtar", KIND_WEAPON, 200, 10, 10, 5, 0,0,0, 0,0, false,false,false },
    { ITEM_SHORT_SWORD, "Short Sword", KIND_WEAPON, 550, 15, 10, 5, 0,0,0, 0,0, false,false,false },
    { ITEM_IRON_HAMMER, "Iron Hammer", KIND_WEAPON, 10, 9, 0, 5, 0,0,0, 0,0, false,false,false },
    { ITEM_SILVER_KNIFE, "Silver Knife", KIND_WEAPON, 800, 10, 15, 10, 0,0,0, 0,0, false,false,false },
    { ITEM_SILVER_SWORD, "Silver Sword", KIND_WEAPON, 4000, 23, 15, 10, 0,0,0, 0,0, false,false,false },
    { ITEM_SILVER_AXE, "Silver Axe", KIND_WEAPON, 4500, 25, 10, 10, 0,0,0, 0,0, false,false,false },
    { ITEM_FLAME_SWORD, "Flame Sword", KIND_WEAPON, 0, 26, 20, 10, 0,0,0, 0,0, false,false,false },
    { ITEM_ICE_SWORD, "Ice Sword", KIND_WEAPON, 0, 29, 25, 10, 0,0,0, 0,0, false,false,false },
    { ITEM_SUN_SWORD, "Sun Sword", KIND_WEAPON, 0, 32, 30, 15, 0,0,0, 0,0, false,false,false },
    { ITEM_KATANA, "Katana", KIND_WEAPON, 0, 33, 35, 30, 0,0,0, 0,0, false,false,false },
    { ITEM_DEFENSE, "Defense", KIND_WEAPON, 0, 30, 35, 15, 0,0,0, 0,0, false,false,false },
    { ITEM_EXCALIBUR, "Excalibur", KIND_WEAPON, 0, 45, 35, 20, 0,0,0, 0,0, false,false,false },
    { ITEM_MASAMUNE, "Masamune", KIND_WEAPON, 0, 56, 35, 40, 0,0,0, 0,0, false,false,false },

    /* ---- Body Armor: abs / eva_pen / price ---- */
    { ITEM_CLOTH, "Cloth", KIND_ARMOR, 10, 0,0,0, 1, 2, 0, 0,0, false,false,false },
    { ITEM_WOODEN_ARMOR, "Wooden Armor", KIND_ARMOR, 50, 0,0,0, 4, 8, 0, 0,0, false,false,false },
    { ITEM_CHAIN_ARMOR, "Chain Mail", KIND_ARMOR, 80, 0,0,0, 15, 15, 0, 0,0, false,false,false },
    { ITEM_IRON_ARMOR, "Iron Armor", KIND_ARMOR, 800, 0,0,0, 24, 23, 0, 0,0, false,false,false },
    { ITEM_SILVER_ARMOR, "Silver Armor", KIND_ARMOR, 7500, 0,0,0, 18, 8, 0, 0,0, false,false,false },
    { ITEM_COPPER_BRACELET, "Copper Bracelet", KIND_ARMOR, 1000, 0,0,0, 4, 1, 0, 0,0, false,false,false },
    { ITEM_SILVER_BRACELET, "Silver Bracelet", KIND_ARMOR, 5000, 0,0,0, 15, 1, 0, 0,0, false,false,false },
    { ITEM_GOLD_BRACELET, "Gold Bracelet", KIND_ARMOR, 50000, 0,0,0, 24, 1, 0, 0,0, false,false,false },
    { ITEM_OPAL_BRACELET, "Opal Bracelet", KIND_ARMOR, 65000, 0,0,0, 34, 1, 0, 0,0, false,false,false },
    { ITEM_FLAME_ARMOR, "Flame Armor", KIND_ARMOR, 0, 0,0,0, 34, 10, ELEM_ICE, 0,0, false,false,false },
    { ITEM_ICE_ARMOR, "Ice Armor", KIND_ARMOR, 0, 0,0,0, 34, 10, ELEM_FIRE, 0,0, false,false,false },
    { ITEM_OPAL_ARMOR, "Opal Armor", KIND_ARMOR, 0, 0,0,0, 42, 10, ELEM_LIT, 0,0, false,false,false },
    { ITEM_DRAGON_ARMOR, "Dragon Armor", KIND_ARMOR, 0, 0,0,0, 42, 10,
      (uint16_t)(ELEM_FIRE | ELEM_ICE | ELEM_LIT), 0,0, false,false,false },

    /* ---- Shields: abs / price ---- */
    { ITEM_WOODEN_SHIELD, "Wooden Shield", KIND_SHIELD, 15, 0,0,0, 2, 0, 0, 0,0, false,false,false },
    { ITEM_IRON_SHIELD, "Iron Shield", KIND_SHIELD, 100, 0,0,0, 4, 0, 0, 0,0, false,false,false },
    { ITEM_SILVER_SHIELD, "Silver Shield", KIND_SHIELD, 2500, 0,0,0, 8, 0, 0, 0,0, false,false,false },
    { ITEM_OPAL_SHIELD, "Opal Shield", KIND_SHIELD, 0, 0,0,0, 16, 0, 0, 0,0, false,false,false },
    { ITEM_AEGIS, "Aegis", KIND_SHIELD, 0, 0,0,0, 16, 0,
      (uint16_t)(ELEM_POISON | ELEM_DEATH), 0,0, false,false,false },

    /* ---- Helms: abs / eva_pen / price ---- */
    { ITEM_CAP, "Cap", KIND_HELM, 80, 0,0,0, 1, 1, 0, 0,0, false,false,false },
    { ITEM_IRON_HELM, "Iron Helm", KIND_HELM, 450, 0,0,0, 5, 3, 0, 0,0, false,false,false },
    { ITEM_OPAL_HELM, "Opal Helm", KIND_HELM, 0, 0,0,0, 8, 3, 0, 0,0, false,false,false },
    { ITEM_RIBBON, "Ribbon", KIND_HELM, 0, 0,0,0, 1, 1,
      (uint16_t)(ELEM_FIRE|ELEM_ICE|ELEM_LIT|ELEM_EARTH|ELEM_POISON|ELEM_DEATH|ELEM_STATUS|ELEM_TIME),
      0,0, false,false,false },

    /* ---- Hands: abs / eva_pen / price ---- */
    { ITEM_GLOVES, "Gloves", KIND_GLOVES, 60, 0,0,0, 1, 1, 0, 0,0, false,false,false },
    { ITEM_PRO_RING, "ProRing", KIND_GLOVES, 20000, 0,0,0, 8, 1, ELEM_DEATH, 0,0, false,false,false },

    /* ---- Consumables: heal_hp / heal_mp / flags ---- */
    { ITEM_HEAL_POTION, "HEAL", KIND_CONSUMABLE, 60, 0,0,0, 0,0,0, 30,0, false,false,false },
    { ITEM_PURE_DROP, "PURE", KIND_CONSUMABLE, 75, 0,0,0, 0,0,0, 0,0, true,false,false },
    { ITEM_SOFT, "SOFT", KIND_CONSUMABLE, 800, 0,0,0, 0,0,0, 0,0, true,false,false },
    { ITEM_TENT, "TENT", KIND_CONSUMABLE, 75, 0,0,0, 0,0,0, 30,0, false,false,true },
    { ITEM_CABIN, "CABIN", KIND_CONSUMABLE, 250, 0,0,0, 0,0,0, 120,0, false,false,true },
    { ITEM_HOUSE, "HOUSE", KIND_CONSUMABLE, 3000, 0,0,0, 0,0,0, 0,0, false,true,true },

    /* ---- Key Items (price 0 = quest-only) ---- */
    { ITEM_LUTE, "Lute", KIND_KEY, 0, 0,0,0, 0,0,0, 0,0, false,false,false },
    { ITEM_CROWN, "Crown", KIND_KEY, 0, 0,0,0, 0,0,0, 0,0, false,false,false },
    { ITEM_CRYSTAL, "Crystal", KIND_KEY, 0, 0,0,0, 0,0,0, 0,0, false,false,false },
    { ITEM_HERB, "Herb", KIND_KEY, 0, 0,0,0, 0,0,0, 0,0, false,false,false },
    { ITEM_MYSTIC_KEY, "Mystic Key", KIND_KEY, 0, 0,0,0, 0,0,0, 0,0, false,false,false },
    { ITEM_TNT, "TNT", KIND_KEY, 0, 0,0,0, 0,0,0, 0,0, false,false,false },
    { ITEM_RUBY, "Ruby", KIND_KEY, 0, 0,0,0, 0,0,0, 0,0, false,false,false },
    { ITEM_ROD, "Rod", KIND_KEY, 0, 0,0,0, 0,0,0, 0,0, false,false,false },
    { ITEM_FLOATER, "Floater", KIND_KEY, 0, 0,0,0, 0,0,0, 0,0, false,false,false },
    { ITEM_RAT_TAIL, "Rat's Tail", KIND_KEY, 0, 0,0,0, 0,0,0, 0,0, false,false,false },
    { ITEM_BOTTLE, "Bottle", KIND_KEY, 50000, 0,0,0, 0,0,0, 0,0, false,false,false },
    { ITEM_OXYALE, "Oxyale", KIND_KEY, 0, 0,0,0, 0,0,0, 0,0, false,false,false },
    { ITEM_SLAB, "Slab", KIND_KEY, 0, 0,0,0, 0,0,0, 0,0, false,false,false },
    { ITEM_CHIME, "Chime", KIND_KEY, 0, 0,0,0, 0,0,0, 0,0, false,false,false },
    { ITEM_CUBE, "Cube", KIND_KEY, 0, 0,0,0, 0,0,0, 0,0, false,false,false },
};

const ItemDef *data_get_item(ItemId id) {
    if (id < ITEM_WOODEN_STAFF || id >= ITEM_KEY_COUNT) {
        return &g_items[ITEM_WOODEN_STAFF];
    }
    return &g_items[id];
}

/* =====================================================================
 * Section 7 — Regular Enemies (20 across 3 tiers).
 * Stats per GAME_DESIGN_BIBLE.md Section 7 table (lines 240-261).
 * agi/intel/luck are derived from tier (not listed in the bible table).
 * ===================================================================== */
static const EnemyDef g_enemies[DATA_ENEMY_COUNT] = {
    /* id, name, hp, str, hits, agi, intel, vit, luck, exp, gil,
     * elem_res, elem_weak, status_imm, drop_id, drop_chance */
    /* ---- Tier 1 (Coneria / Pravoka / Elfland) ---- */
    { ENEMY_IMP, "Imp", 8, 4, 1, 7, 6, 4, 6, 6, 6,
      ELEM_NONE, ELEM_NONE, STATUS_NONE, ITEM_NONE, 0 },
    { ENEMY_WOLF, "Wolf", 20, 8, 1, 10, 5, 0, 6, 24, 6,
      ELEM_NONE, ELEM_NONE, STATUS_NONE, ITEM_NONE, 0 },
    { ENEMY_BONE, "Bone", 10, 10, 1, 8, 6, 0, 4, 9, 3,
      ELEM_NONE, (uint16_t)(ELEM_FIRE | ELEM_DIA), STATUS_POISON, ITEM_NONE, 0 },
    { ENEMY_PIRATE, "Pirate", 6, 8, 1, 10, 8, 0, 10, 40, 40,
      ELEM_NONE, ELEM_NONE, STATUS_NONE, ITEM_NONE, 0 },
    { ENEMY_CREEP, "Creep", 56, 17, 1, 12, 10, 8, 8, 63, 15,
      ELEM_NONE, ELEM_FIRE, STATUS_NONE, ITEM_NONE, 0 },
    { ENEMY_MAD_PONY, "Mad Pony", 64, 10, 2, 14, 8, 2, 8, 63, 15,
      ELEM_NONE, ELEM_NONE, STATUS_NONE, ITEM_NONE, 0 },

    /* ---- Tier 2 (Ocean / Marsh / Earth / Volcano) ---- */
    { ENEMY_SAHAG, "Sahag", 28, 10, 1, 12, 8, 4, 8, 30, 30,
      ELEM_NONE, ELEM_LIT, STATUS_NONE, ITEM_NONE, 0 },
    { ENEMY_SHARK, "Shark", 120, 22, 1, 16, 8, 0, 10, 267, 66,
      ELEM_NONE, ELEM_LIT, STATUS_NONE, ITEM_NONE, 0 },
    { ENEMY_OGRE, "Ogre", 100, 18, 1, 12, 10, 10, 12, 195, 195,
      ELEM_NONE, ELEM_NONE, STATUS_NONE, ITEM_NONE, 0 },
    { ENEMY_SHADOW, "Shadow", 50, 10, 1, 14, 12, 0, 10, 90, 45,
      ELEM_NONE, (uint16_t)(ELEM_FIRE | ELEM_DIA), STATUS_NONE, ITEM_NONE, 0 },
    { ENEMY_GHOUL, "Ghoul", 48, 8, 3, 12, 12, 6, 10, 93, 50,
      ELEM_NONE, (uint16_t)(ELEM_FIRE | ELEM_DIA), STATUS_NONE, ITEM_NONE, 0 },
    { ENEMY_WIZARD, "Wizard", 84, 30, 2, 16, 20, 16, 12, 276, 300,
      ELEM_NONE, ELEM_NONE, STATUS_NONE, ITEM_NONE, 0 },
    { ENEMY_EARTH, "Earth Guardian", 288, 66, 1, 14, 14, 20, 16, 1536, 768,
      ELEM_NONE, ELEM_FIRE, STATUS_NONE, ITEM_NONE, 0 },
    { ENEMY_FIRE, "Fire", 276, 50, 1, 16, 16, 20, 16, 1620, 800,
      ELEM_FIRE, ELEM_ICE, STATUS_NONE, ITEM_NONE, 0 },
    { ENEMY_RED_GIANT, "Red Giant", 300, 73, 1, 14, 14, 20, 18, 1506, 1506,
      ELEM_NONE, ELEM_ICE, STATUS_NONE, ITEM_NONE, 0 },

    /* ---- Tier 3 (Ice Cave / Sky / Ordeal) ---- */
    { ENEMY_SORCERER, "Sorcerer", 112, 1, 3, 18, 24, 12, 14, 822, 999,
      ELEM_NONE, ELEM_NONE, STATUS_NONE, ITEM_NONE, 0 },
    { ENEMY_FROST_DRAGON, "Frost Dragon", 200, 53, 1, 18, 18, 32, 20, 1701, 2000,
      ELEM_ICE, ELEM_FIRE, STATUS_NONE, ITEM_NONE, 0 },
    { ENEMY_BLUE_DRAGON, "Blue Dragon", 454, 92, 1, 20, 20, 20, 22, 3274, 2000,
      ELEM_NONE, ELEM_LIT, STATUS_NONE, ITEM_NONE, 0 },
    { ENEMY_GAS_DRAGON, "Gas Dragon", 352, 72, 1, 20, 20, 16, 24, 4068, 5000,
      ELEM_NONE, ELEM_ICE, STATUS_POISON, ITEM_NONE, 0 },
    { ENEMY_WAR_MECH, "War Mech", 1000, 128, 2, 22, 22, 80, 26, 32000, 32000,
      (uint16_t)(ELEM_FIRE|ELEM_ICE|ELEM_LIT|ELEM_EARTH|ELEM_POISON|ELEM_DEATH|ELEM_STATUS|ELEM_TIME|ELEM_DIA),
      ELEM_NONE, STATUS_NONE, ITEM_NONE, 0 },
};

const EnemyDef *data_get_enemy(EnemyId id) {
    if (id < ENEMY_IMP || id >= ENEMY_COUNT) {
        return &g_enemies[ENEMY_IMP];
    }
    return &g_enemies[id];
}

/* =====================================================================
 * Section 7 — Bosses (12 NES bosses + the Eye as 13th).
 * Stats per GAME_DESIGN_BIBLE.md Section 7 boss table (lines 263-277).
 * The Eye (Ice Cave B2, quest step 17) has no listed stats; designed to
 * fit progression between Kary(1) and Tiamat(1).
 * spell_ids: unused slots left 0 (SPELL_CURE); AI reads only spell_count.
 * ===================================================================== */
static const BossDef g_bosses[DATA_BOSS_COUNT] = {
    /* id, name, hp, str, hits, vit, mdef, exp, gil, elem_res, elem_weak,
     * status_imm, spell_ids[8], spell_count */
    { BOSS_GARLAND, "Garland", 106, 15, 1, 10, 64, 130, 250,
      ELEM_NONE, ELEM_NONE, STATUS_NONE, {0}, 0 },
    { BOSS_ASTOS, "Astos", 168, 26, 1, 40, 170, 2250, 2000,
      ELEM_NONE, ELEM_NONE, STATUS_NONE,
      { SPELL_RUB, SPELL_SLOW, SPELL_FAST, SPELL_FIR2, SPELL_LIT2, SPELL_DARK }, 6 },
    { BOSS_VAMPIRE, "Vampire", 156, 76, 1, 24, 76, 1200, 2000,
      ELEM_NONE, (uint16_t)(ELEM_FIRE | ELEM_DIA), STATUS_NONE,
      { SPELL_HOLD, SPELL_CONF }, 2 },
    { BOSS_LICH_1, "Lich", 400, 40, 1, 40, 120, 2200, 3000,
      ELEM_NONE, (uint16_t)(ELEM_FIRE | ELEM_DIA), STATUS_NONE,
      { SPELL_ICE2, SPELL_SLEP, SPELL_FAST, SPELL_LIT2, SPELL_HOLD, SPELL_FIR2 }, 6 },
    { BOSS_KARY_1, "Kary", 600, 40, 6, 50, 183, 2475, 3000,
      (uint16_t)(ELEM_FIRE | ELEM_ICE | ELEM_LIT), ELEM_NONE, STATUS_NONE,
      { SPELL_FIR2, SPELL_DARK, SPELL_STUN }, 3 },
    { BOSS_KRAKEN_1, "Kraken", 800, 50, 8, 60, 160, 3245, 5000,
      ELEM_NONE, ELEM_LIT, STATUS_NONE,
      { SPELL_DARK }, 1 },
    { BOSS_TIAMAT_1, "Tiamat", 1000, 49, 4, 80, 200, 5500, 6000,
      ELEM_NONE, (uint16_t)(ELEM_POISON | ELEM_STATUS), STATUS_NONE,
      { SPELL_LIT, SPELL_BANE, SPELL_ICE, SPELL_FIRE }, 4 },
    { BOSS_LICH_2, "Lich", 500, 50, 1, 50, 140, 2000, 1,
      ELEM_NONE, (uint16_t)(ELEM_FIRE | ELEM_DIA), STATUS_NONE,
      { SPELL_NUKE, SPELL_STOP, SPELL_ZAP, SPELL_XXXX }, 4 },
    { BOSS_KARY_2, "Kary", 700, 60, 6, 60, 183, 2000, 1,
      (uint16_t)(ELEM_FIRE | ELEM_ICE | ELEM_LIT), ELEM_NONE, STATUS_NONE,
      { SPELL_FIR3, SPELL_RUB, SPELL_STUN }, 3 },
    { BOSS_KRAKEN_2, "Kraken", 900, 70, 8, 70, 200, 2000, 1,
      ELEM_NONE, ELEM_LIT, STATUS_NONE,
      { SPELL_LIT2, SPELL_DARK }, 2 },
    { BOSS_TIAMAT_2, "Tiamat", 1100, 75, 4, 90, 200, 2000, 1,
      ELEM_NONE, (uint16_t)(ELEM_POISON | ELEM_STATUS), STATUS_NONE,
      { SPELL_ICE, SPELL_FIRE, SPELL_BANE, SPELL_FIR2, SPELL_LIT2 }, 5 },
    { BOSS_CHAOS, "Chaos", 2000, 100, 2, 100, 200, 0, 0,
      (uint16_t)(ELEM_FIRE|ELEM_ICE|ELEM_LIT|ELEM_EARTH|ELEM_POISON|ELEM_DEATH|ELEM_STATUS|ELEM_TIME|ELEM_DIA),
      ELEM_NONE, STATUS_NONE,
      { SPELL_ICE3, SPELL_FIRE, SPELL_FIR3, SPELL_QAKE, SPELL_SLOW,
        SPELL_CUR4, SPELL_FIR3, SPELL_FAST, SPELL_NUKE }, 9 },
    /* The Eye — Ice Cave B2 (quest step 17), guards KEY_FLOATER.
     * Designed stats (no bible entry): mid-game ice-cave guardian. */
    { BOSS_EYE, "The Eye", 750, 50, 3, 45, 150, 3000, 3000,
      ELEM_ICE, ELEM_FIRE, STATUS_NONE,
      { SPELL_ICE2, SPELL_DARK, SPELL_CONF, SPELL_HOLD }, 4 },
};

const BossDef *data_get_boss(BossId id) {
    if (id < BOSS_GARLAND || id >= BOSS_COUNT) {
        return &g_bosses[BOSS_GARLAND];
    }
    return &g_bosses[id];
}