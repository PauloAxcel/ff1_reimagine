# ff1_reimagine

A complete, playable NES-style reimagining of **Final Fantasy I** (1987), written in
**C99 + Raylib 5.5**. No external assets: every sprite, tile, chiptune, and sound
effect is generated procedurally at build/run time.

## Quick Start

1. Install the toolchain (see *Build Instructions* below).
2. Build the game:
   ```powershell
   .\build.ps1
   ```
3. Launch it:
   ```powershell
   .\build.ps1 -Run
   ```
   Or run `build\ff1_reimagine.exe` directly.

The game renders to a 256×240 pixel canvas scaled 4× with point filtering —
a faithful, pixel-perfect NES presentation.

## Controls

| Key(s)          | Action                                              |
|-----------------|-----------------------------------------------------|
| Arrow keys      | Move / navigate menus (field, dungeons, interiors) |
| ENTER / SPACE   | Confirm, interact, advance dialogue, battle commands|
| ESC             | Back / cancel (also exits menus)                    |
| TAB             | Open the field party menu (Item/Magic/Gear/Status/Order/Key Items/Orb Status/Map) |
| V               | Cycle vehicle (Foot → Ship → Canoe → Airship, when owned) |
| F5              | Quick-save to the active slot                       |
| M               | Toggle mute                                        |
| Left/Right      | Move the battle target cursor (fight/spell/item targeting) |

## How to Play

- Create a party of four (Fighter, Thief, White Mage, Black Mage — or any of the
  12 classes after promotion), then set out from Coneria.
- Follow the 28-step main quest: rescue the Princess of Pravoka, recover the
  maidens, light the four Orbs, and descend to the Temple of Fiends to defeat
  **Chaos** — breaking the 2,000-year time loop. The ending credits sequence
  plays after Chaos falls, showing the party's hall-of-fame stats and playtime.
- Save anywhere with F5, at Inns, or via Tent/Cabin/House items. Three save
  slots live in `saves\slotN.sav`.

## Build Instructions

Tested on **Windows 11** with:

- **GCC 14.2** (w64devkit): `C:\raylib\w64devkit\bin\gcc.exe`
- **Raylib 5.5**: headers + static lib at `C:\raylib\raylib\src`
  (linked with `-lraylib -lopengl32 -lgdi32 -lwinmm -lm`)

`build.ps1` targets (PowerShell, from the repository root):

```powershell
.\build.ps1            # Build build\ff1_reimagine.exe  (-std=c99 -O2 -Wall -Wextra)
.\build.ps1 -Test      # Build + run headless unit tests  (build\test_runner.exe)
.\build.ps1 -Strict    # Same builds with -Werror added (zero warnings enforced)
.\build.ps1 -Run       # Build then launch the game
```

All builds are warning-free with `-Wall -Wextra`, and the full suite passes
(`.\build.ps1 -Strict` clean, 1238 assertions green).

## Project Layout

```
build.ps1              Build harness (game + headless tests)
include/game_types.h   All shared enums/structs/constants (pure C99, no raylib)
include/core_*.h       Core module headers (pure C99)
src/core_*.c           Core engine: RNG, data tables, party, combat, world,
                       towns, dungeons, quest chain, save/load, audio synth
src/main.c             Raylib front-end: all screens, juice, ending credits
src/render.c           Tile/UI rendering helpers
src/sprites.c          Procedural NES pixel-art sprite atlas (256×256)
src/audio.c            Raylib audio layer over the pure-C99 chiptune synth
tests/test_main.c      Headless unit tests (deterministic, zero GUI)
```

Design rules: core engine modules never include `raylib.h` and use only static
memory (no `malloc`/`free`); the Raylib layer is presentation-only.

## Credits

Game design reference: `PLAN.md` and `GAME_DESIGN_BIBLE.md` (original NES
Final Fantasy I reimagined as a from-scratch C99/Raylib implementation).