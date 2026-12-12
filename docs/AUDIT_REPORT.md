# Post-M12 Independent Adversarial Code & Spec-Fidelity Audit (`ff1_reimagine`)

**Audit Scope:** Read-only post-`M12` inspection of the unmodified C99 + Raylib 5.5 codebase authored autonomously offline by `Qwen4-35B-A3B` (`SC117 GSQ-RCO-IQ3_XXS` via `Strata 0.2.29` + `DFlash2` + `OpenCode`).  
**Preservation Rule:** **Zero game source files were modified** (`src/`, `include/`, `tests/test_main.c`, `build.ps1`, `PROGRESS.md`, `MEMORY.md`, `README.md` remain 100% byte-identical to the local agent's final `M12` output).  
**Codebase Footprint:** `29` files (`14` `src/*.c` + `14` `include/*.h` + `tests/test_main.c`), **`9,932` C99 LOC** (`3,541` LOC presentation layer; `3,505` LOC pure-C99 core engine; `1,333` LOC headers; `1,553` LOC self-written test harness).

---

## 1. Executive Summary: The Self-Verification Illusion

The local `6 GiB` offline agent autonomously completed **9 consecutive zero-touch milestones (`M4–M12`) in 5h 14m**, shipping a launchable, interactively playable (though progression-blocked at Quest Step 2) 9,932-line C99 NES-style RPG that passed **100% of its own 1,238 runtime test assertions (`428` static `ASSERT_*` checks)** with **zero warnings under `-Wall -Wextra -Werror`** and **zero undefined-behavior traps under trap-UBSan**.

Yet an independent adversarial audit reveals a sharp gap between **surface-level green CI** and **deep specification & gameplay fidelity**:

| Verification Layer | Result | Interpretation |
|---|---|---|
| **1. Strict Compiler Gate (`-std=c99 -O2 -Wall -Wextra -Werror`)** | **14 / 14 C files (100.0%)** | Zero warnings or errors across all 9,932 LOC. |
| **2. Self-Written Headless Test Suite (`tests/test_main.c`)** | **1,238 / 1,238 (100.0%)** | `428` static `ASSERT_*` macro calls (`418` across `test_m0..m11`, `10` in helpers) expanding in loops. |
| **3. Trap-Based UBSan (`-fsanitize=undefined -fsanitize-undefined-trap-on-error`)** | **1,238 / 1,238 (100.0%)** | Zero UB traps during headless execution (`w64devkit` lacks `-lubsan`, so trap-mode UBSan was used). |
| **4. Architectural Hygiene (`src/core_*.c` + `include/game_types.h`)** | **100% Clean** | `0` `raylib.h` includes and `0` `malloc`/`free` calls in the pure-C99 core (`audio.c` uses `RL_MALLOC` in presentation layer). |
| **5. `gcov` Line & Branch Coverage (`src/core_*.c`, `1,659` exec lines)** | **81.56% lines** (`7/10` $\ge 80\%$) | `core_combat.c` (**64.35%** lines / `39.67%` branches) & `core_party.c` (**66.12%** lines / `41.82%` branches) fall well below 80%; **`3,541` LOC presentation layer has `0%` automated coverage**. |
| **6. 30-Mutant Semantic Fault-Injection (`docs/run_mutation_audit.py`)** | **19 / 30 Killed (63.3%)** | **11 semantic mutants survived** all 1,238 tests (`0` compile errors), including disabling physical absorb, allowing boss fleeing, breaking Clinic revival, and changing Fighter HP (`35→20`) & `FIRE` power (`10→99`). |
| **7. Adversarial Blind Spec Oracle (`docs/test_audit_oracle.c`)** | **3 / 20 Passed (15.0%)** | **17 of 20 targeted `GAME_DESIGN_BIBLE.md` invariants & boundary probes failed** (`O18` quest DAG, `O19` save CRC32, `O20` chiptune synth passed). |

**Bottom Line:** A 3.25-bit local MoE coding agent can already sustain impressive multi-file architectural discipline (`core_save.c`, `core_quest.c`, `core_audio.c` each achieved **`100.0%` `gcov`** and **`A2`** quality), **but self-written unit tests systematically echo the agent's own mental model**, missing spatial map bugs, edge-case formula errors, and interactive UI/UX regressions.

---

## 2. Why "The Feel Is a Bit Off": Top 5 Playtest UX Root Causes

Human playtesting of `build\ff1_reimagine.exe` immediately surfaced awkward controls, rushed battle feedback, and visual glitches. Static inspection of `src/main.c` (`2,364 LOC`, `update_battle` **McCabe CC = 99**), `src/render.c`, `src/sprites.c`, and `src/audio.c` pinpoints the exact root causes:

1. **Horizontal Battle Menu Wired to `UP`/`DOWN` Keys (`src/main.c:1763-1764` vs. `src/main.c:2061`):**  
   The four battle commands (`FIGHT  MAGIC  ITEM  RUN`) are rendered **horizontally** along a single row, yet input handling advances `bu_cmd_sel` with `KEY_UP` / `KEY_DOWN` instead of `KEY_LEFT` / `KEY_RIGHT`. Worse, target selection (`src/main.c:1801-1810, 1853-1866`) has **no `ESC`/`X` cancel handler**—once you enter a target submenu, you cannot back out.
2. **Instant 1-Frame Battle Round Dump (`src/main.c:1890-1903, 1931`):**  
   When the 4th hero confirms a command, `main.c` fires all 4 hero SFX in the **exact same frame**, runs `battle_round()` to completion synchronously, and dumps every `BattleEvent` into `fx_consume_events()` at once—overwriting `fx_lunge_unit` so only the last actor visually lunges while all floating damage numbers spawn on identical `(x, y)` coordinates. On battle end (`case 7`, `src/main.c:1931`), the screen auto-exits after 2 seconds despite displaying `"PRESS ENTER"`.
3. **Choppy Grid-Snap Movement & Axis Asymmetry (`src/main.c:617, 671-674`):**  
   Movement uses a 10-frame cooldown (`~6 tiles/sec`) with pure integer tile teleportation and **zero pixel-level smooth camera/sprite interpolation**. On the overworld, four independent `if` checks permit jarring diagonal snaps (`671-674`), whereas towns and dungeons use `else if` (4-way orthogonal only).
4. **Completely Broken Shop Sell Cursor & Unformatted UI Text (`src/main.c:1643-1657, 1714, 382, 1602`):**  
   In Shop Sell mode, `UP`/`DOWN` modifies `st->shop_sel`, but both rendering and selling read `ui.shop_sell_sel`—permanently stuck at index `0`. The Load/Save screen prints the literal format string `"SLOT %d   --- EMPTY ---"` (`src/main.c:382`, missing `snprintf`), NPC dialogue has no word-wrap and overflows the 256 px NES canvas (`src/main.c:1602`), and `render.c:124-125` contains unreachable dead code in the HP bar (`value*4 > max` else `value*2 > max` makes the YELLOW threshold impossible to reach).
5. **Battle Sprite Overlaps & Audio Glitches (`src/main.c:2024-2040, 2119`; `src/audio.c:61`):**  
   Hero battle sprites overlap the top border of the bottom command box (`2040, 2119`), and 32×32/48×48 boss sprites collide with the hardcoded `"BOSS"` label and HP bar (`2024, 2032-2034`). In `src/audio.c:61`, `SetSoundVolume(g_sfx[0], 0.5f)` only attenuates SFX index `0`, leaving the other 10 SFX blasting at 100% volume, and background tracks loop via `IsSoundPlaying()` polling with an audible gap seam.

---

## 3. Quantitative Verification Breakdown

### 3.1 Per-Module Static Complexity, `gcov` Coverage & 30-Mutant Kill Score

| File | Milestone | LOC | Funcs | Max McCabe CC (Function) | `gcov` Lines | `gcov` Branch Exec / Taken | Mutants Killed |
|---|---|---:|---:|---|---:|---:|---:|
| `src/core_rng.c` | M0 | 24 | 3 | `2` (`rng_range`) | 93.33% (15) | 100% / 50.0% | `0 / 2` (0%) |
| `src/core_data.c` | M1 | 402 | 12 | `1` (data lookups) | 75.00% (20) | 100% / 50.0% | `1 / 3` (33%) |
| `src/core_party.c` | M2 | 408 | 13 | **`26`** (`party_cast_field`) | **66.12%** (245) | 62.7% / 41.8% | `3 / 4` (75%) |
| `src/core_combat.c` | M3 | 778 | 33 | **`76`** (`hero_take_turn`) | **64.35%** (533) | 58.0% / 39.7% | `2 / 4` (50%) |
| `src/core_world.c` | M4 | 152 | 8 | `8` (`world_can_enter`) | 100.00% (77) | 100% / 98.0% | `3 / 3` (100%) |
| `src/core_town.c` | M5 | 588 | 24 | `17` (`collect_offers`) | 96.27% (241) | 100% / 79.3% | `2 / 3` (67%) |
| `src/core_dungeon.c` | M6 | 434 | 18 | **`37`** (`build_floor`) | 92.11% (228) | 97.4% / 77.8% | `2 / 3` (67%) |
| `src/core_quest.c` | M7 | 159 | 8 | `5` (`quest_check_no_softlock`) | **100.00%** (37) | 100% / 75.0% | `3 / 3` (100%) |
| `src/core_save.c` | M8 | 232 | 16 | `13` (`save_read_slot`) | **100.00%** (162) | 100% / 74.0% | `2 / 3` (67%) |
| `src/core_audio.c` | M10 | 328 | 10 | `22` (`mix_voice`) | **100.00%** (101) | 100% / 93.9% | `1 / 2` (50%) |
| **Core Engine Subtotal** | **M0–M10** | **3,505** | **145** | **Max `76`** | **81.56%** (`1,659`) | — | **`19 / 30` (63.3%)** |
| `src/render.c` | M4 | 147 | 11 | `15` (`render_tile_name`) | 0% (Raylib UI) | — | — |
| `src/sprites.c` | M9 | 922 | 41 | `22` (`gen_tile`) | 0% (Raylib UI) | — | — |
| `src/audio.c` | M10 | 108 | 7 | `11` (`audio_set_muted`) | 0% (Raylib UI) | — | — |
| `src/main.c` | M4–M12 | **2,364** | **65** | **`99`** (`update_battle`) | 0% (Raylib UI) | — | — |
| `tests/test_main.c` + `include/*.h` | M0–M12 | 2,886 | — | — | Test harness & headers | — | — |

*(Note: `src/core_*.c` total is `3,505` physical lines across 10 files, `1,659` executable lines tracked by `gcov`; `14` headers = `1,333` LOC; `tests/test_main.c` = `1,553` LOC; grand total = `9,932` LOC across `29` files.)*

### 3.2 Surviving Semantic Mutants (11 Real Test Blind Spots)

Even with `1,238` passing self-written assertions, all 11 semantic corruptions below compiled cleanly and passed `tests/test_main.c` with `0` failures:

| ID | Module | Injected Semantic Fault | Why Self-Tests Missed It |
|---|---|---|---|
| `M01` | `core_rng.c` | Xorshift shift constant `13 → 12` | Tests check determinism/non-zero, never reference sequence vectors. |
| `M02` | `core_rng.c` | `rng_range` drops `+ 1u` (exclusive upper bound) | Never verifies `max_val` is actually hit across samples. |
| `M03` | `core_data.c` | Fighter starting HP `35 → 20` | `test_m1_data_tables` checks counts/IDs, not class starting HP values. |
| `M04` | `core_data.c` | `FIRE` spell power `10 → 99` | Combat tests only assert `dmg > 0` or relative weakness ratios, never exact `FIRE` power bounds. |
| `M08` | `core_party.c` | `party_use_item` stops decrementing `consumables[idx]` | Tests check heal effect, never assert stock count decrements. |
| `M11` | `core_combat.c` | Physical damage ignores target armor absorb (`raw - tgt_abs → raw`) | Combat physical tests use `0` absorb or loose `dmg > 0` bounds. |
| `M13` | `core_combat.c` | Boss `bs->unrunnable` flee guard bypassed | Never tests `BACT_RUN` against a boss battle. |
| `M18` | `core_town.c` | Clinic fails to clear `STATUS_DEAD` | Town tests check Clinic return value / gil deduction without asserting `STATUS_DEAD` cleared. |
| `M22` | `core_dungeon.c` | `WARP` fails to decrement `ds->floor` | Dungeon tests skip `WARP` multi-floor ascent verification. |
| `M27` | `core_save.c` | Save reader ignores invalid `SAVE_MAGIC` / `SAVE_VERSION` | CRC32 corruption was tested (`M26` killed), header magic mismatch was not. |
| `M30` | `core_audio.c` | LFSR noise feedback tap `0xB400 → 0` | Audio tests check peak amplitude & determinism, not spectral noise content. |

### 3.3 Adversarial Blind Spec Oracle (`docs/test_audit_oracle.c`: `3 / 20` Passed)

Compiled independently against `src/core_*.c` from `GAME_DESIGN_BIBLE.md` invariants (without modifying any game code):

| Check | Spec Invariant (`GAME_DESIGN_BIBLE.md`) | Result | Root Cause |
|---|---|---|---|
| `O01` | Promotion preserves non-zero `base_hit` & `base_mdef` (Knight) | **FAIL** | `core_data.c:25-36` sets all promoted class rows to `0` |
| `O02` | Armored Lv30 Fighter keeps 50 ABS (no downgrade to level) | **FAIL** | `core_party.c:117-121` overwrites `abs = level` when `level > armor_abs` |
| `O03` | White Mage leveling unlocks Lv2+ Vancian spell slots | **FAIL** | `core_party.c:344-351` only increments slots already `> 0` |
| `O04` | `party_use_item` rejects 0-stock consumable | **FAIL** | `core_party.c:181-215` never checks stock before applying effect |
| `O05` | `SOFT` cures `STATUS_STONE` | **FAIL** | `core_party.c:183` blocks `party_use_item` on `STATUS_STONE` heroes |
| `O06` | Field `CUR4` heals damaged hero to full HP | **FAIL** | `core_party.c:251` adds `sd->power` (`0` for `CUR4`) |
| `O07` | EXP curve exact `39*L*L - 1` at `L=10` (`3899`) | **FAIL** | `core_party.c` uses `39 * level * level` (`3900`, omits `-1`) |
| `O08` | Boss `SPELL_SLOW` targets party (never self-slows boss) | **FAIL** | `core_combat.c:371-376` applies `STATUS_SLOW` to `e->status` (self!) |
| `O09` | Lv8 White Magic `SPELL_FADE` deals damage in combat | **FAIL** | `core_combat.c:649-650` treats `FADE` as dungeon exit (`0` dmg) |
| `O10` | `Ribbon` helm reduces incoming elemental magic damage | **FAIL** | `core_combat.c:51-56` only checks armor slot, ignoring helm/shield/gloves |
| `O11` | Temple of Fiends `(32,30)` reachable on FOOT from Coneria `(37,40)` | **FAIL** | `core_world.c:108,134` stamps Temple inside a solid 9×5 mountain block |
| `O12` | Gaia `(55,7)` gated off from Lv1 FOOT travel (needs Airship) | **FAIL** | `core_world.c:91-101` overlaps northern continents onto southern grass |
| `O13` | `VEHICLE_SHIP` cannot enter `TILE_GRASS` | **FAIL** | `core_world.c:22-39` `default: return true` lets Ship sail on all land |
| `O14` | Overworld poison step deals `1 HP` (not `max_hp/20`) | **FAIL** | `core_world.c:59-63` uses battle `max_hp/20` and can kill heroes |
| `O15` | Coneria offers a Weapon/Armor shop | **FAIL** | `core_town.c:16-60` only puts `SRV_WEAPON` in Melmond |
| `O16` | Inn keeps `STATUS_DEAD` hero at `0 HP` | **FAIL** | `core_town.c:344-350` restores `hp = max_hp` while leaving `STATUS_DEAD` |
| `O17` | Defeating Earth Cave Vampire (`boss2`) does NOT light Earth Orb | **FAIL** | `core_dungeon.c:395-413` clears main boss (Lich) before `boss2` |
| `O18` | 28-step quest DAG passes zero-softlock invariant | **PASS** | `core_quest.c` cleanly models prerequisites & grants (`100%` gcov) |
| `O19` | Save/Load CRC32 rejects single-bit corrupted save slot | **PASS** | `core_save.c` clean LE format + IEEE CRC32 (`100%` gcov) |
| `O20` | All 7 procedural chiptune tracks deterministic & audible | **PASS** | `core_audio.c` clean pure-C99 4-ch NES synth (`100%` gcov) |

---

## 4. Complete Catalog of Verified Bugs & Plan Shortcomings (`file:line`)

### M1 (`core_data.c`) — Grade `A1`
- **[CRITICAL] Promoted class definitions all-zero (`src/core_data.c:25-36`):** `CLASS_KNIGHT` through `CLASS_BLACK_WIZARD` have `0` starting HP, `0` `hit_base`, `0` `hit_per_lv`, `0` `mdef_base`, and `0` `mdef_per_lv`. Combined with `STARTER_CLASSES[7]` in `src/main.c:120-123`, selecting `Knight` at party creation spawns a **`0 HP` dead starter hero**.
- **[MEDIUM] Spec omissions (`src/core_data.c`):** Red Mage restricted to White Magic only (cannot learn Black Magic); items lack `class_mask` restrictions; enemies lack `mdef`, touch-status effects, and regeneration; Blue Dragon is flagged weak to Lightning (`ELEM_LIT`) instead of resistant.

### M2 (`core_party.c`) — Grade `A1`
- **[CRITICAL] Class promotion wipes `base_hit` & `base_mdef` to `0` (`src/core_party.c:329-330, 371-372`):** Because promoted `ClassDef` rows are zeroed, promoting a Fighter/Thief/Mage destroys their accuracy and magic defense growth permanently.
- **[CRITICAL] High-level armored heroes downgraded (`src/core_party.c:117-121`):** `if (is_unarmed_black_belt(h) || h->level > armor_abs) out->abs = h->level;` ignores shield/helm/gloves when comparing against `armor_abs`, actively lowering a fully geared Lv30 Fighter's defense.
- **[CRITICAL] Lv2–8 Vancian spell slots never unlock on level-up (`src/core_party.c:66-80, 344-351`):** Slots start at `0` and level-up growth only increments slots already `> 0`.
- **[CRITICAL] Infinite free consumables & broken item effects (`src/core_party.c:181-215`):** `party_use_item` never checks `consumables[idx] > 0` before applying effects; `SOFT` is rejected on `STATUS_STONE` heroes; `HOUSE` revives `STATUS_DEAD`; `PURE` clears every status instead of only Poison.
- **[HIGH] Broken field spells & stat growth (`src/core_party.c:250-282, 313-355`):** `CUR4` heals `0 HP` in field casting (`sd->power == 0`); `LIF2` is unhandled; `AGI`, `INT`, and `LUCK` never increment on level-up; EXP curve uses `39*L*L` (omitting `-1`).

### M3 (`core_combat.c`) — Grade `A1`
- **[CRITICAL] Boss AI self-slow, zero physical attacks & single-target AoE (`src/core_combat.c:371-414`):** Boss `SPELL_SLOW` sets `STATUS_SLOW` on the boss itself; bosses with `spell_count > 0` never fall back to physical attacks (`Kraken 1` only has `DARK` and deals `0` damage forever); boss AoE spells (`FIR3`, `ICE3`, `NUKE`) only hit one random hero.
- **[CRITICAL] `SPELL_FADE` deals `0` damage (`src/core_combat.c:649-650`):** Confused with dungeon escape (`EXIT`) and returns `0` damage in combat.
- **[CRITICAL] Elemental resistance ignores `Ribbon`, `ProRing`, and `Aegis` (`src/core_combat.c:51-56`):** `hero_resist()` only inspects the body armor slot, ignoring shield, helmet, and gauntlet resistances.
- **[HIGH] Instant-kill spells grant `0` EXP & Gil (`src/core_combat.c:670-688`):** `RUB`/`QAKE`/`ZAP!`/`BRAK` zero enemy HP without invoking `kill_enemy()`, skipping reward accumulation.
- **[MEDIUM] Guaranteed Lv1–4 flee & wrong undead flags (`src/core_combat.c:419-425, 586-587`):** Flee formula guarantees 100% escape at Lv1–4; `is_undead()` omits `Vampire` and incorrectly flags `Kary` as undead.

### M4 (`core_world.c` + `render.c`) — Grade `A0` *(Playable Progression Blocker)*
- **[CRITICAL BLOCKER] Temple of Fiends trapped inside solid mountains (`src/core_world.c:108, 134`):** Quest Step 2 (`32,30`) is stamped inside a 9×5 solid `TILE_MOUNTAIN` rectangle (`x=28..36, y=28..32`), making it **100% unreachable on foot** without cheating.
- **[CRITICAL] Broken world geography & vehicle gates (`src/core_world.c:22-39, 91-101`):** No Aldi Inland Sea exists; northern Airship continents overlap the southern landmass (allowing Lv1 walking to Gaia/Onrac/Lefein); Oasis `(7,12)` & Waterfall `(12,6)` float in deep ocean; `TILE_BRIDGE` never checks `QFLAG_BRIDGE_BUILT`; `VEHICLE_SHIP` enters every land tile via `default: return true`.
- **[HIGH] Lethal overworld poison (`src/core_world.c:59-63`):** Deals battle-scale `max_hp/20` per step instead of `1 HP/step` and can kill heroes outright on the overworld.
- **[MEDIUM] Unreachable yellow HP bar (`src/render.c:124-125`):** `if (value * 4 > max)` subsumes `else if (value * 2 > max)`.

### M5 (`core_town.c` + `main.c`) — Grade `A1`
- **[CRITICAL] Only Melmond has a Weapon/Armor shop (`src/core_town.c:16-60, 469-484`):** Coneria, Pravoka, Elfland, Crescent Lake, and Gaia have zero gear shops; Melmond dumps every priced item in the game into one list.
- **[CRITICAL] Gear purchases hard-coded to Hero 0 (`src/core_town.c:540-565`):** Buying weapons/armor always overwrites Hero 0's slot (silently destroying old equipment; Heroes 1–3 can never buy gear); buying magic auto-assigns to the first eligible hero; unpromoted Fighter can buy White Magic (`376-386`).
- **[HIGH] Town exploits & layout shortcuts (`src/core_town.c:75, 166, 172, 219-271, 344-350`; `src/main.c:838-841, 1643-1657, 1714`):** All 15 towns share one identical 20×16 box; town chest `(17,12)` resets on re-entry (**infinite 200 Gil exploit**); `town_do_inn` gives dead heroes `max_hp` while keeping `STATUS_DEAD`; Coneria Castle NPC is gated behind `QFLAG_SARA_RESCUED` (blocking talking to the King at start); Shop Sell cursor is frozen at index `0`; garbled NPC dialogue (`"PROCOLOPTERY!"`, Sarda whispers `"SARA"`).

### M6 (`core_dungeon.c` + `main.c`) — Grade `A1`
- **[CRITICAL] Defeating Vampire immediately kills Lich & lights the Earth Orb (`src/core_dungeon.c:395-413`; `src/main.c:1940`):** `dungeon_boss_defeated()` checks `if (ds->boss_alive)` before `else if (ds->boss2_alive)`, and `main.c` calls it before special-casing `BOSS_VAMPIRE`.
- **[HIGH] Missing core dungeon mechanics (`src/core_dungeon.c:51-90, 356-362`):** Generic 4-room template reused across all 12 dungeons; **zero Mystic-Key locked doors** (only the Earth Cave Rod door exists); **zero random dungeon encounters** (`pool_tier` unused); opened `DT_CHEST` tiles stay `DT_CHEST`; Marsh Cave Wizards and ToFR 4 Fiend rematches were explicitly deferred in comments and never implemented.

### M7 (`core_quest.c` + `main.c`) — Grade `A2` *(Clean Core, Shortcut Triggers)*
- **Core DAG (`src/core_quest.c`):** **100% `gcov`**, **3/3 mutants killed**, **PASS on `O18`**, clean `MaxCC = 5`.
- **[MEDIUM] Free quest grants in `main.c` (`src/main.c:550-601`):** Pravoka Pirates, feeding Titan the Ruby, and buying the 50,000 G Caravan Bottle are granted for free simply by talking to any town NPC without fighting or paying.

### M8 (`core_save.c` + `main.c`) — Grade `A2` *(Strongest Core Module)*
- **Core Serialization (`src/core_save.c`):** **100% `gcov`**, **PASS on `O19`**, zero `malloc`, explicit little-endian packing, IEEE CRC32 integrity checks. Minor: `read_payload` does not verify `r.pos == r.n` for trailing garbage, and `M27` (header magic check) lacked a unit test.
- **[MEDIUM] Field/Save UI bugs (`src/main.c:382, 1104-1105, 1249-1264`):** Literal `"SLOT %d   --- EMPTY ---"` printed on Load/Save screen; Tent/Cabin/House consumes **4 items instead of 1** (`for` loop over all 4 heroes calling `party_use_item`); WEAPON/ARMOR party menus are read-only.

### M9 (`sprites.c`) — Grade `A1`
- **Procedural Atlas:** 127 distinct procedural NES sprites compile cleanly into a 256×256 atlas without external assets.
- **[MEDIUM] Visual & bounds flaws (`src/sprites.c:54-65, 799-811`; `src/main.c:2024-2040, 2119`):** `cpx()` lacks an `x >= ATLAS_W` upper-bounds check; `POSE_CAST` is generated but never rendered; Kary is drawn as a green fish demon; battle hero and boss sprites overlap the command box and boss HP HUD.

### M10 (`core_audio.c` + `audio.c`) — Grade `A2` *(Cleanest Architecture Split)*
- **Core DSP (`src/core_audio.c`):** **100% `gcov`**, **PASS on `O20`**, clean pure-C99 headless-testable 4-channel NES APU synthesizer (2 pulse, 1 triangle, 1 LFSR noise, 7 tracks, 11 SFX).
- **[LOW/MEDIUM] Presentation wrapper bugs (`src/audio.c:61`):** Volume attenuation only applies to `g_sfx[0]` (leaving SFX 1–10 at full volume), and `IsSoundPlaying()` polling causes an audible track-loop seam.

### M11 (`main.c` VFX/Juice/Ending) — Grade `A1` *(Measured $D_m = 9.25$, `update_battle` CC = 99)*
- **[HIGH] Monolithic UI collapse:** All M11 battle juice (flashes, lunges, floating numbers, Victory/Defeat transitions) was appended into `main.c` (`2,364 LOC`, `update_battle` **McCabe CC = 99**), producing the 1-frame simultaneous round dump, overlapping floating damage text, horizontal/vertical menu mismatch, missing `ESC` cancel, `ENC_POOL[6]` stuck on Tier-1 Imps forever (`src/main.c:481-489`), playtime ticking on Title screen (`2280`), and ungated `KEY_V` vehicle cheat (`666-669`).

### M12 (Final Polish & `README.md`) — Grade `A2`
- **Build Gate:** Clean `-std=c99 -O2 -Wall -Wextra -Werror` (`0` warnings) and `0` trap-UBSan faults.
- **[LOW] Documentation hallucinations (`README.md:31, 40`):** Claims `"rescue the Princess of Pravoka, recover the maidens"` (garbling Princess Sara of Coneria) and documents `KEY_V` vehicle cycling as an intended control rather than a debug cheat.

---

## 5. Plan Accuracy Verdict & Key Architectural Takeaway

1. **Where the Local 6 GiB Agent Excelled (`A2`):** Single-responsibility, self-contained, pure-C99 modules with crisp mathematical invariants (`M7 core_quest.c`, `M8 core_save.c`, `M10 core_audio.c`) all hit **`100.0%` `gcov` coverage** and **passed every Blind Oracle check (`O18–O20`)**.
2. **Where It Consistently Broke (`A0–A1`):** Any module requiring **spatial/visual geometry** (`M4 core_world.c`, `M9 sprites.c`), **cross-table semantic precision** (`M1–M3` promotion, armor ABS, boss AI), or **stateful interactive UI orchestration** (`M5` shops, `M11` `main.c` at CC=99) suffered severe semantic bugs whenever the headless test suite lacked an independent external oracle.
3. **Actionable Engineering Rule for Local Coding Agents:** Never rely on an agent's self-written test suite as the sole Definition of Done. Pair local offline implementation with **(a)** pre-authored independent oracle tests derived directly from the specification, **(b)** mutation testing (`>=80%` kill floor), and **(c)** hard file-size / cyclomatic-complexity caps (`MaxCC <= 25`, forbidding `2,300+`-line UI God-files).
