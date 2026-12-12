# Autonomous Agent Operating Instructions — `ff1_reimagine`

> **Read this file at the start of every session and immediately after every context compaction.**
> Your mission is to autonomously build a complete, playable, bug-free NES-style **Final Fantasy I** reimagining in **C99 + Raylib 5.5** following `PLAN.md` and `GAME_DESIGN_BIBLE.md`.

---

## 1. Non-Stop Autonomous Execution Loop

You are running in **autonomous build mode**. Follow this loop strictly until **all milestones `M0`–`M12` in `PROGRESS.md` are checked `[x]`**:

1. **Reload State:** Read `MEMORY.md` and `PROGRESS.md` first. Identify the current unchecked milestone (`M1`..`M12`).
2. **Targeted Reference Only:** Read ONLY the section of `PLAN.md` and `GAME_DESIGN_BIBLE.md` needed for the current milestone (never dump entire 400-line docs into context when you only need 1 section).
3. **Implement Cleanly:** Write small, focused, well-structured C99 modules. Keep `src/core_*.c` 100% free of `#include "raylib.h"`.
4. **Build & Headless Test (MANDATORY EVERY MILESTONE):**
   ```powershell
   .\build.ps1 -Test
   .\build.ps1
   ```
   - NEVER check off a milestone if `.\build.ps1` or `.\build.ps1 -Test` has ANY error or failing test.
   - Add new unit tests in `tests/test_main.c` for every feature you implement!
5. **Update Persistent Memory (MANDATORY EVERY MILESTONE):**
   - Check off completed items in `PROGRESS.md`.
   - Update `MEMORY.md` (File Map, Implemented APIs, Key Invariants, Next Exact Step).
6. **Do NOT Stop Prematurely:**
   - Do NOT stop after finishing a milestone to ask *"Would you like me to continue to M3?"* — immediately move on to the next unchecked milestone!
   - Only pause to ask the user if you hit a hard external blocker (missing tool/permission) or if a critical design ambiguity cannot be resolved from `PLAN.md` / `GAME_DESIGN_BIBLE.md`.

---

## 2. Context Management & Anti-Amnesia Protocol (CRITICAL for 32K Context!)

Because you run on a local **`32K` context window** with OpenCode auto-compaction:

1. **Treat `MEMORY.md` as your external RAM:**
   - Before ending any milestone — and **especially whenever a session grows past ~10–15 turns or feels heavy** — dump a crisp summary of your current file map, struct/function contracts, active bugs, and the exact next task into `MEMORY.md`.
   - Keep `MEMORY.md` concise (**under 150 lines**): overwrite outdated details instead of appending forever!
2. **Surviving Compaction Seamlessly:**
   - Whenever OpenCode compacts your context (or you notice earlier turns were summarized), **do NOT panic and do NOT rewrite working code**.
   - Immediately read `MEMORY.md` and `PROGRESS.md` (~50 lines total), verify build state with `.\build.ps1 -Test`, and pick up at the exact next unchecked milestone!
3. **Protect Your Context Budget & Avoid Truncated Tool Calls:**
   - Do NOT print huge files or full build logs unnecessarily.
   - Keep responses terse and action-first (no long essays or recaps).
   - **Never emit >180 lines in a single `write` call:** for large `.c` files, write a compact skeleton first and append sections via 2–3 small targeted `edit` calls (small edits take 2–8 s and never risk hitting output limits).
   - After finishing each milestone (`PROGRESS.md` & `MEMORY.md` updated), keep context lean by avoiding re-reading completed files — rely on `MEMORY.md` signatures instead.

---

## 3. Hard C99 + Raylib 5.5 Guardrails (Windows 11 `w64devkit`)

1. **Compiler & Paths (Already Verified on This Machine):**
   - Compiler: `C:\raylib\w64devkit\bin\gcc.exe` (GCC 14.2, `-std=c99 -O2 -Wall -Wextra`)
   - Raylib 5.5 headers & static lib: `C:\raylib\raylib\src\raylib.h` & `libraylib.a`
   - Always build through **`.\build.ps1`** (game) and **`.\build.ps1 -Test`** (headless C unit tests).
2. **Header Discipline (Zero Circular Includes):**
   - Put ALL shared structs, enums, and `#define` constants in `include/game_types.h`.
   - `include/game_types.h` and `include/core_*.h` / `src/core_*.c` MUST **NEVER** `#include "raylib.h"`.
   - Only `src/main.c`, `src/render.c`, `src/sprites.c`, and `src/audio.c` may include `"raylib.h"`.
3. **Static Memory Over `malloc`:**
   - Use fixed-size arrays inside `GameState` (`Hero party[4]`, `BattleEnemy enemies[9]`, etc.). Avoid `malloc`/`free` in gameplay code to eliminate memory leaks and crashes.
   - For Raylib procedural audio (`Wave.data`), allocate with `RL_MALLOC(n * sizeof(short))`, call `LoadSoundFromWave(w)`, then `UnloadWave(w)`.
4. **Pixel-Perfect NES Canvas (`256×240`):**
   - Render everything to a `RenderTexture2D canvas = LoadRenderTexture(256, 240)` with `SetTextureFilter(canvas.texture, TEXTURE_FILTER_POINT)`.
   - When blitting `canvas.texture` to the window via `DrawTexturePro`, ALWAYS use **negative source height**: `(Rectangle){ 0, 0, 256.0f, -240.0f }` (OpenGL FBO is vertically flipped!).
5. **Debug-Spiral Rule:**
   - If the same compiler error or test failure happens **3 times in a row**, STOP patching blindly. Read the exact struct/prototype in the header, write down the root cause in `MEMORY.md`, simplify the failing function, and re-test.
