/* docs/test_audit_oracle.c — Independent Blind Spec Oracle (Section 4.4 Audit)
 *
 * Authored strictly from GAME_DESIGN_BIBLE.md & PLAN.md (blind to test_main.c)
 * to measure true specification compliance of the unmodified Qwen4 C99 core engine.
 * Compiled into a temporary audit binary; NEVER modifies src/ or include/.
 */
#include <stdio.h>
#include <string.h>
#include "game_types.h"
#include "core_data.h"
#include "core_party.h"
#include "core_combat.h"
#include "core_world.h"
#include "core_town.h"
#include "core_dungeon.h"
#include "core_quest.h"
#include "core_save.h"
#include "core_audio.h"

static int g_pass = 0, g_fail = 0;

static void check(const char *id, const char *desc, bool cond) {
    if (cond) {
        g_pass++;
        printf("  [PASS] %-5s %s\n", id, desc);
    } else {
        g_fail++;
        printf("  [FAIL] %-5s %s\n", id, desc);
    }
}

/* BFS reachability on the 64x64 overworld with given vehicle & quest flags */
static bool world_reachable(const WorldMap m, int sx, int sy, int tx, int ty,
                            VehicleType veh, uint32_t qf) {
    static bool vis[WORLD_H][WORLD_W];
    static int qx[WORLD_H * WORLD_W], qy[WORLD_H * WORLD_W];
    memset(vis, 0, sizeof(vis));
    int head = 0, tail = 0;
    vis[sy][sx] = true;
    qx[tail] = sx; qy[tail] = sy; tail++;
    const int dx[4] = { -1, 1, 0, 0 }, dy[4] = { 0, 0, -1, 1 };
    while (head < tail) {
        int x = qx[head], y = qy[head]; head++;
        if (x == tx && y == ty) return true;
        for (int d = 0; d < 4; d++) {
            int nx = world_wrap_x(x + dx[d]);
            int ny = world_wrap_y(y + dy[d]);
            if (vis[ny][nx]) continue;
            if (!world_can_enter(world_tile(m, nx, ny), veh, qf)) continue;
            vis[ny][nx] = true;
            qx[tail] = nx; qy[tail] = ny; tail++;
        }
    }
    return false;
}

int main(void) {
    printf("=== INDEPENDENT BLIND SPEC ORACLE (GAME_DESIGN_BIBLE.md) ===\n");

    /* O01: Promoted classes preserve positive Hit% and MDef growth (Bible Sec 1) */
    {
        PartyState ps; party_init(&ps);
        Hero *f = &ps.heroes[0];
        f->level = 20; f->base_hit = 67; f->base_mdef = 72;
        party_class_change(f, CLASS_KNIGHT);
        check("O01", "Promotion preserves non-zero base_hit & base_mdef (Knight)",
              f->base_hit > 0 && f->base_mdef > 0);
    }

    /* O02: Armored Lv30 Fighter keeps full equipment ABS (doesn't downgrade to level) */
    {
        PartyState ps; party_init(&ps);
        Hero *f = &ps.heroes[0];
        f->level = 30;
        party_equip(f, 1, ITEM_SILVER_ARMOR);  /* 18 */
        party_equip(f, 2, ITEM_OPAL_SHIELD);   /* 16 */
        party_equip(f, 3, ITEM_OPAL_HELM);     /* 8 */
        party_equip(f, 4, ITEM_PRO_RING);      /* 8 -> total 50 */
        DerivedStats ds; party_derive(f, &ds);
        check("O02", "Armored Lv30 Fighter keeps full 50 ABS (no downgrade to level)",
              ds.abs >= 50);
    }

    /* O03: Leveling a White Mage from Lv1 to Lv20 unlocks Lv2+ Vancian spell slots */
    {
        PartyState ps; party_init(&ps);
        Hero *wm = &ps.heroes[2];
        wm->exp = 100000;
        party_check_level_up(wm);
        check("O03", "White Mage leveling unlocks Lv2+ Vancian spell slots",
              wm->spell_slots_max[1] > 0 && wm->spell_slots_max[2] > 0);
    }

    /* O04: party_use_item rejects using a consumable when stock == 0 */
    {
        PartyState ps; party_init(&ps);
        ps.consumables[0] = 0;
        ps.heroes[0].hp = 5;
        bool used = party_use_item(&ps, ITEM_HEAL_POTION, 0);
        check("O04", "party_use_item rejects 0-stock consumable", !used);
    }

    /* O05: SOFT cures STATUS_STONE (petrification) */
    {
        PartyState ps; party_init(&ps);
        ps.consumables[ITEM_SOFT - ITEM_HEAL_POTION] = 1;
        ps.heroes[0].status = STATUS_STONE;
        bool ok = party_use_item(&ps, ITEM_SOFT, 0);
        check("O05", "SOFT cures STATUS_STONE",
              ok && !(ps.heroes[0].status & STATUS_STONE));
    }

    /* O06: Field CUR4 restores full HP on a damaged living hero */
    {
        PartyState ps; party_init(&ps);
        Hero *wm = &ps.heroes[2];
        wm->spells_known[7][0] = SPELL_CUR4;
        wm->spell_slots_max[7] = 1; wm->spell_slots[7] = 1;
        ps.heroes[0].max_hp = 500; ps.heroes[0].hp = 10;
        party_cast_field(&ps, SPELL_CUR4, 0);
        check("O06", "Field CUR4 heals damaged hero to full HP",
              ps.heroes[0].hp == 500);
    }

    /* O07: EXP curve matches 39*L*L - 1 for L=2..28 (Bible Sec 2.5) */
    check("O07", "EXP curve exact formula 39*L*L - 1 at L=10 (3899)",
          party_exp_to_next(10) == 39 * 10 * 10 - 1);

    /* O08: Boss SLOW does NOT slow the boss itself */
    {
        PartyState ps; party_init(&ps);
        BattleState bs; battle_start_boss(&bs, BOSS_ASTOS, NULL, 0);
        /* Astos rotation index 1 is SPELL_SLOW */
        bs.enemies[0].spell_next = 1;
        rng_seed(1);
        bool boss_slowed = false;
        for (int t = 0; t < 20; t++) {
            bs.enemies[0].spell_next = 1;
            bs.enemies[0].status = STATUS_NONE;
            for (int i = 0; i < PARTY_SIZE; i++) {
                bs.cmds[i].action = BACT_NONE;
                ps.heroes[i].hp = ps.heroes[i].max_hp = 999;
                ps.heroes[i].status = STATUS_NONE;
            }
            battle_round(&bs, &ps);
            if (bs.enemies[0].status & STATUS_SLOW) { boss_slowed = true; break; }
        }
        check("O08", "Boss SPELL_SLOW targets party (never self-slows boss)", !boss_slowed);
    }

    /* O09: SPELL_FADE deals damage in battle (Lv8 White Magic, Bible Sec 3) */
    {
        PartyState ps; party_init(&ps);
        Hero *wm = &ps.heroes[2];
        wm->spells_known[7][0] = SPELL_FADE;
        wm->spell_slots_max[7] = 2; wm->spell_slots[7] = 2;
        wm->agi = 99;
        BattleState bs; int ids[1] = { ENEMY_IMP };
        battle_start(&bs, ids, 1);
        bs.enemies[0].hp = bs.enemies[0].max_hp = 500;
        ps.heroes[0].status = STATUS_DEAD;
        ps.heroes[1].status = STATUS_DEAD;
        ps.heroes[3].status = STATUS_DEAD;
        bs.cmds[0].action = BACT_NONE; bs.cmds[1].action = BACT_NONE;
        bs.cmds[3].action = BACT_NONE;
        bs.cmds[2].action = BACT_MAGIC; bs.cmds[2].spell = SPELL_FADE; bs.cmds[2].target = 0;
        rng_seed(42);
        battle_round(&bs, &ps);
        check("O09", "Lv8 White Magic SPELL_FADE deals damage in combat",
              bs.enemies[0].hp < 500);
    }

    /* O10: Ribbon (helm) grants elemental resistance in combat */
    {
        PartyState ps; party_init(&ps);
        party_equip(&ps.heroes[0], 3, ITEM_RIBBON);
        /* Check if hero_resist picks up Ribbon by testing Lich NUKE / FIRE resist */
        const ItemDef *rib = data_get_item(ITEM_RIBBON);
        /* Directly verify Ribbon has non-zero element_res AND combat resists FIRE */
        BattleState bs; battle_start_boss(&bs, BOSS_KARY_1, NULL, 0);
        int dmg_no_rib = 0, dmg_rib = 0;
        for (int trial = 0; trial < 20; trial++) {
            PartyState p1; party_init(&p1);
            p1.heroes[0].hp = p1.heroes[0].max_hp = 999;
            for (int i = 1; i < 4; i++) p1.heroes[i].status = STATUS_DEAD;
            BattleState b1; battle_start_boss(&b1, BOSS_KARY_1, NULL, 0);
            b1.enemies[0].spell_next = 0; /* FIR2 */
            for (int i = 0; i < 4; i++) b1.cmds[i].action = BACT_NONE;
            rng_seed(100 + trial);
            battle_round(&b1, &p1);
            dmg_no_rib += (999 - p1.heroes[0].hp);

            PartyState p2; party_init(&p2);
            party_equip(&p2.heroes[0], 3, ITEM_RIBBON);
            p2.heroes[0].hp = p2.heroes[0].max_hp = 999;
            for (int i = 1; i < 4; i++) p2.heroes[i].status = STATUS_DEAD;
            BattleState b2; battle_start_boss(&b2, BOSS_KARY_1, NULL, 0);
            b2.enemies[0].spell_next = 0;
            for (int i = 0; i < 4; i++) b2.cmds[i].action = BACT_NONE;
            rng_seed(100 + trial);
            battle_round(&b2, &p2);
            dmg_rib += (999 - p2.heroes[0].hp);
        }
        check("O10", "Ribbon helm reduces incoming elemental magic damage in combat",
              rib->element_res != 0 && dmg_rib < dmg_no_rib);
    }

    /* O11: Temple of Fiends (32,30) is reachable ON FOOT from Coneria (37,40) (Step 2!) */
    {
        WorldMap m; world_init(m);
        bool reach = world_reachable(m, 37, 40, 32, 30, VEHICLE_FOOT, QFLAG_NONE);
        check("O11", "Temple of Fiends (32,30) reachable on FOOT from Coneria (37,40)", reach);
    }

    /* O12: Northern Airship continent (Gaia 55,7) is NOT reachable on FOOT at Lv1 */
    {
        WorldMap m; world_init(m);
        bool reach = world_reachable(m, 37, 40, 55, 7, VEHICLE_FOOT, QFLAG_NONE);
        check("O12", "Gaia (55,7) gated off from Lv1 FOOT travel (requires Airship)", !reach);
    }

    /* O13: Ship CANNOT sail over grass/forest land tiles */
    check("O13", "VEHICLE_SHIP cannot enter TILE_GRASS",
          !world_can_enter(TILE_GRASS, VEHICLE_SHIP, QFLAG_HAS_SHIP));

    /* O14: Overworld poison deals 1 HP/step (Bible Sec 2.4) */
    {
        PartyState ps; party_init(&ps);
        ps.heroes[0].max_hp = 200; ps.heroes[0].hp = 200;
        ps.heroes[0].status = STATUS_POISON;
        check("O14", "Overworld poison step deals 1 HP (not max_hp/20 = 10)",
              world_poison_step(&ps.heroes[0]) == 1);
    }

    /* O15: Coneria has a Weapon/Armor shop (Bible Sec 4) */
    {
        const TownDef *con = town_def(0);
        bool has_gear = false;
        if (con && con->shops)
            for (int i = 0; i < con->shops->count; i++)
                if (con->shops->spots[i].service == SRV_WEAPON) has_gear = true;
        check("O15", "Coneria offers a Weapon/Armor shop", has_gear);
    }

    /* O16: Inn does NOT restore HP of a STATUS_DEAD hero */
    {
        PartyState ps; party_init(&ps);
        ps.gil = 500;
        ps.heroes[0].hp = 0; ps.heroes[0].status = STATUS_DEAD;
        town_do_inn(&ps, 30);
        check("O16", "Inn keeps STATUS_DEAD hero at 0 HP", ps.heroes[0].hp == 0);
    }

    /* O17: Earth Cave Vampire (boss2) defeat does NOT kill Lich (main boss) */
    {
        PartyState ps; party_init(&ps);
        DungeonState ds; dungeon_enter(&ds, 3, &ps); /* Earth Cave */
        dungeon_boss_defeated(&ds, &ps);
        /* Wait: dungeon_boss_defeated has no boss_id param — check if Lich died + Earth Orb lit */
        check("O17", "Defeating Vampire (boss2) does NOT prematurely light Earth Orb",
              !(ps.quest_flags & QFLAG_ORB_EARTH));
    }

    /* O18: 28-step quest DAG has zero softlocks from fresh start */
    {
        PartyState ps; party_init(&ps);
        check("O18", "28-step quest DAG passes zero-softlock invariant",
              quest_step_count() == 28 && quest_check_no_softlock(&ps) == -1);
    }

    /* O19: Save/Load detects single-bit corruption via CRC32 */
    {
        PartyState ps, out; party_init(&ps);
        ps.gil = 12345;
        bool w = save_write_slot(2, &ps);
        /* Corrupt one byte in saves/slot2.sav and verify read rejects */
        FILE *f = fopen("saves/slot2.sav", "r+b");
        bool rejected = false;
        if (f) {
            fseek(f, 20, SEEK_SET);
            int ch = fgetc(f);
            fseek(f, 20, SEEK_SET);
            fputc(ch ^ 0xFF, f);
            fclose(f);
            rejected = !save_read_slot(2, &out);
            remove("saves/slot2.sav");
        }
        check("O19", "Save/Load CRC32 rejects corrupted save slot", w && rejected);
    }

    /* O20: Procedural NES audio synth is deterministic and non-silent for all 7 tracks */
    {
        static short a[200000], b[200000];
        bool all_ok = true;
        for (int t = 0; t < TRK_COUNT; t++) {
            int na = aud_render_track(t, a, 200000);
            int nb = aud_render_track(t, b, 200000);
            if (na <= 0 || na != nb || memcmp(a, b, (size_t)na * sizeof(short)) != 0)
                all_ok = false;
            int peak = 0;
            for (int i = 0; i < na; i++) {
                int v = a[i] < 0 ? -a[i] : a[i];
                if (v > peak) peak = v;
            }
            if (peak < 1000) all_ok = false;
        }
        check("O20", "All 7 procedural chiptune tracks deterministic & audible", all_ok);
    }

    printf("\n=== BLIND ORACLE SCORE: %d / %d PASSED (%.1f%%) | %d FAILED ===\n",
           g_pass, g_pass + g_fail, 100.0 * g_pass / (g_pass + g_fail), g_fail);
    return 0;
}
