# Academic Research & Trademark Notice

This repository (`ff1_reimagine`) is a **non-commercial, clean-room academic research artifact** accompanying the technical report *"Old Silicon, New Agents: Autonomous Offline Coding, Systems Optimization, and the Revival of Legacy GPUs"* (Paulo Alexandre de Carvalho Gomes, 2026).

## Clean-Room & Zero-Third-Party-Assets Statement
- **No copyrighted ROMs, binaries, sprites, audio recordings, or game scripts** from any third party are included in this repository.
- All C99 source code (`src/`, `include/`, `tests/`), procedural 2D pixel-art generation (`src/sprites.c`), and procedural 4-channel chiptune synthesis (`src/core_audio.c`) are original clean-room implementations authored from scratch for empirical evaluation of local offline LLM coding agents.
- The game source files (`src/`, `include/`, `tests/test_main.c`) are preserved **unmodified** from the autonomous offline `Qwen4-35B-A3B` run so third parties can independently reproduce all coverage, mutation, and specification-audit metrics reported in `TECHNICAL_REPORT.md` and `docs/AUDIT_REPORT.md`.

## Trademark Disclaimer
*"Final Fantasy"*, *"Final Fantasy I"*, and associated character, monster, spell, and location names referenced in this research prototype are registered trademarks or intellectual property of **Square Enix Co., Ltd.** *"NES"* is a trademark of **Nintendo Co., Ltd.** This project is strictly non-commercial, educational, and independent, with no affiliation, sponsorship, or endorsement by Square Enix Co., Ltd. or Nintendo Co., Ltd.

## Third-Party Open-Source Software
This study builds on or evaluates the following open-source projects (not bundled in this repository):
- **Raylib 5.5** (zlib/libpng license) — linked externally during local builds via `build.ps1`.
- **Strata**, **Qwen4-35B-A3B**, **DFlash2**, **OpenCode**, **RTK**, and **w64devkit / GCC**.
