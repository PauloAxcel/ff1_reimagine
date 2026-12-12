# FF1 Reimagine (NES Edition) — Master Implementation Plan (C99 + Raylib 5.5)

> **Target Platform:** Windows 11 (`C:\raylib\w64devkit\bin\gcc.exe`, Raylib 5.5 preinstalled at `C:\raylib\raylib\src`)
> **Architecture Goal:** A complete, playable, NES-faithful Final Fantasy I reimagining in **clean C99**, with **zero external art/audio files** (100% procedural NES-palette pixel art + procedural 8-bit chiptune SFX/BGM), **strict logic/rendering separation** so every RPG system is unit-tested headlessly via `.\build.ps1 -Test`, and a crisp `256×240` NES virtual canvas integer-scaled (`4×` → `1024×960` or `3×` → `768×720`)!

---

## 1. Non-Negotiable Architecture Rules (Keep C99 Clean & Bug-Free)

1. **Strict Two-Layer Separation:**
   - **Pure C99 Engine (`src/core_*.c`, `include/core_*.h`, `include/game_types.h`):** ZERO `#include "raylib.h"`! Compiles independently into `build\test_runner.exe` (`.\build.ps1 -Test`) in <0.5s with zero GPU/window dependency.
   - **Thin Raylib Presentation Shell (`src/main.c`, `src/render.c`, `src/sprites.c`, `src/audio.c`):** Handles window, `256×240` `RenderTexture2D` pixel-perfect scaling (`TEXTURE_FILTER_POINT` + negative-height `source.height = -240` blit!), procedural sprite atlas, procedural chiptune audio (`RL_MALLOC` PCM → `LoadSoundFromWave`), and keyboard input mapping.
2. **Single Shared Types Header (`include/game_types.h`):**
   - Put all shared enums, constants, and structs in `include/game_types.h` to make circular `#include` errors impossible.
3. **Static Fixed-Size Memory (NES-Faithful, Zero Leaks):**
   - Use fixed-size arrays (`Hero party[4]`, `BattleEnemy enemies[9]`, `uint8_t tiles[64][64]`, `bool chests_opened[64]`, `uint32_t quest_flags`). Avoid dynamic `malloc`/`free` in core gameplay code; only Raylib `Wave.data` uses `RL_MALLOC` (freed by `UnloadWave`).
4. **Controls (Classic NES Feel):**
   - `Arrow Keys` / `WASD`: Move / Navigate menus
   - `Z` / `Enter` / `Space`: Confirm / Talk / Open chest / Board vehicle
   - `X` / `Escape` / `Backspace`: Cancel / Open Party Menu (in field)
   - `F5` (quick save in overworld) · `F1` (toggle debug/FPS HUD) · `M` (mute audio)
5. **Visual Identity:**
   - Authentic NES Final Fantasy dark-blue bordered dialogue/menu boxes (`#0000A8` fill, crisp 2px white rounded-pixel border, drop-shadow white text).
   - 16×16 procedural pixel sprites for all 6 classes (+ promoted variants!), 4 overworld directions/walk-frames, Ship, Canoe, Airship, NPCs, chests, doors, terrain tiles, and iconic 24×24 / 48×48 battle monster & boss sprites.
   - Classic NES side-view battle screen: enemies on left, blue-bordered party status panel + 4 hero sprites stepping forward to swing/cast on right, bottom command box (`FIGHT / MAGIC / DRINK / ITEM / RUN`) + battle log ticker!

---

## 2. Planned Directory & File Layout

```text
ff1_reimagine/
├── AGENTS.md                 # Autonomous loop + context hygiene + C99 guardrails
├── PLAN.md                   # This master implementation plan
├── GAME_DESIGN_BIBLE.md      # Modular NES FF1 data tables & exact formulas
├── MEMORY.md                 # Persistent agent memory across compactions/sessions
├── PROGRESS.md               # Granular checkbox milestone tracker (M0..M12)
├── START_PROMPT.md           # Copy-paste prompt to kick off OpenCode/Qwen4
├── build.ps1                 # Verified one-command build + headless test runner
├── include/
│   ├── game_types.h          # All core structs, enums, constants (no raylib.h!)
│   ├── core_data.h           # Static tables: classes, spells, items, enemies, bosses
│   ├── core_party.h          # Party creation, derived stats, equip, level-up, class change
│   ├── core_combat.h         # Turn-based battle state machine, NES math, AI, rewards
│   ├── core_world.h          # 64×64 overworld + towns + dungeons + NPCs + chests + quests
│   ├── core_save.h           # Save/Load game to save0.dat..save2.dat (with checksum)
│   ├── sprites.h             # Procedural 16×16 & battle pixel-art texture atlas
│   ├── audio.h               # Procedural 8-bit chiptune SFX + looping BGM
│   └── render.h              # 256×240 NES canvas renderer (Title, Field, Battle, Menus, Ending)
├── src/
│   ├── main.c                # Game loop, screen router, input dispatch
│   ├── core_data.c
│   ├── core_party.c
│   ├── core_combat.c
│   ├── core_world.c
│   ├── core_save.c
│   ├── sprites.c
│   ├── audio.c
│   └── render.c
└── tests/
    └── test_main.c           # Headless C99 unit & full-quest playthrough test suite
```

---

## 3. 12-Milestone Implementation Roadmap (Playable by M4, Complete by M12)

> **Rule:** Every milestone MUST end with `.\build.ps1` (0 errors, 0 warnings) AND `.\build.ps1 -Test` (100% passing assertions), followed by updating `MEMORY.md` and `PROGRESS.md`.

### M0 — Verified Skeleton & Build Harness *(Pre-Built & Verified)*
- `build.ps1`, `include/game_types.h`, minimal `src/main.c` (`256×240` NES canvas + Raylib window), and `tests/test_main.c`.

### M1 — Core Data Tables (`core_data.h/.c`)
- Implement static const tables from `GAME_DESIGN_BIBLE.md` Sections 1, 3, 4, 7:
  - 6 starter classes + 6 promoted classes (stats, hit/mdef growth, gear masks, spell caps)
  - 48+ core White & Black spells (Lv 1–8)
  - 35+ weapons, armors, shields, helms, gloves, consumables, and 16 key items
  - 20 regional monsters + all 13 bosses (Garland → Chaos)
- **Tests:** Validate every ID range, class spell permissions, item prices, boss stats.

### M2 — Party, Equipment, Vancian Magic & Leveling (`core_party.h/.c`)
- 4-hero party creation (choose class + name, default Light Warriors: `FIGHTER`, `THIEF`, `WMAGE`, `BMAGE`).
- Derived stat calculation (`D`, `HIT`, `ABS`, `EVA`, Black Belt unarmed/unarmored rule).
- Equip/unequip validation, consumable usage (`HEAL`, `PURE`, `SOFT`, `TENT`, `CABIN`, `HOUSE`), field White Magic (`CURE`/`CUR2`/`CUR3`/`CUR4`/`HEAL`/`PURE`/`LIFE`/`SOFT`).
- Authentic EXP splitting (0 EXP for Dead/Stone), `39*L^2 - 1` leveling curve, HP/stat/Vancian charge gains, and Bahamut Class Change promotion!
- **Tests:** Verify Black Belt unarmed scaling, EXP split with 1 dead hero, Lv1→Lv30 level-up curve, Class Change promotion.

### M3 — Turn-Based Combat Engine (`core_combat.h/.c`)
- Full NES battle state machine: `COMMAND_SELECT` (per living hero) → `TURN_ORDER` (shuffled AGI speed) → `EXECUTE_ACTION` (Attack, Magic, Drink/Item, Run) → `CHECK_END` (Victory + EXP/Gil/Level-up banner, Flee, or Party Wipe).
- Exact physical hits (`1 + HIT/32`, Black Belt `2×`, `FAST` `2×`, `SLOW` `/2`), accuracy, crits, elemental weakness/resistance, MDef magic doubling, status ailments (Poison, Dark, Sleep, Mute, Stun, Confuse, Stone, Dead), enemy spell/special AI (including Boss scripts like Astos, Lich, Kary, Kraken, Tiamat, Chaos `CUR4`!).
- **Tests:** Deterministic seeded RNG tests verifying physical hits, crits, FIRE weakness doubling, FAST doubling hits, Poison tick, boss defeat victory rewards, and party wipe detection.

### M4 — World Map, Overworld Movement, Vehicles & First Playable Loop (`core_world.h/.c`, `render.h/.c`, `main.c`)
- Build the canonical **`64×64` wrapping overworld** (`GAME_DESIGN_BIBLE.md` Section 6) with all 4 macro-regions (Aldi Sea, Melmond West, Crescent Lake SE, Northern Airship Continents), Bridges, Canal tile, Rivers, Towns, Dungeons, and encounter zones!
- Tile movement, collision, vehicle boarding/disembarking (`SHIP`, `CANOE`, `AIRSHIP`), poison step damage, random encounter step counter!
- Playable Title Screen (`NEW GAME` / `CONTINUE`), Party Creation Screen, Overworld exploration, and live Turn-Based Battle screen!
- **Milestone Check:** At the end of M4, you can literally launch `build\ff1_reimagine.exe`, pick your 4 Light Warriors, walk around Coneria, fight Imps/Wolves, level up, and win battles!

### M5 — Towns, Shops, Inns, Clinics & Dialogue Engine
- Implement all **7 Towns + Key Hubs** (Coneria + Castle, Pravoka, Elfland + Castle, Melmond, Crescent Lake, Onrac, Gaia, Lefein, Matoya's Cave, Dwarf Cave, Sarda's Cave, Cardia/Bahamut, Desert Caravan).
- Compact town interiors (`20×16` tiles) with NPCs, dialogue boxes, **Inn** (Full HP + Vancian charges + save, no Dead revive), **Clinic** (revive Dead), **Item Shop**, **Weapon/Armor Shop**, and **Lv1–8 Magic Shops** (enforcing max 3 spells/level & class eligibility!).
- **Tests:** Shop buy/sell, magic 3-spell cap, Inn vs Clinic rules, dialogue trigger state checks.

### M6 — Dungeons, Treasure Chests, Locked Doors & Boss Triggers
- Implement playable dungeon maps (`24×20` multi-floor or curated iconic rooms per dungeon) covering EVERY story dungeon:
  1. Temple of Fiends (Garland)
  2. Marsh Cave (Wizards + Crown chest)
  3. Northwest Castle (Astos)
  4. Earth Cave (Vampire → Ruby → Stone Plate + Rod → Lich)
  5. Titan's Tunnel (Ruby gate → Sarda)
  6. Gurgu Volcano (Kary / Marilith)
  7. Ice Cave (Eye → Floater)
  8. Citadel of Trials (Pillar puzzle → Rat's Tail)
  9. Sea Shrine (Rosetta Slab + Kraken)
  10. Waterfall Cavern (Robot → Warp Cube)
  11. Mirage Tower & Sky Castle (rare `WarMECH` encounter + Tiamat)
  12. Temple of Fiends Revisited (4 Fiends rematch → **CHAOS**!)
- Locked Mystic-Key doors, trapped boss chests, `EXIT`/`WARP` spells, and 4 Orb-lighting cutscenes!

### M7 — Full 28-Step Main Quest State Machine & End-to-End Headless Playthrough Test
- Wire EVERY quest flag and key item gate (`FLAG_SARA_RESCUED` → `FLAG_BRIDGE_BUILT` → `SHIP` → `CROWN` → `CRYSTAL` → `HERB` → `MYSTIC_KEY` → `TNT` → `FLAG_CANAL_OPEN` → `RUBY` → `ROD` → `ORB_EARTH` → `CANOE` → `ORB_FIRE` → `FLOATER` → `AIRSHIP` → `RAT_TAIL` → `FLAG_CLASS_CHANGE` → `BOTTLE` → `OXYALE` → `ORB_WATER` + `SLAB` → `LEFEINISH` → `CHIME` → `CUBE` → `ORB_WIND` → `CHAOS` → `FLAG_GAME_CLEAR`).
- **CRITICAL TEST:** Write an automated **End-to-End Progression Test** in `tests/test_main.c` that simulates all 28 quest gates in order from Coneria to defeating Chaos and verifying `FLAG_GAME_CLEAR == true` with zero soft-locks!

### M8 — Field Party Menu, Save/Load System & Overworld Map Viewer (`core_save.h/.c`)
- Full NES Field Menu (`ITEM`, `MAGIC`, `WEAPON`, `ARMOR`, `STATUS`, `ORDER`, `KEY ITEMS`, `ORB STATUS`, `MAP` mini-overview of the 64×64 world!).
- 3 Save Slots (`saves/slot0.sav`..`slot2.sav`) with magic header + CRC32/checksum validation, saving via Inn, Tent/Cabin/House, or `F5` quick-save!
- **Tests:** Save/load round-trip verifying exact restoration of party HP, Vancian charges, inventory, chests, vehicles, and quest flags.

### M9 — Procedural NES Pixel-Art Atlas (`sprites.h/.c`)
- Replace placeholder shapes with genuine **NES 4-color-per-sprite procedural pixel-art bitmaps** compiled into a crisp `Texture2D` atlas (`TEXTURE_FILTER_POINT`):
  - All 6 hero classes + 6 promoted sprites (2-frame walk + attack pose + cast pose + KO pose!)
  - All overworld terrain tiles (grass, pine forest, mountains, water with 2-frame wave animation, river, desert, marsh, bridge, town, castle, cave, volcano, tower)
  - Ship, Canoe, Airship (animated propeller!)
  - Distinct pixel sprites for all 20 regular monsters & all 13 bosses (larger 32×32 / 48×48 boss art for Fiends & Chaos!).

### M10 — Procedural 8-Bit Chiptune Audio Engine (`audio.h/.c`)
- Pure-C NES synthesizer (22050 Hz, 16-bit mono PCM via `RL_MALLOC` → `LoadSoundFromWave`):
  - Pulse/Square wave (25%/50% duty), Triangle bass, LFSR Noise percussion!
  - **SFX:** Menu cursor blip, confirm chime, error buzz, sword slash, critical hit, magic cast arpeggio, heal sparkle, chest fanfare, level-up jingle, orb lit chord, run whoosh!
  - **Looping BGM (Original FF1-Inspired Retro Melodies):** Title Prelude arpeggio, Overworld adventure theme, Town peaceful theme, Dungeon tense theme, Battle upbeat theme, Boss/Chaos intense theme, Victory fanfare!
  - Mute toggle (`M`) + safe audio init fallback if no audio device exists.

### M11 — Visual Polish, Battle Juice & Ending Credits Sequence
- NES battle polish: screen-flash transition into battle, floating damage numbers, hero step-forward lunge + weapon swing arc, elemental spell particle flashes (fire/ice/lightning/holy/nuke), hit-shake, status icons!
- **Orb Pedestal & Ending Sequence:** After defeating Chaos, display the classic FF1 epilogue scroll (*"The 2,000-year time loop is broken..."*), party hall-of-fame stats, playtime, and return to Title!

### M12 — Final Verification, Playtest Audit & Clean Packaging
- Compile cleanly with `-Wall -Wextra -Werror` (zero warnings!).
- Run full `.\build.ps1 -Test` suite (all math, combat, quest-chain, save/load, and map-reachability tests green!).
- Smoke-test `build\ff1_reimagine.exe` for startup/clean exit + verify no orphaned memory or broken map warps.
- Write final `README.md` with controls, quick-start, and build instructions.
