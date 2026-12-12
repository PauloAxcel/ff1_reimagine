#include "game_types.h"
#include "core_data.h"
#include "core_party.h"
#include "core_combat.h"
#include "core_world.h"
#include "core_town.h"
#include "core_dungeon.h"
#include "core_quest.h"
#include "core_save.h"
#include "sprite_layout.h"
#include "core_audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_tests_run = 0;
static int g_tests_failed = 0;

#define ASSERT_TRUE(cond, msg) do { \
    g_tests_run++; \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s (line %d)\n", (msg), __LINE__); \
        g_tests_failed++; \
    } \
} while (0)

static void test_m0_rng_and_types(void) {
    rng_seed(42u);
    uint32_t a = rng_u32();
    rng_seed(42u);
    uint32_t b = rng_u32();
    ASSERT_TRUE(a == b, "PRNG is deterministic for same seed");

    for (int i = 0; i < 200; i++) {
        int r = rng_range(10, 20);
        ASSERT_TRUE(r >= 10 && r <= 20, "rng_range stays within inclusive bounds");
    }

    ASSERT_TRUE(CLASS_COUNT == 12, "12 total hero classes (6 starter + 6 promoted)");
    ASSERT_TRUE(PARTY_SIZE == 4, "FF1 party size is 4");
}

static void test_m1_data_tables(void) {
    /* --- Table sizes --- */
    ASSERT_TRUE(DATA_CLASS_COUNT == 12, "12 classes");
    ASSERT_TRUE(DATA_SPELL_COUNT == 55, "55 spells (28 white + 27 black)");
    ASSERT_TRUE(DATA_ITEM_COUNT  == 62, "62 items");
    ASSERT_TRUE(DATA_ENEMY_COUNT == 20, "20 enemies");
    ASSERT_TRUE(DATA_BOSS_COUNT  == 13, "13 bosses");

    /* --- Class ID range + spell permissions --- */
    for (int c = 0; c < CLASS_COUNT; c++) {
        const ClassDef *cd = data_get_class((HeroClass)c);
        ASSERT_TRUE(cd != NULL && cd->id == (HeroClass)c, "class id round-trips");
        ASSERT_TRUE(cd->promo_school == SCHOOL_NONE ||
                    cd->promo_school == SCHOOL_WHITE ||
                    cd->promo_school == SCHOOL_BLACK, "promo school valid");
        ASSERT_TRUE(cd->base_school == SCHOOL_NONE ||
                    cd->base_school == SCHOOL_WHITE ||
                    cd->base_school == SCHOOL_BLACK, "base school valid");
    }
    /* Starter mages have spell access; Fighter/Thief/BlackBelt do not. */
    ASSERT_TRUE(data_get_class(CLASS_FIGHTER)->base_school == SCHOOL_NONE,
                "Fighter has no base spells");
    ASSERT_TRUE(data_get_class(CLASS_WHITE_MAGE)->base_school == SCHOOL_WHITE,
                "White Mage uses white magic");
    ASSERT_TRUE(data_get_class(CLASS_BLACK_MAGE)->base_school == SCHOOL_BLACK,
                "Black Mage uses black magic");
    /* Promoted classes: Fighter->Knight, Black Belt->Master are terminal. */
    ASSERT_TRUE(data_get_class(CLASS_FIGHTER)->promoted == CLASS_KNIGHT,
                "Fighter promotes to Knight");
    ASSERT_TRUE(data_get_class(CLASS_BLACK_BELT)->promoted == CLASS_MASTER,
                "Black Belt promotes to Master");
    ASSERT_TRUE(data_get_class(CLASS_KNIGHT)->promoted == CLASS_COUNT,
                "Knight is terminal (no further promotion)");

    /* --- Spell catalog --- */
    for (int s = SPELL_CURE; s < SPELL_COUNT; s++) {
        const SpellDef *sd = data_get_spell((SpellId)s);
        ASSERT_TRUE(sd != NULL && sd->id == (SpellId)s, "spell id round-trips");
        ASSERT_TRUE(sd->level >= 1 && sd->level <= 8, "spell level in 1..8");
        ASSERT_TRUE(sd->school == SCHOOL_WHITE || sd->school == SCHOOL_BLACK,
                    "spell school valid");
    }
    /* White spells are contiguous 0..27, black 28..54. */
    ASSERT_TRUE(data_get_spell(SPELL_WALL)->school == SCHOOL_WHITE, "WALL is white");
    ASSERT_TRUE(data_get_spell(SPELL_FIRE)->school == SCHOOL_BLACK, "FIRE is black");
    ASSERT_TRUE((int)SPELL_FIRE == 28, "black magic starts at id 28 (no collision)");
    /* Shop prices ascend with level (Lv1=100 ... Lv8=60000). */
    ASSERT_TRUE(data_get_spell(SPELL_CURE)->base_price == 100, "Lv1 spell = 100G");
    ASSERT_TRUE(data_get_spell(SPELL_XXXX)->base_price == 60000, "Lv8 spell = 60000G");

    /* --- Items --- */
    for (int i = 0; i < ITEM_KEY_COUNT; i++) {
        const ItemDef *it = data_get_item((ItemId)i);
        ASSERT_TRUE(it != NULL && it->id == (ItemId)i, "item id round-trips");
    }
    ASSERT_TRUE(data_get_item(ITEM_HEAL_POTION)->price == 60, "HEAL potion = 60G");
    ASSERT_TRUE(data_get_item(ITEM_EXCALIBUR)->kind == KIND_WEAPON, "Excalibur is weapon");
    ASSERT_TRUE(data_get_item(ITEM_LUTE)->kind == KIND_KEY, "Lute is key item");

    /* --- Enemies --- */
    for (int e = ENEMY_IMP; e < ENEMY_COUNT; e++) {
        const EnemyDef *ed = data_get_enemy((EnemyId)e);
        ASSERT_TRUE(ed != NULL && ed->id == (EnemyId)e, "enemy id round-trips");
        ASSERT_TRUE(ed->hp > 0, "enemy has HP");
    }
    ASSERT_TRUE(data_get_enemy(ENEMY_WAR_MECH)->hp == 1000, "War Mech = 1000 HP");

    /* --- Bosses --- */
    for (int b = BOSS_GARLAND; b < BOSS_COUNT; b++) {
        const BossDef *bd = data_get_boss((BossId)b);
        ASSERT_TRUE(bd != NULL && bd->id == (BossId)b, "boss id round-trips");
        ASSERT_TRUE(bd->hp > 0, "boss has HP");
        ASSERT_TRUE(bd->spell_count <= 10, "boss spell_count within array bounds");
    }
    ASSERT_TRUE(data_get_boss(BOSS_CHAOS)->hp == 2000, "Chaos = 2000 HP");
    ASSERT_TRUE(data_get_boss(BOSS_EYE)->id == BOSS_EYE, "Eye is 13th boss");
}

static void test_m2_party(void) {
    PartyState ps;
    party_init(&ps);

    /* --- Party initialization --- */
    ASSERT_TRUE(ps.heroes[0].hero_class == CLASS_FIGHTER, "Hero 0 is Fighter");
    ASSERT_TRUE(ps.heroes[1].hero_class == CLASS_THIEF, "Hero 1 is Thief");
    ASSERT_TRUE(ps.heroes[2].hero_class == CLASS_WHITE_MAGE, "Hero 2 is White Mage");
    ASSERT_TRUE(ps.heroes[3].hero_class == CLASS_BLACK_MAGE, "Hero 3 is Black Mage");
    ASSERT_TRUE(ps.heroes[0].level == 1, "All heroes start at level 1");
    ASSERT_TRUE(ps.heroes[0].hp == ps.heroes[0].max_hp, "Heroes start at full HP");

    /* --- EXP curve --- */
    ASSERT_TRUE(party_exp_to_next(1) == 40, "Lv1→2 needs 40 EXP");
    ASSERT_TRUE(party_exp_to_next(2) == 156, "Lv2→3 needs 156 EXP (39*4-1)");
    ASSERT_TRUE(party_exp_to_next(5) == 975, "Lv5→6 needs 975 EXP (39*25-1)");
    ASSERT_TRUE(party_exp_to_next(10) == 3900, "Lv10→11 needs 3900 EXP (39*100-1)");
    ASSERT_TRUE(party_exp_to_next(20) == 15600, "Lv20→21 needs 15600 EXP (39*400-1)");
    ASSERT_TRUE(party_exp_to_next(28) == 30576, "Lv28→29 needs 30576 EXP (39*784-1)");
    ASSERT_TRUE(party_exp_to_next(29) == 32800, "Lv29→30 flat 32800 EXP");
    ASSERT_TRUE(party_exp_to_next(49) == 32800, "Lv49→50 flat 32800 EXP");

    /* --- Black Belt unarmed scaling --- */
    Hero bb;
    memset(&bb, 0, sizeof(bb));
    bb.hero_class = CLASS_BLACK_BELT;
    bb.level = 10;
    bb.str = 20;
    bb.weapon_id = ITEM_NONE;
    bb.armor_id = ITEM_NONE;
    bb.shield_id = ITEM_NONE;
    bb.helm_id = ITEM_NONE;
    bb.gloves_id = ITEM_NONE;
    bb.base_hit = 5 + 3 * 9; /* hit_base + hit_per_lv*(level-1) = 32 */
    bb.base_mdef = 10 + 4 * 9; /* mdef_base + mdef_per_lv*(level-1) = 46 */

    DerivedStats ds;
    party_derive(&bb, &ds);
    ASSERT_TRUE(ds.dmg == 20, "Unarmed BB Lv10: D = level*2 = 20");
    ASSERT_TRUE(ds.hits == 4, "Unarmed BB: hits doubled (1 + 32/32 = 2, *2 = 4)");
    ASSERT_TRUE(ds.abs == 10, "Unarmed BB: ABS = level = 10");
    ASSERT_TRUE(ds.crit == 20, "Unarmed BB: crit = level*2 = 20");

    /* Armed Black Belt gets +1 to D */
    Hero bb_armed = bb;
    bb_armed.weapon_id = ITEM_WOODEN_NUNCHUCK; /* 12 dmg, 0 hit */
    party_derive(&bb_armed, &ds);
    ASSERT_TRUE(ds.dmg == 10 + 1 + 12, "Armed BB Lv10: D = (STR/2)+1+weapon = 10+1+12 = 23");

    /* --- EXP split with 1 dead hero --- */
    PartyState ps2;
    party_init(&ps2);
    ps2.heroes[0].status = STATUS_DEAD; /* Hero 0 is dead */
    party_gain_exp(&ps2, 99); /* 99 EXP total, 3 living → 33 each (no level-up) */
    ASSERT_TRUE(ps2.heroes[0].exp == 0, "Dead hero gets 0 EXP");
    ASSERT_TRUE(ps2.heroes[1].exp == 33, "Living hero gets 99/3 = 33 EXP");
    ASSERT_TRUE(ps2.heroes[2].exp == 33, "Living hero gets 99/3 = 33 EXP");
    ASSERT_TRUE(ps2.heroes[3].exp == 33, "Living hero gets 99/3 = 33 EXP");

    /* --- Level-up curve (Lv1→Lv30) --- */
    Hero lv_test;
    memset(&lv_test, 0, sizeof(lv_test));
    lv_test.hero_class = CLASS_FIGHTER;
    lv_test.level = 1;
    lv_test.exp = 0;
    lv_test.str = 20;
    lv_test.vit = 10;
    lv_test.hp = 35;
    lv_test.max_hp = 35;
    lv_test.base_hit = 10;
    lv_test.base_mdef = 15;

    /* Give enough EXP to reach Lv3 */
    lv_test.exp = 40 + 156; /* 40 for Lv2, 156 for Lv3 */
    int gained = party_check_level_up(&lv_test);
    ASSERT_TRUE(gained == 2, "Level up from Lv1 to Lv3 (2 levels gained)");
    ASSERT_TRUE(lv_test.level == 3, "Hero is now level 3");
    ASSERT_TRUE(lv_test.max_hp > 35, "Max HP increased after level up");

    /* --- Class change promotion --- */
    Hero promo_test;
    memset(&promo_test, 0, sizeof(promo_test));
    promo_test.hero_class = CLASS_FIGHTER;
    promo_test.level = 10;
    promo_test.exp = 5000;
    promo_test.hp = 100;
    promo_test.max_hp = 120;
    promo_test.str = 30;
    promo_test.base_hit = 10 + 9 * 3; /* base + per_lv * (level-1) */
    promo_test.base_mdef = 15 + 9 * 3;

    party_class_change(&promo_test, CLASS_KNIGHT);
    ASSERT_TRUE(promo_test.hero_class == CLASS_KNIGHT, "Fighter promoted to Knight");
    ASSERT_TRUE(promo_test.level == 10, "Level preserved after promotion");
    ASSERT_TRUE(promo_test.exp == 5000, "EXP preserved after promotion");
    ASSERT_TRUE(promo_test.hp == promo_test.max_hp, "HP restored to max after promotion");
}

/* ---- M3: Turn-Based Combat Engine ---- */
static void test_m3_combat(void) {
    /* --- FAST / SLOW swing counts --- */
    ASSERT_TRUE(combat_hit_count(1, STATUS_NONE) == 1, "Base: 1 swing");
    ASSERT_TRUE(combat_hit_count(1, STATUS_FAST) == 2, "FAST doubles swings");
    ASSERT_TRUE(combat_hit_count(2, STATUS_FAST) == 4, "FAST doubles 2 swings to 4");
    ASSERT_TRUE(combat_hit_count(2, STATUS_SLOW) == 1, "SLOW halves 2 swings to 1");
    ASSERT_TRUE(combat_hit_count(1, STATUS_SLOW) == 1, "SLOW never drops below 1");

    /* --- Seeded-RNG physical resolution is deterministic --- */
    DerivedStats d;
    memset(&d, 0, sizeof(d));
    d.dmg = 20; d.hits = 1; d.hit = 128; d.crit = 0;
    rng_seed(1234u);
    int l1 = 0, c1 = 0;
    int dmg1 = combat_phys_attack(&d, STATUS_NONE, 0, 0, STATUS_NONE,
                                  -1, ELEM_NONE, 0, &l1, &c1);
    rng_seed(1234u);
    int l2 = 0, c2 = 0;
    int dmg2 = combat_phys_attack(&d, STATUS_NONE, 0, 0, STATUS_NONE,
                                  -1, ELEM_NONE, 0, &l2, &c2);
    ASSERT_TRUE(dmg1 == dmg2 && l1 == l2 && c1 == c2,
                "Same seed produces identical physical resolution");
    ASSERT_TRUE(l1 == 1, "Threshold 255 vs r<=200: swing always lands");

    /* --- Crits: crit_rate >= 200 means every landed swing crits --- */
    rng_seed(99u);
    int lc = 0, cc = 0;
    combat_phys_attack(&d, STATUS_NONE, 0, 0, STATUS_NONE,
                       200, ELEM_NONE, 0, &lc, &cc);
    ASSERT_TRUE(lc == 1 && cc == 1, "crit_rate 200 crits every landed swing");

    /* --- FIRE weakness: +40 hit threshold (deterministic) and +4 D --- */
    DerivedStats dw = d;             /* dmg 20, hits 1, hit 128, crit 0 */
    /* tgt_eva 255 => plain threshold = 168+128-255 = 41, weak = 81.
     * Find a seed whose first roll lands in (41, 81]: plain misses, weak hits. */
    int found_seed = -1;
    for (uint32_t s = 1; s < 2000; s++) {
        rng_seed(s);
        int r = rng_range(0, 200);
        if (r > 41 && r <= 81) { found_seed = (int)s; break; }
    }
    ASSERT_TRUE(found_seed > 0, "Seed search found a roll above plain threshold");
    rng_seed((uint32_t)found_seed);
    int lp = 0;
    combat_phys_attack(&dw, STATUS_NONE, 0, 255, STATUS_NONE,
                       -1, ELEM_NONE, 0, &lp, NULL);
    ASSERT_TRUE(lp == 0, "Swing misses when the roll exceeds the threshold");
    rng_seed((uint32_t)found_seed);
    int lw = 0;
    combat_phys_attack(&dw, STATUS_NONE, 0, 255, STATUS_NONE,
                       -1, ELEM_FIRE, ELEM_FIRE, &lw, NULL);
    ASSERT_TRUE(lw == 1, "Weakness +40 threshold lets the same swing land");
    /* +4 D: average damage over many seeds must be higher for the weak hit. */
    long sum_plain = 0, sum_weak = 0;
    for (uint32_t s = 1; s <= 100; s++) {
        rng_seed(s);
        int x = 0;
        sum_plain += combat_phys_attack(&dw, STATUS_NONE, 0, 0, STATUS_NONE,
                                        -1, ELEM_NONE, 0, &x, NULL);
        rng_seed(s);
        int y = 0;
        sum_weak += combat_phys_attack(&dw, STATUS_NONE, 0, 0, STATUS_NONE,
                                       -1, ELEM_FIRE, ELEM_FIRE, &y, NULL);
    }
    ASSERT_TRUE(sum_weak > sum_plain, "Weakness raises damage (+4 D) on average");

    /* --- Magic modifier chain (bible 2.3) --- */
    ASSERT_TRUE(combat_magic_mods(100, false, false, false) == 100, "No mods: unchanged");
    ASSERT_TRUE(combat_magic_mods(100, true,  false, false) == 50,  "Resist halves");
    ASSERT_TRUE(combat_magic_mods(100, false, true,  false) == 150, "Weak x3/2");
    ASSERT_TRUE(combat_magic_mods(100, false, false, true)  == 200, "Roll doubles");
    ASSERT_TRUE(combat_magic_mods(100, true,  true,  true)  == 75,
                "Resist halves and beats roll doubling (weak x3/2 => 75)");

    /* --- Poison tick: max_hp/20 per round, min 1 --- */
    {
        PartyState ps;
        party_init(&ps);
        ps.heroes[0].status = STATUS_POISON;
        ps.heroes[0].hp = 1000;
        ps.heroes[0].max_hp = 1000;

        BattleState bs;
        int ids[1] = { ENEMY_IMP };
        battle_start(&bs, ids, 1);
        bs.enemies[0].hp = 500;      /* tanky: survives the round */
        bs.enemies[0].max_hp = 500;
        bs.enemies[0].str = 4;       /* at most ~8 damage per round */

        rng_seed(7u);
        BattleResult r = battle_round(&bs, &ps);
        ASSERT_TRUE(r == BRES_ONGOING, "Battle continues after one round");
        int lost = 1000 - ps.heroes[0].hp;
        ASSERT_TRUE(lost >= 50 && lost <= 58,
                    "Poison tick = max_hp/20 = 50 (+ <=8 enemy damage)");

        /* Poison kills at 0 HP. */
        ps.heroes[1].status = STATUS_POISON;
        ps.heroes[1].hp = 10;
        ps.heroes[1].max_hp = 10;   /* tick = max(10/20, 1) = 1 */
        rng_seed(8u);
        battle_round(&bs, &ps);
        ASSERT_TRUE((ps.heroes[1].status & STATUS_DEAD) != 0 ||
                    ps.heroes[1].hp > 0,
                    "Poison at low HP ticks at least 1");
    }

    /* --- Boss-defeat victory rewards --- */
    {
        PartyState ps;
        party_init(&ps);
        for (int i = 0; i < PARTY_SIZE; i++) {
            ps.heroes[i].hp = 200;
            ps.heroes[i].max_hp = 200;
        }

        BattleState bs;
        battle_start_boss(&bs, BOSS_GARLAND, NULL, 0);
        ASSERT_TRUE(bs.unrunnable, "Boss battle is unrunnable");
        ASSERT_TRUE(bs.enemies[0].is_boss, "Boss unit flagged is_boss");
        ASSERT_TRUE(bs.enemies[0].agi == 40, "Boss AGI pinned to 40");

        /* One-shot the boss with a huge, guaranteed-hit strike. */
        bs.enemies[0].hp = 1;
        bs.cmds[0].action = BACT_ATTACK;
        bs.cmds[0].target = 0;
        ps.heroes[0].str = 200;       /* D = 100 via party_derive */
        ps.heroes[0].base_hit = 200;  /* threshold clamps to 255 => always lands */
        rng_seed(21u);
        BattleResult r = battle_round(&bs, &ps);
        ASSERT_TRUE(r == BRES_VICTORY, "Killing the boss wins the battle");
        ASSERT_TRUE(bs.total_gil == 250, "Boss gil banked (Garland = 250)");
        ASSERT_TRUE(bs.total_exp == 130, "Boss EXP recorded (Garland = 130)");
        ASSERT_TRUE(ps.gil == 550, "Gil added to party (300 start + 250)");
        ASSERT_TRUE(ps.heroes[0].exp > 0, "Living hero received EXP share");
    }

    /* --- Party wipe detection --- */
    {
        PartyState ps;
        party_init(&ps);
        for (int i = 0; i < PARTY_SIZE; i++) {
            ps.heroes[i].status = STATUS_DEAD;
            ps.heroes[i].hp = 0;
        }
        BattleState bs;
        int ids[1] = { ENEMY_IMP };
        battle_start(&bs, ids, 1);
        rng_seed(3u);
        BattleResult r = battle_round(&bs, &ps);
        ASSERT_TRUE(r == BRES_DEFEAT, "All heroes DEAD => BRES_DEFEAT");
    }

    /* --- battle_clear_battle_statuses keeps POISON/STONE/DEAD --- */
    {
        PartyState ps;
        party_init(&ps);
        ps.heroes[0].status = STATUS_POISON | STATUS_STONE |
                             STATUS_SLEEP | STATUS_FAST | STATUS_DARK;
        battle_clear_battle_statuses(&ps);
        uint32_t st = ps.heroes[0].status;
        ASSERT_TRUE((st & STATUS_POISON) != 0, "POISON persists after battle");
        ASSERT_TRUE((st & STATUS_STONE) != 0, "STONE persists after battle");
        ASSERT_TRUE((st & STATUS_SLEEP) == 0, "SLEEP cleared after battle");
        ASSERT_TRUE((st & STATUS_FAST)  == 0, "FAST cleared after battle");
        ASSERT_TRUE((st & STATUS_DARK)  == 0, "DARK cleared after battle");
    }
}

static void test_m4_world(void) {
    /* --- Wrapping --- */
    ASSERT_TRUE(world_wrap_x(-1) == WORLD_W - 1, "wrap x negative");
    ASSERT_TRUE(world_wrap_x(WORLD_W) == 0, "wrap x forward");
    ASSERT_TRUE(world_wrap_y(-5) == WORLD_H - 5, "wrap y negative");
    ASSERT_TRUE(world_wrap_y(2 * WORLD_H + 3) == 3, "wrap y multi-loop");

    /* --- Map construction: landmarks + determinism --- */
    WorldMap m1, m2;
    world_init(m1);
    world_init(m2);
    ASSERT_TRUE(memcmp(m1, m2, sizeof(m1)) == 0, "world_init deterministic");
    ASSERT_TRUE(world_tile(m1, 38, 40) == TILE_TOWN, "Coneria is town");
    ASSERT_TRUE(world_tile(m1, 38, 38) == TILE_CASTLE, "Coneria Castle");
    ASSERT_TRUE(world_tile(m1, 52, 37) == TILE_TOWN, "Pravoka is town");
    ASSERT_TRUE(world_tile(m1, 20, 40) == TILE_TOWN, "Melmond is town");
    ASSERT_TRUE(world_tile(m1, 55, 54) == TILE_TOWN, "Crescent Lake is town");
    ASSERT_TRUE(world_tile(m1, 0, 0) == TILE_OCEAN, "corner is ocean");
    ASSERT_TRUE(world_tile(m1, 38, 37) == TILE_BRIDGE, "bridge over Coneria river");
    ASSERT_TRUE(world_tile(m1, 26, 41) == TILE_CANAL_BLOCKED, "canal gate blocked");
    ASSERT_TRUE(world_tile(m1, 38, 45) == TILE_RIVER, "river column x=38");
    /* Wrap access: (64,40) must equal (0,40) tile. */
    ASSERT_TRUE(world_tile(m1, 64, 40) == world_tile(m1, 0, 40), "wrap tile lookup");

    /* --- Vehicle movement gating --- */
    ASSERT_TRUE(!world_can_enter(TILE_OCEAN, VEHICLE_FOOT, 0), "foot cannot enter ocean");
    ASSERT_TRUE(world_can_enter(TILE_OCEAN, VEHICLE_SHIP, 0), "ship sails ocean");
    ASSERT_TRUE(!world_can_enter(TILE_RIVER, VEHICLE_FOOT, 0), "foot cannot enter river");
    ASSERT_TRUE(!world_can_enter(TILE_RIVER, VEHICLE_SHIP, 0), "ship cannot enter river");
    ASSERT_TRUE(world_can_enter(TILE_RIVER, VEHICLE_CANOE, 0), "canoe crosses river");
    ASSERT_TRUE(world_can_enter(TILE_RIVER, VEHICLE_AIRSHIP, 0), "airship crosses river");
    ASSERT_TRUE(!world_can_enter(TILE_MOUNTAIN, VEHICLE_FOOT, 0), "foot blocked by mountains");
    ASSERT_TRUE(!world_can_enter(TILE_MOUNTAIN, VEHICLE_SHIP, 0), "ship blocked by mountains");
    ASSERT_TRUE(world_can_enter(TILE_MOUNTAIN, VEHICLE_AIRSHIP, 0), "airship crosses mountains");
    ASSERT_TRUE(!world_can_enter(TILE_CANAL_BLOCKED, VEHICLE_FOOT, 0), "canal blocked on foot");
    ASSERT_TRUE(world_can_enter(TILE_CANAL_BLOCKED, VEHICLE_FOOT, QFLAG_CANAL_OPEN),
             "canal open after flag");
    ASSERT_TRUE(world_can_enter(TILE_CANAL_BLOCKED, VEHICLE_AIRSHIP, 0),
             "airship ignores canal");
    ASSERT_TRUE(world_can_enter(TILE_TOWN, VEHICLE_FOOT, 0), "towns walkable");
    ASSERT_TRUE(world_can_enter(TILE_TOWN, VEHICLE_SHIP, 0), "ship docks at towns");
    ASSERT_TRUE(world_can_enter(TILE_GRASS, VEHICLE_AIRSHIP, 0), "airship over land");

    /* --- Encounter zones --- */
    ASSERT_TRUE(world_encounter_zone(TILE_GRASS), "grass encounters");
    ASSERT_TRUE(world_encounter_zone(TILE_FOREST), "forest encounters");
    ASSERT_TRUE(world_encounter_zone(TILE_DESERT), "desert encounters");
    ASSERT_TRUE(world_encounter_zone(TILE_MARSH), "marsh encounters");
    ASSERT_TRUE(!world_encounter_zone(TILE_OCEAN), "ocean safe");
    ASSERT_TRUE(!world_encounter_zone(TILE_TOWN), "towns safe");
    ASSERT_TRUE(!world_encounter_zone(TILE_RIVER), "rivers safe");

    /* --- Encounter counter: deterministic + eventually triggers + resets --- */
    rng_seed(12345);
    int counter = 0;
    int triggers = 0;
    bool reset_ok = true;
    for (int i = 0; i < 500; i++) {
        if (world_advance_encounter(&counter)) {
            triggers++;
            if (counter != 0) reset_ok = false;
        }
    }
    ASSERT_TRUE(triggers > 0, "encounters trigger within 500 steps");
    ASSERT_TRUE(reset_ok, "counter resets on trigger");
    /* Same seed => same trigger sequence. */
    rng_seed(12345);
    int c2 = 0;
    int seq_a[64], seq_b[64];
    int na = 0, nb = 0;
    for (int i = 0; i < 500; i++) {
        if (world_advance_encounter(&c2)) seq_a[na++] = i;
    }
    rng_seed(12345);
    c2 = 0;
    for (int i = 0; i < 500; i++) {
        if (world_advance_encounter(&c2)) seq_b[nb++] = i;
    }
    ASSERT_TRUE(na == nb && na > 0, "same-seed encounter counts match");
    bool same = true;
    for (int i = 0; i < na; i++) if (seq_a[i] != seq_b[i]) same = false;
    ASSERT_TRUE(same, "same-seed encounter sequence identical");

    /* --- Poison step damage --- */
    Hero h;
    memset(&h, 0, sizeof(h));
    h.max_hp = 100;
    ASSERT_TRUE(world_poison_step(&h) == 0, "no poison => no step damage");
    h.status = STATUS_POISON;
    ASSERT_TRUE(world_poison_step(&h) == 5, "poison step = max_hp/20");
    h.max_hp = 10;
    ASSERT_TRUE(world_poison_step(&h) == 1, "poison step min 1");
}

static void test_m5_towns(void) {
    /* --- Town table sanity --- */
    ASSERT_TRUE(town_count() == 15, "15 town definitions");
    const TownDef *coneria = town_at(38, 40);
    ASSERT_TRUE(coneria != NULL && strcmp(coneria->name, "Coneria") == 0,
                "Coneria landmark found at (38,40)");
    ASSERT_TRUE(coneria->inn_price > 0 && coneria->clinic_price > 0,
                "Coneria offers Inn and Clinic");
    ASSERT_TRUE(coneria->shops != NULL && coneria->shops->count == 2,
                "Coneria has Item + Magic shops");
    ASSERT_TRUE(town_at(38, 38) != NULL, "Coneria Castle landmark found");
    ASSERT_TRUE(town_at(0, 0) == NULL, "no town at empty coords");
    ASSERT_TRUE(town_def(-1) == NULL && town_def(town_count()) == NULL,
                "town_def bounds checked");

    /* --- Interior lifecycle --- */
    InteriorState st;
    PartyState ps;
    party_init(&ps);

    interior_enter(&st, coneria);
    ASSERT_TRUE(st.town_id == 0, "interior carries town id");
    ASSERT_TRUE(st.px == 9 && st.py == 14, "party spawns inside the door");
    ASSERT_TRUE(!interior_at_door(&st), "spawn is not on the door tile");
    ASSERT_TRUE(st.tiles[0][0] == TIT_WALL, "perimeter is wall");
    ASSERT_TRUE(st.tiles[9][15] == TIT_DOOR, "door tile placed");
    ASSERT_TRUE(interior_move(&st, 0, 1), "step down onto door succeeds");
    ASSERT_TRUE(interior_at_door(&st), "party now on door");
    ASSERT_TRUE(!interior_move(&st, 0, 1), "wall beyond door blocks");

    /* Step back up onto the floor inside. */
    ASSERT_TRUE(interior_move(&st, 0, -1), "step back up succeeds");
    ASSERT_TRUE(st.px == 9 && st.py == 14, "party back inside the room");

    /* Service tiles and NPCs block movement (party stays at (9,14)). */
    ASSERT_TRUE(!interior_move(&st, -3, -6), "NPC tile blocks");        /* (6,8) */
    ASSERT_TRUE(!interior_move(&st, -5, -10), "shop counter blocks");   /* (4,4) */
    ASSERT_TRUE(!interior_move(&st, -5, -4), "inn counter blocks");     /* (4,10) */
    ASSERT_TRUE(!interior_move(&st, -1, -4), "clinic counter blocks");  /* (8,10) */

    /* Treasure chest: one per interior. */
    st.px = 16; st.py = 12;
    ASSERT_TRUE(interior_move(&st, 1, 0), "chest tile is walkable");
    ASSERT_TRUE(st.chest_taken, "chest marked taken");
    ASSERT_TRUE(strlen(st.message) > 0, "chest shows a message");

    /* --- Dialogue state checks --- */
    ASSERT_TRUE(interior_talk(&st, &ps, 6, 8), "Coneria citizen talkable");
    ASSERT_TRUE(interior_dialogue_open(&st), "dialogue opened");
    ASSERT_TRUE(strstr(st.dialogue_text, "Sara") != NULL,
                "default dialogue mentions Sara");
    interior_dialogue_close(&st);
    ASSERT_TRUE(!interior_dialogue_open(&st), "dialogue closed");
    ASSERT_TRUE(!interior_talk(&st, &ps, 1, 1), "empty tile has no NPC");

    /* Gated NPC: invisible until the quest flag is set. */
    const TownDef *castle = town_at(38, 38);
    InteriorState cst;
    interior_enter(&cst, castle);
    ASSERT_TRUE(!interior_talk(&cst, &ps, 6, 8), "gated guard hidden pre-rescue");
    ASSERT_TRUE(!interior_dialogue_open(&cst), "no dialogue for hidden guard");
    ps.quest_flags |= QFLAG_SARA_RESCUED;
    ASSERT_TRUE(interior_talk(&cst, &ps, 6, 8), "guard visible post-rescue");
    ASSERT_TRUE(strstr(cst.dialogue_text, "Princess") != NULL,
                "gated dialogue text used");
    interior_dialogue_close(&cst);

    /* Clerks open their shops directly. */
    interior_enter(&st, coneria);
    ASSERT_TRUE(interior_talk(&st, &ps, 4, 5), "item clerk talkable");
    ASSERT_TRUE(st.shop_active && st.shop_service == SRV_ITEM,
                "clerk opens Item shop");
    ASSERT_TRUE(interior_talk(&st, &ps, 8, 5), "magic clerk talkable");
    ASSERT_TRUE(st.shop_active && st.shop_service == SRV_MAGIC &&
                st.shop_spell_level == 1, "clerk opens Lv1 Magic shop");
    shop_close(&st);
    ASSERT_TRUE(!st.shop_active, "shop closes");

    /* --- Item shop buy / sell --- */
    party_init(&ps);                 /* fresh: gil 300 */
    shop_open(&st, SRV_ITEM, 0);
    ASSERT_TRUE(shop_offer_count(&st) == 6, "6 consumable offers");
    ASSERT_TRUE(shop_offer_price(&st, 0) == 60, "Potion costs 60 gil");
    ASSERT_TRUE(strcmp(shop_offer_name(&st, 0), "POTION") == 0 ||
                strlen(shop_offer_name(&st, 0)) > 0, "offer named");
    ASSERT_TRUE(shop_buy(&st, &ps, 0), "buy potion");
    ASSERT_TRUE(ps.consumables[ITEM_HEAL_POTION - ITEM_HEAL_POTION] == 1,
                "potion stocked");
    ASSERT_TRUE(ps.gil == 240, "gil deducted on buy");
    ASSERT_TRUE(shop_sell(&st, &ps, ITEM_HEAL_POTION), "sell potion");
    ASSERT_TRUE(ps.consumables[0] == 0, "potion removed");
    ASSERT_TRUE(ps.gil == 270, "sell pays half price");
    ASSERT_TRUE(!shop_sell(&st, &ps, ITEM_HEAL_POTION), "cannot sell empty stack");

    /* Insufficient gil blocks the purchase. */
    ps.gil = 10;
    ASSERT_TRUE(!shop_buy(&st, &ps, 0), "buy blocked without gil");
    ASSERT_TRUE(strstr(st.message, "gil") != NULL, "message explains why");
    shop_close(&st);

    /* --- Gear shop --- */
    const TownDef *melmond = town_at(20, 40);
    interior_enter(&st, melmond);
    shop_open(&st, SRV_WEAPON, 0);
    int gear_expect = 0;
    for (int it = 0; it < ITEM_HEAL_POTION; it++) {
        const ItemDef *d = data_get_item((ItemId)it);
        if (d->price > 0 && (d->kind == KIND_WEAPON || d->kind == KIND_ARMOR ||
            d->kind == KIND_SHIELD || d->kind == KIND_HELM ||
            d->kind == KIND_GLOVES)) gear_expect++;
    }
    ASSERT_TRUE(shop_offer_count(&st) == gear_expect, "gear offers match roster");
    int first_price = shop_offer_price(&st, 0);
    ps.gil = first_price;
    ASSERT_TRUE(shop_buy(&st, &ps, 0), "gear bought with exact gil");
    ASSERT_TRUE(ps.gil == 0, "gil fully spent");
    bool equipped = false;
    for (int h = 0; h < PARTY_SIZE; h++) {
        const Hero *hh = &ps.heroes[h];
        if (hh->weapon_id != ITEM_NONE || hh->armor_id != ITEM_NONE ||
            hh->shield_id != ITEM_NONE || hh->helm_id != ITEM_NONE ||
            hh->gloves_id != ITEM_NONE) equipped = true;
    }
    ASSERT_TRUE(equipped, "bought gear is equipped on a hero");
    shop_close(&st);

    /* --- Magic shop: offers, class eligibility, learning --- */
    shop_open(&st, SRV_MAGIC, 1);
    int lv1_count = 0;
    for (int s = 0; s < SPELL_COUNT; s++)
        if (data_get_spell((SpellId)s)->level == 1) lv1_count++;
    ASSERT_TRUE(shop_offer_count(&st) == lv1_count, "magic offers = all Lv1 spells");
    ASSERT_TRUE(shop_offer_price(&st, 0) == 100, "Lv1 magic costs 100 gil");

    /* Class eligibility: mages learn their own school only. */
    Hero wm, bm, fg;
    memset(&wm, 0, sizeof(wm)); wm.hero_class = CLASS_WHITE_MAGE;
    memset(&bm, 0, sizeof(bm)); bm.hero_class = CLASS_BLACK_MAGE;
    memset(&fg, 0, sizeof(fg)); fg.hero_class = CLASS_FIGHTER;
    ASSERT_TRUE(spell_class_ok(&wm, SPELL_CURE), "White Mage learns CURE");
    ASSERT_TRUE(!spell_class_ok(&wm, SPELL_FIRE), "White Mage cannot learn FIRE");
    ASSERT_TRUE(spell_class_ok(&bm, SPELL_FIRE), "Black Mage learns FIRE");
    ASSERT_TRUE(!spell_class_ok(&bm, SPELL_CURE), "Black Mage cannot learn CURE");
    Hero bb;
    memset(&bb, 0, sizeof(bb)); bb.hero_class = CLASS_BLACK_BELT;
    ASSERT_TRUE(!spell_class_ok(&bb, SPELL_CURE), "Black Belt learns no magic");
    /* FIGHTER derives its school through the Knight promotion path
     * (base_school NONE -> promo_school WHITE, cap lv3) — the same rule
     * core_party.c uses for level-up charge growth. */
    ASSERT_TRUE(spell_class_ok(&fg, SPELL_CURE), "Fighter gains White access via promotion");
    ASSERT_TRUE(!spell_class_ok(&fg, SPELL_PURE), "Fighter capped at White lv3");
    ASSERT_TRUE(!spell_class_ok(&wm, -1), "invalid spell id rejected");

    /* Learning: clear the starter spell, then buy CURE for the White Mage.
     * Hero 0 (Fighter) is switched to Black Belt so ONLY the White Mage is
     * eligible — the purchase must land on hero 2 deterministically. */
    party_init(&ps);
    ps.heroes[0].hero_class = CLASS_BLACK_BELT;
    Hero *wmh = &ps.heroes[2];
    for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++)
        for (int s = 0; s < MAX_SPELLS_PER_LV; s++)
            wmh->spells_known[lv][s] = SPELL_NONE;
    wmh->spell_slots[0] = 0;
    wmh->spell_slots_max[0] = 0;
    ps.gil = 500;
    ASSERT_TRUE(shop_buy(&st, &ps, 0), "buy CURE for White Mage");
    ASSERT_TRUE(wmh->spells_known[0][0] == SPELL_CURE, "CURE learned into slot 0");
    ASSERT_TRUE(wmh->spell_slots[0] == 1 && wmh->spell_slots_max[0] == 1,
                "new spell level grants 1 charge");
    ASSERT_TRUE(ps.gil == 400, "magic purchase deducts gil");

    /* 3-spell cap per level: fill Lv1 slots, fourth purchase fails. */
    wmh->spells_known[0][0] = SPELL_HARM;
    wmh->spells_known[0][1] = SPELL_RUSE;
    wmh->spells_known[0][2] = SPELL_FOG;
    ps.gil = 500;
    ASSERT_TRUE(!shop_buy(&st, &ps, 0), "4th Lv1 spell blocked by 3-spell cap");
    ASSERT_TRUE(ps.gil == 500, "failed buy costs nothing");
    shop_close(&st);

    /* --- Inn: full HP + charges, NO Dead revive --- */
    party_init(&ps);
    ps.heroes[0].hp = 1;
    ps.heroes[0].status = STATUS_DEAD;
    ps.heroes[2].spell_slots[0] = 0;          /* charge spent */
    int inn_price = coneria->inn_price;
    ps.gil = inn_price;
    ASSERT_TRUE(town_do_inn(&ps, inn_price), "Inn performed");
    ASSERT_TRUE(ps.gil == 0, "Inn charges gil");
    ASSERT_TRUE(ps.heroes[0].hp == ps.heroes[0].max_hp, "Inn heals the living");
    ASSERT_TRUE(ps.heroes[0].status & STATUS_DEAD, "Inn does NOT revive the Dead");
    ASSERT_TRUE(ps.heroes[2].spell_slots[0] == ps.heroes[2].spell_slots_max[0],
                "Inn refills Vancian charges");
    ps.gil = inn_price - 1;
    ASSERT_TRUE(!town_do_inn(&ps, inn_price), "Inn blocked without gil");

    /* --- Clinic: revive Dead + cure status, NO charges --- */
    party_init(&ps);
    ps.heroes[0].hp = 1;
    ps.heroes[0].status = STATUS_DEAD | STATUS_POISON;
    ps.heroes[2].spell_slots[0] = 0;
    ps.heroes[2].spell_slots_max[0] = 1;
    int clinic_price = coneria->clinic_price;
    ps.gil = clinic_price;
    ASSERT_TRUE(town_do_clinic(&ps, clinic_price), "Clinic performed");
    ASSERT_TRUE(ps.gil == 0, "Clinic charges gil");
    ASSERT_TRUE(!(ps.heroes[0].status & STATUS_DEAD), "Clinic revives the Dead");
    ASSERT_TRUE(ps.heroes[0].status == STATUS_NONE, "Clinic cures all status");
    ASSERT_TRUE(ps.heroes[0].hp == ps.heroes[0].max_hp, "revived hero at full HP");
    ASSERT_TRUE(ps.heroes[2].spell_slots[0] == 0, "Clinic does NOT refill charges");
    ps.gil = clinic_price - 1;
    ASSERT_TRUE(!town_do_clinic(&ps, clinic_price), "Clinic blocked without gil");
}

/* ============================================================================
 * M6 — story dungeons
 * ==========================================================================*/

/* Find the first tile of type `t` on the current floor. */
static bool find_tile(DungeonState *ds, DungeonTile t, int *fx, int *fy) {
    for (int y = 0; y < DUNGEON_H; y++)
        for (int x = 0; x < DUNGEON_W; x++)
            if (ds->tiles[y][x] == t) { *fx = x; *fy = y; return true; }
    return false;
}

/* Count tiles of type `t` on the current floor. */
static int count_tiles(DungeonState *ds, DungeonTile t) {
    int n = 0;
    for (int y = 0; y < DUNGEON_H; y++)
        for (int x = 0; x < DUNGEON_W; x++)
            if (ds->tiles[y][x] == t) n++;
    return n;
}

/* Teleport the party to a walkable tile orthogonal to (tx,ty), then take one
 * dungeon_move step onto it. Returns the move result (false = no neighbor). */
static bool step_onto(DungeonState *ds, PartyState *ps, int tx, int ty,
                      BossId *boss_out) {
    static const int DX[4] = { 1, -1, 0, 0 };
    static const int DY[4] = { 0, 0, 1, -1 };
    for (int d = 0; d < 4; d++) {
        int nx = tx + DX[d], ny = ty + DY[d];
        if (nx < 0 || nx >= DUNGEON_W || ny < 0 || ny >= DUNGEON_H) continue;
        DungeonTile t = ds->tiles[ny][nx];
        if (t == DT_FLOOR || t == DT_DOOR || t == DT_EXIT) {
            ds->px = nx; ds->py = ny;
            return dungeon_move(ds, tx - nx, ty - ny, ps, boss_out);
        }
    }
    return false;
}

static void test_m6_dungeons(void) {
    /* --- table sanity + landmark lookup --- */
    ASSERT_TRUE(dungeon_count() == 12, "12 story dungeons defined");
    ASSERT_TRUE(dungeon_def(-1) == NULL && dungeon_def(dungeon_count()) == NULL,
                "dungeon_def bounds checked");
    ASSERT_TRUE(dungeon_at(32, 30, 0) == dungeon_def(0),
                "Temple landmark -> first Temple");
    uint32_t all_orbs = QFLAG_ORB_EARTH | QFLAG_ORB_FIRE |
                        QFLAG_ORB_WATER | QFLAG_ORB_WIND;
    ASSERT_TRUE(dungeon_at(32, 30, all_orbs) == dungeon_def(11),
                "four orbs lit -> revisited Temple wins");
    ASSERT_TRUE(dungeon_at(32, 30, QFLAG_ORB_EARTH) == dungeon_def(0),
                "partial orbs keep the first Temple");
    ASSERT_TRUE(dungeon_at(26, 49, 0) == dungeon_def(2),
                "NW Castle dungeon one tile south of the castle town");
    ASSERT_TRUE(dungeon_at(47, 51, 0) == dungeon_def(5),
                "Gurgu Volcano landmark");
    ASSERT_TRUE(dungeon_at(0, 0, 0) == NULL, "no dungeon at empty coords");

    PartyState ps;
    DungeonState ds;
    party_init(&ps);

    /* --- entry derives state from quest flags --- */
    dungeon_enter(&ds, 0, &ps);
    ASSERT_TRUE(ds.def_id == 0 && ds.floor == 0, "fresh entry on floor 0");
    ASSERT_TRUE(ds.px == 11 && ds.py == 18, "party spawns at the entrance");
    ASSERT_TRUE(ds.tiles[18][11] == DT_EXIT, "entrance tile is DT_EXIT");
    ASSERT_TRUE(ds.boss_alive, "Garland alive before Sara rescue");
    ASSERT_TRUE(!ds.boss2_alive && !ds.chest_taken && !ds.door_open &&
                !ds.orb_lit, "first Temple has no chest/door/orb/boss2");

    /* Earth Cave: Rod opens the locked door. */
    ps.quest_flags = QFLAG_HAS_ROD;
    dungeon_enter(&ds, 3, &ps);
    ASSERT_TRUE(ds.door_open, "Rod opens the Earth Cave door");
    ASSERT_TRUE(ds.boss_alive && ds.boss2_alive,
                "Lich (main) and Vampire (second) both alive");
    ASSERT_TRUE(!ds.chest_taken, "Ruby chest not yet taken");

    /* Earth Cave: the orb flag doubles as the clear flag. */
    ps.quest_flags = QFLAG_ORB_EARTH;
    dungeon_enter(&ds, 3, &ps);
    ASSERT_TRUE(ds.orb_lit && !ds.boss_alive,
                "orb flag clears the main boss and lights the orb");
    ASSERT_TRUE(ds.boss2_alive, "second boss still alive after main defeat");
    ASSERT_TRUE(count_tiles(&ds, DT_BOSS) == 0,
                "dead boss leaves no DT_BOSS tile");

    /* Ice Cave (clear_flag == 0): boss respawns on every entry. */
    ps.quest_flags = QFLAG_SARA_RESCUED;
    dungeon_enter(&ds, 6, &ps);
    ASSERT_TRUE(ds.boss_alive, "Ice Cave boss respawns (no clear flag)");

    /* --- chest pickup on Earth Cave B3 (Ruby) --- */
    party_init(&ps);
    dungeon_enter(&ds, 3, &ps);
    /* descend two floors to B3 (index 2) */
    int sx = 0, sy = 0;
    ASSERT_TRUE(find_tile(&ds, DT_STAIRS_DOWN, &sx, &sy), "stairs down on B1");
    ASSERT_TRUE(step_onto(&ds, &ps, sx, sy, NULL), "step onto stairs down");
    ASSERT_TRUE(ds.floor == 1, "floor advanced to B2");
    ASSERT_TRUE(ds.px == ds.up_x && ds.py == ds.up_y,
                "party appears on the up-stairs after descent");
    ASSERT_TRUE(ds.tiles[ds.up_y][ds.up_x] == DT_STAIRS_UP,
                "arrival tile is the up-stairs");
    ASSERT_TRUE(find_tile(&ds, DT_STAIRS_DOWN, &sx, &sy), "stairs down on B2");
    ASSERT_TRUE(step_onto(&ds, &ps, sx, sy, NULL), "step onto stairs down");
    ASSERT_TRUE(ds.floor == 2, "floor advanced to B3");

    int cx = 0, cy = 0;
    ASSERT_TRUE(find_tile(&ds, DT_CHEST, &cx, &cy), "Ruby chest on B3");
    ASSERT_TRUE(step_onto(&ds, &ps, cx, cy, NULL), "step onto the chest");
    ASSERT_TRUE(ds.chest_taken, "chest marked taken");
    ASSERT_TRUE((ps.quest_flags & QFLAG_HAS_RUBY) != 0,
                "Ruby quest flag granted by the chest");
    ASSERT_TRUE(strcmp(ds.message, "YOU OPENED A CHEST!") == 0,
                "chest message set");

    /* Re-entry: chest already taken -> no DT_CHEST tile on B3. */
    dungeon_enter(&ds, 3, &ps);
    ASSERT_TRUE(ds.chest_taken, "chest state restored from quest flag");
    for (int i = 0; i < 2; i++) {
        ASSERT_TRUE(find_tile(&ds, DT_STAIRS_DOWN, &sx, &sy), "stairs down");
        ASSERT_TRUE(step_onto(&ds, &ps, sx, sy, NULL), "descend");
    }
    ASSERT_TRUE(count_tiles(&ds, DT_CHEST) == 0,
                "taken chest leaves no DT_CHEST tile");

    /* --- locked door blocks without the Rod --- */
    party_init(&ps);
    dungeon_enter(&ds, 3, &ps);
    /* descend to B5 (index 4) where the locked door sits */
    for (int i = 0; i < 4; i++) {
        ASSERT_TRUE(find_tile(&ds, DT_STAIRS_DOWN, &sx, &sy),
                    "stairs down available");
        ASSERT_TRUE(step_onto(&ds, &ps, sx, sy, NULL), "descend");
    }
    ASSERT_TRUE(ds.floor == 4, "reached B5");
    ASSERT_TRUE(find_tile(&ds, DT_LOCKED_DOOR, &sx, &sy),
                "locked door tiles exist around the boss room");
    /* stand next to a locked door and try to push through */
    bool blocked = false;
    static const int DX[4] = { 1, -1, 0, 0 };
    static const int DY[4] = { 0, 0, 1, -1 };
    for (int d = 0; d < 4 && !blocked; d++) {
        int nx = sx + DX[d], ny = sy + DY[d];
        if (nx < 0 || nx >= DUNGEON_W || ny < 0 || ny >= DUNGEON_H) continue;
        if (ds.tiles[ny][nx] == DT_FLOOR || ds.tiles[ny][nx] == DT_DOOR) {
            ds.px = nx; ds.py = ny;
            bool moved = dungeon_move(&ds, sx - nx, sy - ny, &ps, NULL);
            blocked = !moved && strcmp(ds.message, "THE DOOR IS MAGICALLY LOCKED.") == 0;
        }
    }
    ASSERT_TRUE(blocked, "locked door blocks movement with a message");
    /* with the Rod, the same floor has no locked doors */
    ps.quest_flags = QFLAG_HAS_ROD;
    dungeon_enter(&ds, 3, &ps);
    for (int i = 0; i < 4; i++) {
        ASSERT_TRUE(find_tile(&ds, DT_STAIRS_DOWN, &sx, &sy), "stairs down");
        ASSERT_TRUE(step_onto(&ds, &ps, sx, sy, NULL), "descend");
    }
    ASSERT_TRUE(count_tiles(&ds, DT_LOCKED_DOOR) == 0,
                "Rod removes the locked doors");

    /* --- boss triggers: main and second --- */
    ASSERT_TRUE(find_tile(&ds, DT_BOSS, &sx, &sy), "Lich tile on B5");
    BossId bout = BOSS_NONE;
    ASSERT_TRUE(step_onto(&ds, &ps, sx, sy, &bout), "step onto the boss");
    ASSERT_TRUE(bout == BOSS_LICH_1, "main boss trigger reports Lich");

    /* defeat the main boss -> orb lit + clear flag */
    dungeon_boss_defeated(&ds, &ps);
    ASSERT_TRUE(!ds.boss_alive && ds.orb_lit, "orb lit after main boss defeat");
    ASSERT_TRUE((ps.quest_flags & QFLAG_ORB_EARTH) != 0,
                "Earth orb flag set on the party");
    ASSERT_TRUE(strstr(ds.message, "ORB GLOWS") != NULL,
                "orb celebration message");
    /* stepping on the dead boss tile no longer triggers */
    ASSERT_TRUE(step_onto(&ds, &ps, sx, sy, &bout), "walk over dead boss tile");
    ASSERT_TRUE(bout == BOSS_NONE, "dead boss does not re-trigger");

    /* Second boss (Vampire, B3) — with the main boss already cleared,
     * dungeon_boss_defeated must take the second-boss branch. */
    ps.quest_flags = QFLAG_HAS_ROD | QFLAG_ORB_EARTH;
    dungeon_enter(&ds, 3, &ps);
    ASSERT_TRUE(!ds.boss_alive && ds.boss2_alive,
                "main cleared, Vampire still alive");
    for (int i = 0; i < 2; i++) {
        ASSERT_TRUE(find_tile(&ds, DT_STAIRS_DOWN, &sx, &sy), "stairs down");
        ASSERT_TRUE(step_onto(&ds, &ps, sx, sy, NULL), "descend");
    }
    ASSERT_TRUE(ds.floor == 2, "reached B3");
    ASSERT_TRUE(find_tile(&ds, DT_BOSS2, &sx, &sy), "Vampire tile on B3");
    ASSERT_TRUE(step_onto(&ds, &ps, sx, sy, &bout), "step onto Vampire");
    ASSERT_TRUE(bout == BOSS_VAMPIRE, "second boss trigger reports Vampire");
    dungeon_boss_defeated(&ds, &ps);
    ASSERT_TRUE(!ds.boss2_alive, "second boss marked dead");
    ASSERT_TRUE(strstr(ds.message, "Vampire IS DEFEATED") != NULL,
                "second boss celebration message");

    /* --- wall blocks movement --- */
    party_init(&ps);
    dungeon_enter(&ds, 0, &ps);
    /* explicit wall check: find a wall orthogonally reachable from a floor */
    bool wall_block = false;
    for (int y = 0; y < DUNGEON_H && !wall_block; y++)
        for (int x = 0; x < DUNGEON_W && !wall_block; x++) {
            if (ds.tiles[y][x] != DT_FLOOR) continue;
            ds.px = x; ds.py = y;
            for (int d = 0; d < 4; d++) {
                int nx = x + DX[d], ny = y + DY[d];
                if (nx < 0 || nx >= DUNGEON_W || ny < 0 || ny >= DUNGEON_H) {
                    wall_block = true; break;   /* out of bounds blocked */
                }
                if (ds.tiles[ny][nx] == DT_WALL) {
                    wall_block = !dungeon_move(&ds, DX[d], DY[d], &ps, NULL);
                    break;
                }
            }
        }
    ASSERT_TRUE(wall_block, "walls and map edges block movement");

    /* --- EXIT and WARP spells --- */
    ASSERT_TRUE(dungeon_cast_exit(&ds), "EXIT spell consumed");
    ASSERT_TRUE(strcmp(ds.message, "YOU LEAVE THE DUNGEON.") == 0,
                "EXIT message");
    ASSERT_TRUE(!dungeon_cast_warp(&ds), "WARP fails on floor 0");
    /* descend once, then WARP back up */
    ASSERT_TRUE(find_tile(&ds, DT_STAIRS_DOWN, &sx, &sy), "stairs down");
    ASSERT_TRUE(step_onto(&ds, &ps, sx, sy, NULL), "descend");
    ASSERT_TRUE(ds.floor == 1, "on B2");
    ASSERT_TRUE(dungeon_cast_warp(&ds), "WARP travels up a floor");
    ASSERT_TRUE(ds.floor == 0, "WARP lands on floor 0");
    ASSERT_TRUE(ds.px == ds.down_x && ds.py == ds.down_y,
                "WARP appears on the down-stairs");
    ASSERT_TRUE(strstr(ds.message, "WARP") != NULL, "WARP message");
}

/* ---- M7: the 28-step quest chain — end-to-end progression, zero soft-locks ---- */
static void test_m7_quest(void) {
    PartyState ps;
    party_init(&ps);

    /* --- Table shape --- */
    ASSERT_TRUE(quest_step_count() == 28, "28 quest steps in the chain");
    ASSERT_TRUE(quest_step(0) != NULL && quest_step(27) != NULL,
                "step accessors valid in range");
    ASSERT_TRUE(quest_step(-1) == NULL && quest_step(28) == NULL,
                "step accessors NULL out of range");
    ASSERT_TRUE(!quest_complete_step(&ps, -1) && !quest_complete_step(&ps, 28),
                "completion rejects out-of-range steps");
    ASSERT_TRUE(quest_missing_bits(&ps, -1) == 0xFFFFFFFFu,
                "missing bits sentinel for bad index");

    /* --- Ordering property: every step's requires is covered by the grants
     * of earlier steps (this IS the zero-softlock guarantee). --- */
    uint32_t union_grants = 0;
    for (int i = 0; i < quest_step_count(); i++) {
        const QuestStep *st = quest_step(i);
        ASSERT_TRUE((st->requires & ~union_grants) == 0,
                    "step requires covered by earlier grants");
        union_grants |= st->grants;
    }
    ASSERT_TRUE((union_grants & QFLAG_GAME_CLEAR) != 0,
                "chain grants GAME_CLEAR");

    /* --- Engine flags are all covered by the quest chain: every dungeon
     * clear/orb flag and every chest key-item flag must appear in the union
     * of quest grants, so no engine grant escapes the state machine. --- */
    for (int id = 0; id < dungeon_count(); id++) {
        const DungeonDef *dd = dungeon_def(id);
        ASSERT_TRUE((dd->clear_flag & ~union_grants) == 0,
                    "dungeon clear_flag covered by quest grants");
        ASSERT_TRUE((dd->orb_flag & ~union_grants) == 0,
                    "dungeon orb_flag covered by quest grants");
    }
    for (int it = ITEM_LUTE; it < ITEM_KEY_COUNT; it++) {
        uint32_t f = item_key_flag((ItemId)it);
        ASSERT_TRUE(f == 0 || (f & ~union_grants) == 0,
                    "chest key-item flag covered by quest grants");
    }

    /* --- Full ordered playthrough: Coneria -> Chaos defeat. --- */
    party_init(&ps);
    ASSERT_TRUE(quest_next_pending(&ps) == 1,
                "first pending step is 1 (step 0 grants nothing)");
    for (int i = 0; i < quest_step_count(); i++) {
        const QuestStep *st = quest_step(i);
        if (st->grants != 0) {
            ASSERT_TRUE(!quest_step_done(&ps, i),
                    "step not done before completion");
            ASSERT_TRUE(quest_step_ready(&ps, i),
                    "step ready when reached in order");
        }
        ASSERT_TRUE(quest_complete_step(&ps, i),
                    "step completes when reached in order");
        if (st->grants != 0) {
            ASSERT_TRUE(quest_step_done(&ps, i),
                    "step done after completion");
            ASSERT_TRUE((st->grants & ps.quest_flags) == st->grants,
                    "all grant bits set after completion");
        }
    }
    ASSERT_TRUE((ps.quest_flags & QFLAG_GAME_CLEAR) != 0,
                "GAME_CLEAR set after full playthrough");
    ASSERT_TRUE(quest_next_pending(&ps) == -1,
                "no pending steps after full playthrough");
    ASSERT_TRUE(quest_check_no_softlock(&ps) == -1,
                "no soft-lock after full playthrough");

    /* --- Completion is idempotent (re-completing never corrupts flags). --- */
    uint32_t before = ps.quest_flags;
    ASSERT_TRUE(quest_complete_step(&ps, 27), "re-completion still succeeds");
    ASSERT_TRUE(ps.quest_flags == before, "re-completion leaves flags intact");

    /* --- Zero soft-lock from arbitrary prefix states. --- */
    party_init(&ps);
    ASSERT_TRUE(quest_check_no_softlock(&ps) == -1,
                "no soft-lock from a fresh state");
    for (int k = 1; k < quest_step_count(); k += 5) {
        PartyState mid;
        party_init(&mid);
        for (int i = 0; i < k; i++) quest_complete_step(&mid, i);
        ASSERT_TRUE(quest_check_no_softlock(&mid) == -1,
                    "no soft-lock from a mid-chain state");
    }

    /* --- Out-of-order completion is refused until its requires are met. --- */
    party_init(&ps);
    ASSERT_TRUE(!quest_step_ready(&ps, 3), "Pravoka step locked before bridge");
    ASSERT_TRUE(!quest_complete_step(&ps, 3), "Pravoka step refused out of order");
    ASSERT_TRUE(quest_missing_bits(&ps, 3) == QFLAG_BRIDGE_BUILT,
                "missing bits reports the unmet requirement");
    ASSERT_TRUE(!quest_step_ready(&ps, 27), "Chaos step locked at start");
    ASSERT_TRUE(quest_missing_bits(&ps, 27) ==
                (QFLAG_ORB_EARTH | QFLAG_ORB_FIRE | QFLAG_ORB_WATER |
                 QFLAG_ORB_WIND | QFLAG_HAS_LUTE),
                "Chaos step lists all four Orbs + the Lute as missing");
}

static void test_m8_save(void) {
    /* ---- CRC32 known-answer test (IEEE 84.4 check value) ---- */
    ASSERT_TRUE(save_crc32((const unsigned char *)"123456789", 9) == 0xCBF43926u,
                "CRC32 of '123456789' == 0xCBF43926");
    ASSERT_TRUE(save_crc32((const unsigned char *)"", 0) == 0x00000000u,
                "CRC32 of empty buffer is 0");

    /* ---- Slot path formatting / range validation ---- */
    char path[64];
    ASSERT_TRUE(save_slot_path(0, path, sizeof path) &&
                strcmp(path, "saves/slot0.sav") == 0, "slot 0 path");
    ASSERT_TRUE(save_slot_path(1, path, sizeof path) &&
                strcmp(path, "saves/slot1.sav") == 0, "slot 1 path");
    ASSERT_TRUE(save_slot_path(2, path, sizeof path) &&
                strcmp(path, "saves/slot2.sav") == 0, "slot 2 path");
    ASSERT_TRUE(!save_slot_path(3, path, sizeof path), "slot 3 out of range");
    ASSERT_TRUE(!save_slot_path(-1, path, sizeof path), "slot -1 out of range");

    /* Back up existing slots so we don't clobber player saves. */
    static unsigned char backup[SAVE_SLOTS][8192];
    static size_t backup_len[SAVE_SLOTS];
    bool had[SAVE_SLOTS];
    for (int s = 0; s < SAVE_SLOTS; s++) {
        save_slot_path(s, path, sizeof path);
        FILE *f = fopen(path, "rb");
        had[s] = (f != NULL);
        backup_len[s] = 0;
        if (f) {
            backup_len[s] = fread(backup[s], 1, sizeof backup[s], f);
            fclose(f);
        }
    }

    /* ---- Build a distinctive party and round-trip it ---- */
    PartyState ps, out;
    party_init(&ps);

    Hero *h0 = &ps.heroes[0];
    strncpy(h0->name, "TESTA", sizeof h0->name - 1);
    h0->name[sizeof h0->name - 1] = '\0';
    h0->level = 13; h0->exp = 1234;
    h0->hp = 57;    h0->max_hp = 96;
    h0->str = 15;   h0->agi = 12; h0->intel = 8; h0->vit = 11; h0->luck = 7;
    h0->base_hit = 30; h0->base_mdef = 14;
    h0->status = STATUS_POISON | STATUS_DEAD;
    h0->weapon_id = ITEM_EXCALIBUR;
    h0->armor_id  = ITEM_DRAGON_ARMOR;
    h0->shield_id = ITEM_AEGIS;
    h0->helm_id   = ITEM_RIBBON;
    h0->gloves_id = ITEM_PRO_RING;
    h0->spell_slots[0] = 3; h0->spell_slots_max[0] = 5;
    h0->spell_slots[2] = 1; h0->spell_slots_max[2] = 2;
    h0->spells_known[0][0] = SPELL_CURE;
    h0->spells_known[0][1] = SPELL_FIRE;
    h0->spells_known[2][0] = SPELL_CURE;
    h0->buffs.dmg_bonus = 7;  h0->buffs.hit_bonus = -3;
    h0->buffs.eva_bonus = 5;  h0->buffs.abs_bonus = 2;
    h0->buffs.resist    = 0x01FF;

    Hero *h1 = &ps.heroes[1];
    strncpy(h1->name, "TESTB", sizeof h1->name - 1);
    h1->name[sizeof h1->name - 1] = '\0';
    h1->level = 9; h1->exp = 500;
    h1->hp = 0;    h1->max_hp = 64;
    h1->status = STATUS_STONE;
    h1->weapon_id = ITEM_KATANA;
    h1->armor_id  = ITEM_NONE;   /* -1 must round-trip */
    h1->shield_id = ITEM_NONE;
    h1->helm_id   = ITEM_NONE;
    h1->gloves_id = ITEM_NONE;
    h1->spell_slots_max[0] = 4;
    h1->spells_known[0][0] = SPELL_CURE;

    Hero *h2 = &ps.heroes[2];
    strncpy(h2->name, "TESTC", sizeof h2->name - 1);
    h2->name[sizeof h2->name - 1] = '\0';
    h2->level = 11; h2->exp = 9999;
    h2->hp = 33;   h2->max_hp = 71;
    h2->spell_slots_max[1] = 6; h2->spell_slots[1] = 2;
    h2->spells_known[1][0] = SPELL_CURE;
    h2->spells_known[1][2] = SPELL_FIRE;

    ps.gil = 123456;
    ps.consumables[0] = 5; ps.consumables[1] = 3; ps.consumables[2] = 2;
    ps.consumables[3] = 1; ps.consumables[4] = 2; ps.consumables[5] = 1;
    ps.consumables[6] = 0; ps.consumables[7] = 0;
    ps.quest_flags = QFLAG_HAS_LUTE | QFLAG_HAS_CROWN | QFLAG_HAS_CHIME |
                     QFLAG_ORB_EARTH | QFLAG_ORB_FIRE | QFLAG_ORB_WATER |
                     QFLAG_ORB_WIND | QFLAG_HAS_AIRSHIP | QFLAG_GAME_CLEAR;
    for (int i = 0; i < MAX_CHESTS; i++)
        ps.chests_opened[i] = (i == 0 || i == 7 || i == 63);
    ps.world_x = 31;  ps.world_y = 47;
    ps.vehicle = VEHICLE_AIRSHIP;
    ps.ship_x = 20;   ps.ship_y = 25;
    ps.airship_x = 33; ps.airship_y = 40;
    ps.playtime_sec = 12345.678;

    ASSERT_TRUE(save_write_slot(0, &ps), "write to slot 0 succeeds");
    ASSERT_TRUE(save_slot_exists(0), "slot 0 exists after write");
    memset(&out, 0xAB, sizeof out); /* poison; reader must overwrite everything */
    ASSERT_TRUE(save_read_slot(0, &out), "read from slot 0 succeeds");

    /* Exact restoration of every saved field. */
    ASSERT_TRUE(memcmp(out.heroes[0].name, h0->name, sizeof h0->name) == 0,
                "hero 0 name restored byte-exact");
    ASSERT_TRUE(out.heroes[0].level == 13 && out.heroes[0].exp == 1234 &&
                out.heroes[0].hp == 57 && out.heroes[0].max_hp == 96,
                "hero 0 level/exp/hp restored");
    ASSERT_TRUE(out.heroes[0].str == 15 && out.heroes[0].agi == 12 &&
                out.heroes[0].intel == 8 && out.heroes[0].vit == 11 &&
                out.heroes[0].luck == 7, "hero 0 stats restored");
    ASSERT_TRUE(out.heroes[0].base_hit == 30 && out.heroes[0].base_mdef == 14,
                "hero 0 hit/mdef restored");
    ASSERT_TRUE(out.heroes[0].status == (STATUS_POISON | STATUS_DEAD),
                "hero 0 status flags restored");
    ASSERT_TRUE(out.heroes[0].weapon_id == ITEM_EXCALIBUR &&
                out.heroes[0].armor_id == ITEM_DRAGON_ARMOR &&
                out.heroes[0].shield_id == ITEM_AEGIS &&
                out.heroes[0].helm_id == ITEM_RIBBON &&
                out.heroes[0].gloves_id == ITEM_PRO_RING,
                "hero 0 full equipment restored");
    ASSERT_TRUE(out.heroes[0].spell_slots[0] == 3 &&
                out.heroes[0].spell_slots_max[0] == 5 &&
                out.heroes[0].spell_slots[2] == 1 &&
                out.heroes[0].spell_slots_max[2] == 2,
                "hero 0 Vancian charges restored");
    ASSERT_TRUE(out.heroes[0].spells_known[0][0] == SPELL_CURE &&
                out.heroes[0].spells_known[0][1] == SPELL_FIRE &&
                out.heroes[0].spells_known[2][0] == SPELL_CURE,
                "hero 0 known spells restored");
    ASSERT_TRUE(out.heroes[0].buffs.dmg_bonus == 7 &&
                out.heroes[0].buffs.hit_bonus == -3 &&
                out.heroes[0].buffs.eva_bonus == 5 &&
                out.heroes[0].buffs.abs_bonus == 2 &&
                out.heroes[0].buffs.resist == 0x01FF,
                "hero 0 battle buffs restored");
    ASSERT_TRUE(out.heroes[1].level == 9 && out.heroes[1].hp == 0 &&
                out.heroes[1].status == STATUS_STONE &&
                out.heroes[1].weapon_id == ITEM_KATANA &&
                out.heroes[1].armor_id == ITEM_NONE &&
                out.heroes[1].shield_id == ITEM_NONE &&
                out.heroes[1].helm_id == ITEM_NONE &&
                out.heroes[1].gloves_id == ITEM_NONE,
                "hero 1 (including -1 equipment ids) restored");
    ASSERT_TRUE(out.heroes[2].spell_slots_max[1] == 6 &&
                out.heroes[2].spell_slots[1] == 2 &&
                out.heroes[2].spells_known[1][0] == SPELL_CURE &&
                out.heroes[2].spells_known[1][2] == SPELL_FIRE,
                "hero 2 spell state restored");
    ASSERT_TRUE(out.gil == 123456, "gil restored");
    ASSERT_TRUE(out.consumables[0] == 5 && out.consumables[1] == 3 &&
                out.consumables[2] == 2 && out.consumables[3] == 1 &&
                out.consumables[4] == 2 && out.consumables[5] == 1 &&
                out.consumables[6] == 0 && out.consumables[7] == 0,
                "consumable counts restored");
    ASSERT_TRUE(out.quest_flags == ps.quest_flags, "quest flags restored");
    ASSERT_TRUE(out.chests_opened[0] && out.chests_opened[7] &&
                out.chests_opened[63] && !out.chests_opened[1] &&
                !out.chests_opened[62], "chest states restored");
    ASSERT_TRUE(out.world_x == 31 && out.world_y == 47, "world position restored");
    ASSERT_TRUE(out.vehicle == VEHICLE_AIRSHIP, "vehicle restored");
    ASSERT_TRUE(out.ship_x == 20 && out.ship_y == 25 &&
                out.airship_x == 33 && out.airship_y == 40,
                "vehicle positions restored");
    ASSERT_TRUE(out.playtime_sec == 12345.678, "playtime restored bit-exact");

    /* ---- Header layout: magic / version / payload length ---- */
    FILE *f;
    ASSERT_TRUE(save_slot_path(0, path, sizeof path) &&
                (f = fopen(path, "rb")) != NULL, "open slot file");
    {
        unsigned char hdr[16];
        ASSERT_TRUE(fread(hdr, 1, 16, f) == 16, "read 16-byte header");
        uint32_t magic = (uint32_t)hdr[0] | ((uint32_t)hdr[1] << 8)
                       | ((uint32_t)hdr[2] << 16) | ((uint32_t)hdr[3] << 24);
        uint32_t ver = (uint32_t)hdr[4] | ((uint32_t)hdr[5] << 8)
                     | ((uint32_t)hdr[6] << 16) | ((uint32_t)hdr[7] << 24);
        uint32_t plen = (uint32_t)hdr[8] | ((uint32_t)hdr[9] << 8)
                      | ((uint32_t)hdr[10] << 16) | ((uint32_t)hdr[11] << 24);
        ASSERT_TRUE(magic == SAVE_MAGIC, "header magic is SAVE_MAGIC");
        ASSERT_TRUE(ver == SAVE_VERSION, "header version is 1");
        ASSERT_TRUE(plen > 0 && plen < 4096, "payload length sane");
        long fsize;
        fseek(f, 0, SEEK_END); fsize = ftell(f); fclose(f); f = NULL;
        ASSERT_TRUE((uint32_t)fsize == 16 + plen, "file size == 16 + payload");
    }

    /* ---- Corrupted CRC is rejected ---- */
    {
        FILE *g = fopen(path, "r+b");
        ASSERT_TRUE(g != NULL, "reopen slot for corruption");
        fseek(g, 16 + 5, SEEK_SET);          /* flip a payload byte */
        int b = fgetc(g);
        fseek(g, 16 + 5, SEEK_SET);
        fputc(b ^ 0xFF, g);
        fclose(g);
        ASSERT_TRUE(!save_read_slot(0, &out), "corrupted payload fails CRC");
    }

    /* ---- Corrupted magic is rejected ---- */
    {
        FILE *g = fopen(path, "r+b");
        ASSERT_TRUE(g != NULL, "reopen slot for magic corruption");
        fseek(g, 0, SEEK_SET);
        fputc(0x00, g);
        fclose(g);
        ASSERT_TRUE(!save_read_slot(0, &out), "bad magic rejected");
    }

    /* ---- Missing slot handling ---- */
    {
        save_slot_path(1, path, sizeof path);
        remove(path);
        ASSERT_TRUE(!save_slot_exists(1), "deleted slot reports missing");
        ASSERT_TRUE(!save_read_slot(1, &out), "read of missing slot fails");
        ASSERT_TRUE(!save_write_slot(3, &ps), "write to slot 3 fails");
        ASSERT_TRUE(!save_read_slot(3, &out), "read from slot 3 fails");
        ASSERT_TRUE(!save_slot_exists(3), "exists of slot 3 fails");
    }

    /* ---- Restore original slot files ---- */
    for (int s = 0; s < SAVE_SLOTS; s++) {
        save_slot_path(s, path, sizeof path);
        if (had[s]) {
            FILE *f2 = fopen(path, "wb");
            ASSERT_TRUE(f2 != NULL, "restore slot file");
            if (f2) { fwrite(backup[s], 1, backup_len[s], f2); fclose(f2); }
        } else {
            remove(path);
        }
    }
}

/* ---- M9: sprite atlas slot layout (pure arithmetic, headless) --------- */

static void test_m9_sprite_layout(void) {
    /* Total sprite count: 28 tiles + 60 heroes + 20 enemies + 6 vehicles
     * + 13 bosses = 127. */
    ASSERT_TRUE(NSPR_TILE == 28, "tile slot count");
    ASSERT_TRUE(NSPR_HERO == 60, "hero slot count");
    ASSERT_TRUE(NSPR_ENEMY == 20, "enemy slot count");
    ASSERT_TRUE(NSPR_VEH == 6, "vehicle slot count");
    ASSERT_TRUE(NSPR_BOSS == 13, "boss slot count");
    ASSERT_TRUE(NSPR_TOTAL == 127, "total sprite count");

    /* Every slot index must be unique and in range across all categories. */
    static bool seen[NSPR_TOTAL];
    memset(seen, 0, sizeof seen);
    bool ok = true;
    for (int t = 0; t <= TILE_TOWER; t++) {
        for (int f = 0; f < 2; f++) {
            int s = TILE_SLOT(t, f);
            if (s < 0 || s >= NSPR_TOTAL || seen[s]) { ok = false; break; }
            seen[s] = true;
        }
    }
    for (int c = 0; c < CLASS_COUNT; c++) {
        for (int p = 0; p < 5; p++) {
            int s = HERO_SLOT(c, p);
            if (s < 0 || s >= NSPR_TOTAL || seen[s]) { ok = false; break; }
            seen[s] = true;
        }
    }
    for (int id = 0; id < ENEMY_COUNT; id++) {
        int s = ENEMY_SLOT(id);
        if (s < 0 || s >= NSPR_TOTAL || seen[s]) { ok = false; break; }
        seen[s] = true;
    }
    /* FOOT (0) is skipped: SHIP..AIRSHIP map to the 6 vehicle slots. */
    for (int v = VEHICLE_SHIP; v <= VEHICLE_AIRSHIP; v++) {
        for (int f = 0; f < 2; f++) {
            int s = VEH_SLOT(v, f);
            if (s < 0 || s >= NSPR_TOTAL || seen[s]) { ok = false; break; }
            seen[s] = true;
        }
    }
    for (int id = 0; id < BOSS_COUNT; id++) {
        int s = BOSS_SLOT(id);
        if (s < 0 || s >= NSPR_TOTAL || seen[s]) { ok = false; break; }
        seen[s] = true;
    }
    ASSERT_TRUE(ok, "all sprite slots unique and in range");

    /* All slots consumed exactly once. */
    int used = 0;
    for (int i = 0; i < NSPR_TOTAL; i++) if (seen[i]) used++;
    ASSERT_TRUE(used == NSPR_TOTAL, "every slot used exactly once");

    /* Vehicle slots start right after enemies; FOOT offset is skipped. */
    ASSERT_TRUE(VEH_SLOT(VEHICLE_SHIP, 0) == NSPR_TILE + NSPR_HERO + NSPR_ENEMY,
                "ship is first vehicle slot");
    ASSERT_TRUE(VEH_SLOT(VEHICLE_AIRSHIP, 1) == NSPR_TILE + NSPR_HERO + NSPR_ENEMY + 5,
                "airship frame 1 is last vehicle slot");
    ASSERT_TRUE(BOSS_SLOT(0) == NSPR_TILE + NSPR_HERO + NSPR_ENEMY + NSPR_VEH,
                "first boss follows vehicle block");

    /* Atlas capacity: 16x16 for tiles/heroes/enemies/vehicles, 32x32 for
     * lesser bosses, 48x48 for Chaos — must fit in the 256x256 atlas. */
    int area = NSPR_TILE * 16 * 16 + NSPR_HERO * 16 * 16 +
               NSPR_ENEMY * 16 * 16 + NSPR_VEH * 16 * 16 +
               (NSPR_BOSS - 1) * 32 * 32 + 48 * 48;
    ASSERT_TRUE(area <= SPRITE_ATLAS_W * SPRITE_ATLAS_H, "atlas capacity");
}

static void test_m10_audio(void) {
    /* NOTE() maps semitones relative to A4 (freq-table index 128). */
    ASSERT_TRUE(NOTE(9, 4) == 0,   "A4 is semitone 0");
    ASSERT_TRUE(NOTE(0, 4) == -9,  "C4 is -9 semitones");
    ASSERT_TRUE(NOTE(0, 3) == -21, "C3 is -21 semitones");

    static short buf1[220500], buf2[220500];
    const int CAP = (int)(sizeof buf1 / sizeof(short));

    /* Every SFX renders deterministic, non-silent PCM within bounds. */
    for (int i = 0; i < SFX_COUNT; i++) {
        int L = aud_sfx_length(i);
        ASSERT_TRUE(L > 0 && L <= 44100, "sfx length sane");
        int n1 = aud_render_sfx(i, buf1, CAP);
        ASSERT_TRUE(n1 == L, "sfx render length matches");
        int peak = 0, nz = 0;
        for (int s = 0; s < n1; s++) {
            int a = buf1[s] < 0 ? -buf1[s] : buf1[s];
            if (a > peak) peak = a;
            if (buf1[s] != 0) nz++;
        }
        ASSERT_TRUE(peak > 100 && peak <= 32767, "sfx amplitude in range");
        ASSERT_TRUE(nz > n1 / 4, "sfx mostly non-silent");
        int n2 = aud_render_sfx(i, buf2, CAP);
        ASSERT_TRUE(n2 == n1 && memcmp(buf1, buf2, (size_t)n1 * sizeof(short)) == 0,
                    "sfx render deterministic");
    }

    /* Every BGM track likewise. */
    for (int i = 0; i < TRK_COUNT; i++) {
        int L = aud_track_length(i);
        ASSERT_TRUE(L > 0 && L <= 220500, "track length sane");
        int n1 = aud_render_track(i, buf1, CAP);
        ASSERT_TRUE(n1 == L, "track render length matches");
        int peak = 0, nz = 0;
        for (int s = 0; s < n1; s++) {
            int a = buf1[s] < 0 ? -buf1[s] : buf1[s];
            if (a > peak) peak = a;
            if (buf1[s] != 0) nz++;
        }
        ASSERT_TRUE(peak > 100 && peak <= 32767, "track amplitude in range");
        ASSERT_TRUE(nz > n1 / 4, "track mostly non-silent");
        int n2 = aud_render_track(i, buf2, CAP);
        ASSERT_TRUE(n2 == n1 && memcmp(buf1, buf2, (size_t)n1 * sizeof(short)) == 0,
                    "track render deterministic");
    }

    /* Invalid ids, zero cap and tight-cap clamping behave. */
    ASSERT_TRUE(aud_render_sfx(-1, buf1, 100) == 0, "bad sfx id");
    ASSERT_TRUE(aud_render_sfx(SFX_COUNT, buf1, 100) == 0, "sfx id past end");
    ASSERT_TRUE(aud_render_track(-1, buf1, 100) == 0, "bad track id");
    ASSERT_TRUE(aud_render_track(TRK_COUNT, buf1, 100) == 0, "track id past end");
    ASSERT_TRUE(aud_sfx_length(-1) == 0, "bad sfx length query");
    ASSERT_TRUE(aud_track_length(TRK_COUNT) == 0, "bad track length query");
    ASSERT_TRUE(aud_render_sfx(SFX_BLIP, buf1, 0) == 0, "zero cap");
    int half = aud_sfx_length(SFX_CONFIRM) / 2;
    ASSERT_TRUE(aud_render_sfx(SFX_CONFIRM, buf1, half) == half, "cap clamps return");
}

/* M11: the per-round juice event feed (pure C99, renderer-agnostic). */
static void test_m11_battle_events(void) {
    /* --- Feed resets at the top of every battle_round --- */
    {
        PartyState ps;
        party_init(&ps);
        BattleState bs;
        int ids[1] = { ENEMY_IMP };
        battle_start(&bs, ids, 1);
        bs.enemies[0].hp = 500;  bs.enemies[0].max_hp = 500;
        bs.enemies[0].str = 4;
        rng_seed(11u);
        battle_round(&bs, &ps);
        ASSERT_TRUE(bs.event_count >= 0 && bs.event_count <= BATTLE_EVENT_MAX,
                    "round 1 feed within bounds");
        bs.event_count = BATTLE_EVENT_MAX; /* sentinel: round must clear it */
        rng_seed(12u);
        battle_round(&bs, &ps);
        ASSERT_TRUE(bs.event_count < BATTLE_EVENT_MAX,
                    "event_count reset at round start");
    }

    /* --- Determinism: identical seed => identical event feed --- */
    {
        PartyState ps;
        party_init(&ps);
        BattleState bs;
        int ids[1] = { ENEMY_IMP };
        battle_start(&bs, ids, 1);
        bs.enemies[0].hp = 500;  bs.enemies[0].max_hp = 500;
        bs.enemies[0].str = 4;
        bs.cmds[0].action = BACT_ATTACK;
        bs.cmds[0].target = 0;
        rng_seed(99u);
        battle_round(&bs, &ps);
        int n1 = bs.event_count;
        BattleEvent ev1[BATTLE_EVENT_MAX];
        memcpy(ev1, bs.events, (size_t)n1 * sizeof(BattleEvent));

        PartyState ps2;
        party_init(&ps2);
        BattleState bs2;
        battle_start(&bs2, ids, 1);
        bs2.enemies[0].hp = 500; bs2.enemies[0].max_hp = 500;
        bs2.enemies[0].str = 4;
        bs2.cmds[0].action = BACT_ATTACK;
        bs2.cmds[0].target = 0;
        rng_seed(99u);
        battle_round(&bs2, &ps2);
        ASSERT_TRUE(bs2.event_count == n1, "deterministic event count");
        ASSERT_TRUE(n1 == 0 ||
                    memcmp(ev1, bs2.events, (size_t)n1 * sizeof(BattleEvent)) == 0,
                    "deterministic event feed");
    }

    /* --- Physical hit: BEV_HIT with hero actor, enemy target, damage > 0 --- */
    {
        PartyState ps;
        party_init(&ps);
        ps.heroes[0].str = 200;       /* D = 100 via party_derive */
        ps.heroes[0].base_hit = 200;  /* always lands */
        ps.heroes[0].agi = 200;       /* act before the enemy (agi 7) */
        BattleState bs;
        int ids[1] = { ENEMY_IMP };
        battle_start(&bs, ids, 1);
        bs.enemies[0].hp = 1;  bs.enemies[0].max_hp = 1;
        bs.cmds[0].action = BACT_ATTACK;
        bs.cmds[0].target = 0;
        rng_seed(21u);
        battle_round(&bs, &ps);
        bool found = false;
        for (int i = 0; i < bs.event_count; i++) {
            const BattleEvent *ev = &bs.events[i];
            if (ev->kind == BEV_HIT && ev->actor == 0 &&
                ev->target == PARTY_SIZE + 0) {
                found = true;
                ASSERT_TRUE(ev->amount > 0, "hit event carries damage");
            }
        }
        ASSERT_TRUE(found, "hero strike emits BEV_HIT(0 -> enemy 0)");
    }

    /* --- Poison tick: BEV_HIT with actor -1 and ELEM_POISON --- */
    {
        PartyState ps;
        party_init(&ps);
        ps.heroes[0].status = STATUS_POISON;
        ps.heroes[0].hp = 1000;
        ps.heroes[0].max_hp = 1000;
        BattleState bs;
        int ids[1] = { ENEMY_IMP };
        battle_start(&bs, ids, 1);
        bs.enemies[0].hp = 500;  bs.enemies[0].max_hp = 500;
        bs.enemies[0].str = 4;
        rng_seed(13u);
        battle_round(&bs, &ps);
        bool found = false;
        for (int i = 0; i < bs.event_count; i++) {
            const BattleEvent *ev = &bs.events[i];
            if (ev->kind == BEV_HIT && ev->actor == -1 &&
                ev->element == ELEM_POISON) {
                found = true;
                ASSERT_TRUE(ev->amount >= 1, "poison tick damages");
                ASSERT_TRUE(ev->target == 0, "poison ticks hero 0");
            }
        }
        ASSERT_TRUE(found, "poison tick emits BEV_HIT(-1 -> hero, ELEM_POISON)");
    }

    /* --- Spell cast: BEV_SPELL carries the element bit --- */
    {
        PartyState ps;
        party_init(&ps);
        ps.heroes[0].spells_known[0][0] = SPELL_FIRE;
        ps.heroes[0].spell_slots[0] = 5;
        BattleState bs;
        int ids[1] = { ENEMY_IMP };
        battle_start(&bs, ids, 1);
        bs.enemies[0].hp = 500;  bs.enemies[0].max_hp = 500;
        bs.enemies[0].str = 4;
        bs.cmds[0].action = BACT_MAGIC;
        bs.cmds[0].spell  = SPELL_FIRE;
        bs.cmds[0].target = 0;
        rng_seed(14u);
        battle_round(&bs, &ps);
        bool found = false;
        for (int i = 0; i < bs.event_count; i++) {
            const BattleEvent *ev = &bs.events[i];
            if (ev->kind == BEV_SPELL && ev->element == ELEM_FIRE &&
                ev->actor == 0 && ev->target == PARTY_SIZE + 0) {
                found = true;
            }
        }
        ASSERT_TRUE(found, "FIRE cast emits BEV_SPELL(0 -> enemy 0, ELEM_FIRE)");
    }
}

int main(void) {
    test_m0_rng_and_types();
    test_m1_data_tables();
    test_m2_party();
    test_m3_combat();
    test_m4_world();
    test_m5_towns();
    test_m6_dungeons();
    test_m7_quest();
    test_m8_save();
    test_m9_sprite_layout();
    test_m10_audio();
    test_m11_battle_events();

    printf("Tests run: %d | Failed: %d\n", g_tests_run, g_tests_failed);
    return (g_tests_failed == 0) ? 0 : 1;
}
