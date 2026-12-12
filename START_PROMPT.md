# Kickoff Prompt for OpenCode (`Qwen4-35B-A3B`)

Copy and paste the block below into OpenCode after opening the `ff1_reimagine` repository folder:

```text
Read AGENTS.md, MEMORY.md, and PROGRESS.md right now, then start executing from the first unchecked milestone (M1) in PLAN.md.

Rules for this autonomous run:
1. Follow the Non-Stop Autonomous Execution Loop in AGENTS.md — do NOT stop after finishing a milestone to ask me whether to continue; verify with `.\build.ps1 -Test` and `.\build.ps1`, update MEMORY.md and PROGRESS.md, and immediately begin the next milestone.
2. Only read the specific sections of PLAN.md and GAME_DESIGN_BIBLE.md needed for your active milestone to keep context lean.
3. Dump architecture state, new function signatures, and exact next steps into MEMORY.md at the end of every milestone so auto-compaction never causes amnesia.
4. Keep `src/core_*.c` 100% pure C99 (no raylib.h) with thorough headless unit tests in `tests/test_main.c`, and keep zero compiler warnings under `-Wall -Wextra`.

Begin M1 now.
```

## Optional: If You Want Ultra-Crisp Output While Watching Qwen4 Work
Run `/i-have-adhd` first inside OpenCode, then paste the prompt above!

## If a Session Compacts or You Restart OpenCode Later
Simply paste:
```text
Read AGENTS.md, MEMORY.md, and PROGRESS.md, run `.\build.ps1 -Test` to confirm current state, and resume autonomous implementation from the active unchecked milestone without stopping.
```
