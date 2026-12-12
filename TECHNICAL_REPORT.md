# Old Silicon, New Agents: Autonomous Offline Coding, Systems Optimization, and the Revival of Legacy GPUs

**Author:** Paulo Alexandre de Carvalho Gomes, PhD *(University of Birmingham & University of Zaragoza Alumnus; Independent Researcher, Spain)* — ORCID: [`0000-0003-2986-1157`](https://orcid.org/0000-0003-2986-1157)  
**AI Methodology:** Hybrid two-tier workflow — **Frontier Cloud Orchestrator (`Antigravity`)** for specification design, Phase 1 infrastructure/debugging, read-only telemetry, and post-`M12` adversarial auditing; **Local Offline Worker (`Qwen4-35B-A3B` on 6 GiB RTX 3060 via `OpenCode` + `Strata`)** as sole C99 implementation engineer  
**Date:** December 12, 2026 *(Revision 3 — Final Complete Edition: M0–M12 + Independent Adversarial Audit)*  
**Repository / Case Study:** [`PauloAxcel/ff1_reimagine`](https://github.com/PauloAxcel/ff1_reimagine) (NES-style *Final Fantasy I* reimagining in C99 + Raylib 5.5)  
**Hardware:** 2021 Lenovo Legion 5 — NVIDIA GeForce RTX 3060 Laptop GPU (`6,144 MiB` GDDR6, Ampere `sm_86`, 336 GB/s), Intel Core i5-11400H (6C/12T, AVX-512), `32 GiB` DDR4-3200 (`31.8 GiB` usable), WD Blue SN5000 1 TB PCIe Gen4 NVMe (DRAM-less), Windows 11  
**Target Model:** `Qwen4-35B-A3B` (`SC117` abliterated `GSQ-RCO-IQ3_XXS`, 35B MoE / ~3B active + 20.5B PLE n-gram table = **55.5B inference parameters**, ~57.5B incl. unused 2B MTP head; 100% offline)

---

## Abstract

Running autonomous coding agents locally is widely assumed to require cloud APIs or workstation GPUs with 24–96 GiB of VRAM. In this technical report, we demonstrate that a five-year-old consumer laptop with **`6,144 MiB` of VRAM** (`RTX 3060 Laptop`, Ampere `sm_86`) can run a **35B Mixture-of-Experts (MoE) + 20.5B Per-Layer Embedding (PLE)** model (`Qwen4-35B-A3B`, 3.25-bit `GSQ-RCO-IQ3_XXS`) **100% offline** at **74.8–89.3 tok/s** controlled decode (**`70.85 tok/s`** weighted across **`1,150` homogeneous live coding turns**) and **`1,015–1,264 tok/s`** chunk prefill (`999.4 tok/s` live median) across 64K-token coding sessions.

Through a six-stage systems ablation—moving from `llama.cpp b13146` (`32.0 tok/s` decode, `~90 tok/s` prefill) to `Strata` (`app 0.2.29` / `terminal 0.1.78` / `q4_lite 0.1.77`) with `DFlash2 selq4` block-diffusion drafting, PCIe 4.0 ASPM disabling, Intel UHD iGPU desktop offloading (`0 MiB` idle dGPU VRAM), Windows 2 MiB Large Pages, DRAM-less NVMe `mmap` PLE streaming, and server-side reasoning-budget control (`reasoning_budget_tokens: 2048`)—our final stack achieves a **2.34×–2.79× decode speedup** (`2.21×` live weighted) and an **11.3× prefill speedup** (`14.0×` without drafter), while eliminating multi-minute agent thinking stalls and HTTP timeouts.

Across the complete **`1,150`-turn autonomous build** (`M3–M12`, **`44.48M` prompt tokens at `92.90%` prefix-cache reuse + `1.47M` generated tokens**, seeded by a 553-line pre-authored specification with assisted `M0–M3` setup), our local offline worker completed **9 consecutive zero-touch milestones (`M4–M12`) in 5h 14m wall time**, shipping a launchable, interactively playable (though progression-blocked at Quest Step 2) **9,932-LOC C99 + Raylib 5.5 NES-style *Final Fantasy I* RPG** (`29` files, **`1,238/1,238`** self-written test assertions from `428` static `ASSERT_*` checks, `0` `-Wall -Wextra -Werror` warnings, `0` trap-UBSan faults) while holding flat decode from `<16K` (`72.5 tok/s`) to `48–64K+` (`70.7 tok/s`) across **`2.74 TiB` (`2,802 GiB`)** of PCIe KV streaming. However, an independent read-only post-`M12` adversarial audit uncovers **"The Self-Verification Illusion"**: while cleanly encapsulated core modules (`M7` quest DAG, `M8` CRC32 saves, `M10` chiptune DSP) achieved **`100%` `gcov` line coverage** and **`A2`** quality, aggregate 30-mutant kill rate was **`63.3%` (`19/30`)** and an adversarial 20-probe spec-conformance oracle targeting edge cases passed only **`15.0%` (`3/20`)** due to unverified spatial map geometry, edge-case formula bugs, and a `2,364`-line UI God-file (`MaxCC = 99`). Finally, we contrast modeled local electricity (**€0.174–€0.301**) against **same-model Cloud `Qwen4-35B-A3B` (`$0.84`)**, frontier proprietary APIs (**`$10.99–$77.25`**), and omitted cloud-orchestrator costs under Epoch AI's 13×/year cloud price decline.

---

## 1. Introduction & Motivation

Two forces have historically blocked local open-weight models from serving as real autonomous software engineering agents on everyday laptops:

1. **The Memory Wall (VRAM vs. Parameter Capacity):** Dense models capable of multi-file C/C++ implementation and debugging require 27B–70B+ parameters, far exceeding the `6–8 GiB` VRAM in mainstream consumer laptops. Offloading layers to CPU/DDR4 typically collapses decode speed to 5–30 tok/s and prompt prefill to <100 tok/s—causing coding harnesses to time out on 30K–60K token contexts.
2. **The Harness & Reasoning-Loop Gap:** Even when a local model scores well on single-turn benchmarks, multi-turn autonomous coding fails quickly without (a) persistent external state across context compactions [12,13], (b) bounded reasoning budgets to prevent 8K–12K token *Analysis Paralysis* loops [10,11], and (c) CLI output compression (`rtk`) to prevent build logs from saturating KV cache.

Late-2026 architectural shifts—specifically **ultra-sparse hybrid-attention MoE models (`Qwen4-35B-A3B`) paired with decoupled NVMe-streamable PLE tables**, **sub-3.5-bit mixed-precision quantization (`GSQ-RCO` [4,5])**, **tiered GPU/RAM/NVMe CUDA engines (`Strata` [1])**, and **compact block-diffusion speculative drafters (`DFlash2` [3])**—fundamentally alter this trade-off. This report documents a reproducible systems study, live production telemetry audit, and honest economic evaluation on a `6 GiB` Windows 11 laptop.

---

## 2. Hardware, Model, and Agent Stack

### 2.1 Hardware Specification & `6,144 MiB` VRAM Budget

| Subsystem | Specification | Role in Tiered Inference |
|---|---|---|
| **dGPU** | NVIDIA GeForce RTX 3060 Laptop (`6,144 MiB` GDDR6, `sm_86`, 336 GB/s, Driver `581.42`) | Dense layers, QSA/DeltaNet state, `8,192` resident KV cells (`int8`), `DFlash2 selq4` (`399 MiB`), ~867–1,214 hot MoE experts |
| **iGPU** | Intel UHD Graphics (11th Gen Tiger Lake) | Dedicated to Windows desktop, VSCodium, and browsers (`0 MiB` idle VRAM on RTX 3060; `5,996 / 6,144 MiB` clean pre-launch) |
| **Interconnect** | PCIe 4.0 x16 (AC ASPM disabled) | Streams cold MoE expert misses & overflow KV blocks from pinned RAM at **23.4–24.5 GB/s** H2D |
| **CPU** | Intel Core i5-11400H (6C/12T, **AVX-512**) | Parallel CPU execution of overflow expert misses (`17.6 GB/s` effective across 5 workers; `--host-core last`) |
| **System RAM** | `32 GiB` DDR4-3200 (`31.8 GiB` usable) | `11.28 GiB` pinned MoE expert arena (2 MiB Large Pages when unfragmented) + `2.3 GiB` conversation cache + KV spill |
| **NVMe SSD** | WD Blue SN5000 1 TB PCIe Gen4 (DRAM-less) | Streams the 20.5B PLE n-gram table (`10.72 GiB` `IQ4_NL`) via `--ple-io mmap` + SSD conversation spill |

*VRAM Accounting Note:* During live inference, `nvidia-smi` reports **`4,699 MiB` (`4.59 GiB`)** allocated by `strata.exe`, while Strata's internal allocator sees **`536 MiB` free headroom** (`~5,608 MiB` total occupied across CUDA context, cuBLAS/graph workspaces, `--vram-reserve-mib 448`, and WDDM overhead).

### 2.2 Model & Agent Harness
- **Base Model:** `Qwen/Qwen4-35B-A3B` (40 layers = 30 Gated DeltaNet linear-attention + 10 Qwen Sparse Attention; 256 routed experts, top-8 active = ~3B active params/token; 20.5B PLE n-gram lookup table = **55.5B active-architecture parameters**, plus an unloaded ~2B in-file MTP head; native 1M context).
- **Quantization:** `SC117` abliterated `GSQ-RCO-IQ3_XXS` (`14.47 GiB` shard 1, ~3.25 bpw via ISTA-DASLab's GSQ + RCO [4,5]) paired with Unsloth's shard 2 (`Qwen4-35B-A3B-UD-Q6_K_XL-00002-of-00002.gguf`, `10.72 GiB`, whose `per_layer_token_embd.weight` tensor is `IQ4_NL` / GGUF type 20, required for Strata compatibility).
- **Speculative Drafter:** `RadixArk/Qwen4-35B-A3B-Dflash2` packed in `q4_0-selq4` (`213 MiB` on disk, `399 MiB` VRAM).
- **Coding Agent Harness:** `OpenCode v1.19.6` in `VSCodium` (`64K` context, `16K` max output, auto-compaction + pruning) + **`rtk v1.3.0`** global plugin (60–90% CLI output compression) + `<150`-line `MEMORY.md` / `PROGRESS.md` external ledger (`<=180`-line chunked writes, mandatory headless C99 test verification per milestone).

---

## 3. Systems Optimization Ablation & Production Telemetry

![Strata 0.2.29 x Qwen4-35B-A3B Benchmark Progression on 6 GB RTX 3060 Laptop](docs/strata-rtx3060-6gb-benchmark.png)

### 3.1 Six-Stage Systems Progression (Single-Trial Controlled Probes)
Each stage was probed on two fixed prompts: **(a) Short coding prompt** (`38` prompt → `200` generated tokens, C99 quicksort) and **(b) Real source-file prompt** (`7,558` prompt tokens from `core_combat.c` → `200` generated tokens). *Methodological caveats:* Stages 2–6 represent `N=1` single-shot probes (no multi-trial CI bars); Stage 1 (`llama.cpp b13146`) ran prior to host-level ASPM/iGPU/Large-Page tuning and without an exhaustive `-ncmoe` / `q8_0` KV sweep, so Stage 1 serves as a realistic out-of-the-box baseline rather than a fully tuned `llama.cpp` upper bound.

| Stage | Engine & Configuration | Short Decode | 7.5K File Decode | 7.5K Cold Prefill | Expert VRAM Hit (+PCIe) | Process VRAM / Temp |
|---|---|---:|---:|---:|---:|---|
| **1. Baseline** | `llama.cpp b13146` (`-ncmoe 34`, native `MTP2`, pre-host-tuning) | 32.0 tok/s | 32.0 tok/s | ~90 tok/s (~84 s) | CPU-bound | 5.20 GiB / 52°C |
| **2. Engine Swap** | `Strata` (`q4_lite 0.1.77`) stock (`--ple-io mmap`, no drafter, 4 KiB pages) | 53.3 tok/s | 54.4 tok/s | 902.7 tok/s (8.37 s) | 77.7% (+13.9%) | 4.60 GiB / 58°C |
| **3. MTP Test** | Strata + in-file `blk.40` MTP (`--mtp-q4 all --spec 3`) | 48.9 tok/s | 39.4 tok/s *(regressed)* | 703.4 tok/s (10.7 s) | 67.2% (+35.3%) | 4.62 GiB / 59°C |
| **4. Max-VRAM Tune** | Strata + `qwen4_strp_ranks.bin` + `--vram-reserve-mib 448` + `--ram-keep-gib 5` + `--host-core last` + **ASPM off** | 58.7 tok/s | 59.7 tok/s | **1,263.6 tok/s (6.0 s)** | **79.4% (+13.2%)** | 4.79 GiB / 57°C |
| **5. DFlash2 `selq4`** | Stage 4 + `DFlash2 selq4` (`--spec 4 --draft-conf 0.70 --draft-fallback none`, 4 KiB pages) | 66.8 tok/s *(93.5% acc)* | 60.2 tok/s *(85.6% acc)* | 1,079.2 tok/s (7.0 s) | 73.0% (+23.8%) | 4.59 GiB / 61°C |
| **6. Full Stack (Final)** | **Stage 5 + Intel iGPU desktop offload + 2 MiB Large Pages + clean reboot** | **89.3 tok/s** *(92.9% acc)* | **74.8 tok/s** *(84.3% acc)* | 1,015.1 tok/s (7.4 s) | 69.8% (+26.6%) | **4.59 GiB** / 59°C |

### 3.2 Five Key Engineering Findings on `6 GiB` Windows Hardware
1. **Why `Strata` Crushes `llama.cpp` on Prefill (11×–14×):** `llama.cpp` executes CPU-offloaded MoE experts on DDR4-3200 (~40 GB/s), capping prompt ingestion at ~90 tok/s (~7+ minutes for a 40K coding prompt—triggering OpenCode's 5-minute HTTP header timeout). Strata keeps hot experts in VRAM, streams misses over PCIe 4.0 to Tensor Cores, and executes small overflow chunks on AVX-512 CPU threads in parallel, hitting **1,015 tok/s** with DFlash2 (**1,264 tok/s** without drafter, a `-19.7%` prefill trade-off for the +25–52% decode win).
2. **Why In-File `MTP` Regressed While `DFlash2 selq4` Won on `6 GiB` VRAM:** Unlike sequential autoregressive drafters (`EAGLE-3` [2]) or heavy in-file `blk.40` MTP heads (~576 MiB VRAM, which evicted hot experts until hits dropped `77.7% → 67.2%` and decode *regressed* `54.4 → 39.4 tok/s`), `DFlash2` [3] uses parallel block-diffusion drafting in just **`399 MiB`** (`--draft-fallback none` avoids loading MTP). Clamping to `--spec 4 --draft-conf 0.70` prevents over-drafting misses on tight VRAM cards.
3. **De-Confounding Stage 5 → Stage 6 (iGPU Offload vs. 2 MiB Large Pages):** Stage 6 bundled Intel iGPU desktop offloading (`VSCodium`, `Chrome`, `Edge`, `Brave` pinned to iGPU via `UserGpuPreferences`, freeing `500–900 MiB` of WDDM desktop VRAM), `SeLockMemoryPrivilege` 2 MiB Large Pages, and a clean reboot (note: PCIe ASPM was *already* disabled in Stage 4, lifting cold H2D probes from `8.7 → 23.4–24.5 GB/s`). Direct in-log A/B comparison across post-reboot live coding runs isolates the Large Pages contribution cleanly: **Boot 3 (2 MiB Large Pages, `N=52`) averaged `74.84 tok/s`** vs. **Boot 4 (4 KiB fallback after Windows RAM fragmentation `error 1450`, `N=65`) at `73.44 tok/s` (`+1.9%` delta)**. Thus, the bulk of the Stage 5 → Stage 6 jump (`60.2 → 74.8 tok/s`) came from **eliminating WDDM desktop VRAM/Sysmem contention via iGPU offloading**, while 2 MiB Large Pages adds a modest ~2% boost when unfragmented.
4. **DRAM-Less NVMe `--ple-io mmap` & Calibrated Expert Ranks:** On a DRAM-less WD Blue SN5000, default `--ple-io direct` measured only `29 MB/s` (`7,112 rows/s`); switching to `--ple-io mmap` eliminated PLE stalls. Loading Strata's frequency-ranked `qwen4_strp_ranks.bin` (with `--expert-profile-save`) and `--ram-keep-gib 5` enabled `2.3 GiB` RAM conversation caching and fast SSD restores (**median `76.0 ms`**).
5. **Quality-Parity Trade-Off Disclosure:** Strata auto-enables `ADAPT_FETCH` on `<=16 GiB` GPUs (non-bit-identical text), alongside `IQ3_XXS` weights, `--kv int8`, and `DFlash2 --draft-conf 0.70`. We did not run a standalone WikiText perplexity comparison against BF16/`llama.cpp`, relying instead on downstream C99 compilation and unit-test correctness (Section 4).

### 3.3 Comparison Against 2025–2026 State-of-the-Art Consumer Offloading Systems

| System / Paper | GPU (VRAM) | Model (Total / Active) | Decode (tok/s) | Prefill (tok/s) | Context / Normalization Notes |
|---|---|---|---:|---:|---|
| **This Study (`Strata + DFlash2`)** | **RTX 3060 Laptop (`6 GiB`)** | **Qwen4-35B-A3B + 20.5B PLE (55.5B / 3B)** | **74.8–89.3** *(70.85 live)* | **1,015–1,264** *(1,273 live peak)* | 336 GB/s GDDR6; ~25–30% peak BW efficiency incl. PCIe offload |
| **Strata (8 GiB Desktop)** [1] | RTX 3060 / 3060 Ti (`8 GiB`) | Qwen4-35B-A3B (+ PLE) | 70.0–80.5 *(87 peak)* | 1,300–1,483 | Community/project benchmarks; 33% more VRAM, desktop TGP |
| **llama.cpp (`-ncmoe` + MTP)** | RTX 3060 (`12 GiB` desktop) | Qwen4-35B-A3B (+ NVMe PLE) | 45–80 *(65–77 typ.)* | ~1,700+ | Community 12 GiB runs; 2× VRAM capacity vs. laptop |
| **KTransformers (SOSP '25)** [6] | RTX 4090 (`24 GiB`) + 384 GiB DDR5 | DeepSeek-V3/R1 (671B / 37B) | 8–14 | 50–286+ | **12× larger active params**; CPU AMX-bound |
| **PowerInfer-2** [7] | Mobile SoC (CPU+NPU) | TurboSparse-Mixtral-47B | 11.7 | — | Flash-to-DRAM neuron-cluster streaming |
| **Fiddler (ICLR '25)** [8] | Single `24 GiB` GPU + CPU | Mixtral-8x7B (FP16, >90 GB) | >3 | — | Unquantized FP16; activation-shipping offload |

**Takeaway:** Sustaining **74.8–89.3 tok/s** controlled (**`70.85 tok/s`** weighted across `1,150` live turns) on a **`6 GiB` mobile GPU** matches published 2026 **desktop `8 GiB`** Strata benchmarks and **`12 GiB` `llama.cpp`** runs despite carrying **25%–50% less VRAM**.

### 3.4 Clean Production Telemetry (`1,150` Homogeneous `DFlash2` Logical Turns) & Context Scaling

![Autonomous 9,932-LOC Build Velocity and 1,150-Turn Context Scaling](docs/ff1-autonomous-build-velocity.png)

To avoid multi-boot contamination and counter-parsing artifacts, `docs/extract_telemetry.py` enforces three strict hygiene filters on `qwen4-sc117.engine.log`: **(1)** excludes non-`DFlash2` Boots 0–1 (`31` reqs, `53.8 tok/s`) and synthetic Section 3.1 benchmark prompts (`38`/`7,558` tok); **(2)** computes **true per-request deltas** from Strata's cumulative `KV streaming:` counter; and **(3)** merges two-phase `reasoning_budget_tokens: 2048` splits (`gen == 2048` + immediate `</think>` continuation) into **single logical agent turns** so reused prompt tokens, TTFT, and cap rates are never double-counted.

| Context Bucket | Logical Turns ($N$) | Weighted Decode | Mean ± SD | Median Gen Tok | Expert VRAM Hit | **True KV Delta VRAM Hit** | **KV RAM Read / Turn** | Draft Accept | Suffix Share |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **`<16K` tokens** | 13 | **72.54 tok/s** | 64.5 ± 9.0 | 287 | 75.1% | **98.6%** | `234 MiB` | 79.1% | 7.5% |
| **`16K–32K` tokens** | 368 | **68.63 tok/s** | 62.8 ± 6.6 | 246 | 73.5% | **94.6%** | `994 MiB` | 78.7% | 19.6% |
| **`32K–48K` tokens** | 499 | **71.68 tok/s** | 66.1 ± 7.2 | 670 | 72.7% | **91.2%** | `3,410 MiB` | **84.8%** | **31.8%** |
| **`48K–64K+` tokens** | 270 | **70.74 tok/s** | 64.1 ± 7.8 | 410 | 72.9% | **89.6%** | **`2,960 MiB`** | **83.9%** | 18.4% |

**Honest Interpretation (Avoiding Confounder Traps):**
- **Resilient Long-Context Decode Under 14.6× KV RAM Spill Growth:** Unlike severe PCIe weight-offloading cliffs documented on dense/large models (*Silicon Showdown*, >90% collapse on 70B+ PCIe CPU weight offload [15]), `Qwen4-35B-A3B`'s 30 Gated DeltaNet linear-attention layers + 10 QSA layers keep true per-request KV VRAM hits at **`89.6%`** at `48–64K+` (even while streaming **`2,960–3,410 MiB/turn`** from DDR4 and logging `KV OVERFLOW` on most turns above 16K). Weighted decode stays virtually flat (`72.54 → 70.74 tok/s`, `-2.5%` delta; well within `±7–8 tok/s` turn variance).
- **Confounder Transparency (Generation Length & Suffix Drafting):** Stratifying all `1,150` turns by output length confirms that **generation length and bulk-code suffix matching strongly drive per-turn speed**:
  - `20–199` generated tok ($N=363$, short JSON tool calls): **`58.18 tok/s`** (`63.3%` draft accept)
  - `200–999` generated tok ($N=368$): **`64.20 tok/s`** (`74.7%` draft accept)
  - `>=1,000` generated tok ($N=419$, bulk C99 modules/tables): **`72.37 tok/s`** (`85.3%` draft accept)
  Because `32–48K` turns had longer median outputs (`946` tok) and higher suffix-drafting share (`30.6%`), both **in-context code repetition** and **output-length amortization** explain why high-context turns sustain `71+ tok/s`. A controlled fixed-output (`gen=512`) synthetic context sweep remains future work to fully decouple these factors.

**Full `1,150`-Turn Homogeneous Production Summary (`Boots 3–5`, `1,336` raw HTTP reqs $\to$ `1,150` logical turns, Complete `M3–M12` Build):**
- **Token Volume & Prefix Reuse:** **`44,483,862` initial prompt tokens** (`41,323,651` reused = **`92.90%`** prefix-cache reuse + `3,163,745` newly prefilled, including `+3,534` phase-2 continuation header tokens across `186` merged cap splits) and **`1,472,459` generated tokens** (**`30.2:1`** input:output ratio).
- **Tail Latency (SLO):** **TPOT** `P50 = 15.46 ms/tok`, `P90 = 18.22 ms/tok`, `P99 = 20.45 ms/tok`; **TTFT** `P50 = 1.69 s` (`1,685 ms`), `P90 = 5.37 s` (`5,369 ms`), `P99 = 17.56 s` (`17,559 ms`) (`794` chunk prefills $\ge 512$ tok: median **`999.4 tok/s`**, weighted **`996.5 tok/s`**, peak **`1,273.0 tok/s`**; max single-turn decode **`88.2 tok/s`**).
- **Tiered Memory & Speculation:** Total draft accept **`83.46%`** (`26.5%` from suffix drafts at `87.3%` acc, `73.5%` from `DFlash2`); lookup-weighted MoE expert VRAM hit **`72.92%`** (`24.37%` PCIe H2D misses); weighted KV delta VRAM hit **`91.55%`** (**`2,802.1 GiB` = `2.74 TiB`** total RAM KV streamed, `2,495 MiB/turn`); `69` SSD conversation spills (med `827.5 ms`) and `47` restores (med **`70.5 ms`**).
- **True Server-Side Reasoning-Cap Rate (Homogeneous `Boot 5`, `1,033` logical turns):** Exactly **`186 / 1,033` logical turns (`18.0%` — ~1 in 5.5 turns)** hit the `2,048`-token reasoning cap and were cleanly transitioned into action, confirming how frequently uncapped local reasoning risks *Analysis Paralysis* [10,11].

---

## 4. Autonomous Coding Case Study: `ff1_reimagine`

### 4.1 Task Design, Specification Overhead & Strict Role Separation
To evaluate a `6 GiB` local agent on a multi-file systems build, we tasked it with implementing an authentic NES-style *Final Fantasy I* reimagining in **pure C99 + Raylib 5.5** (`ff1_reimagine`), structured into 13 verifiable milestones (`M0`–`M12`) with zero `raylib.h` in `src/core_*.c`, zero dynamic `malloc`/`free` in core modules, deterministic `xorshift32` PRNG, and mandatory green builds (`.\build.ps1`, `.\build.ps1 -Test`) before updating `PROGRESS.md` and `<150`-line `MEMORY.md`.

**Experimental Protocol — The "Frontier-Architect / Local-Worker" Split:**
1. **Pre-Build Specification & Phase 1 Infrastructure (`Antigravity` Cloud Orchestrator + Human PI):** Authored the complete architecture and game specification before local coding began, performed the 6-stage `Strata` host optimization, and debugged early harness failures during `M0–M3`.
2. **Strict Zero-Touch Isolation (`M4–M12`, `Qwen4-35B-A3B` Local Only):** After `M3`, the cloud orchestrator made **zero edits** to `src/`, `include/`, `tests/`, `PROGRESS.md`, or `MEMORY.md`, acting strictly as a read-only telemetry observer.
3. **Post-`M12` Adversarial Audit (`Antigravity` Auditor + Deterministic Scripts):** Upon `M12` completion, run automated coverage, sanitizer, mutation, and blind-oracle verification (Section 4.4).

**Specification Overhead (Quantifying Spec-Engineering Bias):**  
Because the local model executes high-precision spec-to-C99 implementation rather than unguided architecture design, we report the exact cloud-authored specification footprint:

| Pre-Authored File | Lines | Bytes | Est. Tokens (~4 B/tok) | Role |
|---|---:|---:|---:|---|
| `PLAN.md` | 151 | 13,157 | ~3,289 | 13-milestone architecture & acceptance criteria |
| `GAME_DESIGN_BIBLE.md` | 277 | 18,854 | ~4,714 | Authoritative NES formulas, tables & 28-step quest DAG |
| `AGENTS.md` | 66 | 5,148 | ~1,287 | Chunked-write (`<=180` lines), test-gate & `MEMORY.md` rules |
| `build.ps1` | 59 | 2,002 | ~500 | GCC 14.2 C99 + Raylib 5.5 build & `-Test` runner |
| **Total Spec Footprint** | **553** | **39,161** | **~9,790** | **Final Code-to-Spec expansion: `18.0×` (`9,932 / 553` LOC)** |

### 4.2 Real-World Failure Modes Diagnosed & Fixed Live

| Observed Failure Mode | Root Cause | Engineering Fix | Measured Outcome |
|---|---|---|---|
| **Truncated large file writes (M1)** | OpenCode `output: 8192` clipped 400-line C tables mid-JSON | Raised `output: 16384` + `<=180`-line chunked-write rule in `AGENTS.md` | Zero tool-call truncations afterward |
| **HTTP header timeouts at 35K–45K ctx (M3)** | `llama.cpp` 90 tok/s CPU prefill exceeded OpenCode's ~5 min timeout | Migrated backend to `Strata + DFlash2` (`999.4 tok/s` med prefill) + `timeout: 600000` | Cold 55.4K prefill dropped **~10.3 min → 51.6 s**; zero timeouts |
| **8K–11K token overthinking stalls (M3)** | Uncapped server-side reasoning (`effort: high`) burned 2.5 min/turn inside `<think>` | Enabled Strata `"reasoning_budget_tokens": 2048`, `"effort": "low"`, `"reasoning_loop_recovery": true` | **M3 unstuck immediately**; capped **18.0%** (`186/1,033`) of Boot 5 turns cleanly [10,11] |
| **Context rot across compactions** | Summarization loses exact struct/file invariants (`CompAct-Bench` [12]) | Enforced `<150`-line external `MEMORY.md` + `PROGRESS.md` ledger + `rtk` 60–90% CLI filtering | Zero build-breaking architectural drift across 12+ compactions & `9,932` C99 LOC |

### 4.3 Longitudinal Build Progress (Bundled Stack Intervention)

*Methodological Note:* Phase 1 (`M0–M2`, `llama.cpp b13146`) and Phase 2 (`M3–M12`, `Strata + DFlash2`) represent an **observational longitudinal case study across a bundled 6-variable stack intervention** (engine, drafter, `output: 16384`, chunked writes, `reasoning_budget_tokens: 2048`, `timeout: 600000`), not an isolated single-variable experiment. In `docs/build_progress_log.csv`, Phase 1 rows are retrospective milestone-end filesystem timestamps; automated 10-minute polling began at `20:14` during `M5`.

| Phase | Milestone | Primary Module LOC (`core_*.h/.c`) | Total Repo LOC at End | Wall Window | Status |
|---|---|---:|---:|---|---|
| **Phase 1 (`llama.cpp` Debug)** | **M0** Skeleton & RNG | `24` (`core_rng.c` + base) | *(shared grew)* | `10:07` | `[x]` Complete |
| **Phase 1 (`llama.cpp` Debug)** | **M1** Core Data Tables | **523** (`core_data`) | *(retrospective)* | `11:09–13:08` *(~1h 59m)* | `[x]` Complete |
| **Phase 1 (`llama.cpp` Debug)** | **M2** Party, Magic & Leveling | **455** (`core_party`) | *(retrospective)* | `13:12–14:14` *(~1h 02m)* | `[x]` Complete |
| **Phase 1→2 Transition** | **M3** Combat Engine | **806** (`core_combat`) | *(stalled Ph1; solved Ph2)* | `14:30–19:10` *(~15m post-fix)* | `[x]` Complete |
| **Phase 2 (`Strata + DFlash2`)** | **M4** Overworld, Render & Playable Loop | **361** (`world`+`render`) + `786` `main.c` | **3,913** | `19:17–19:31` *(**14 min**)* | `[x]` Complete (`675` tests) |
| **Phase 2 (`Strata + DFlash2`)** | **M5** 15 Towns, Shops, Inns & Clinics | **763** (`core_town`) + `330` `main.c` + `216` tests | **5,222** | `19:41–20:26` *(**~45 min**)* | `[x]` Complete (`758` tests) |
| **Phase 2 (`Strata + DFlash2`)** | **M6** 12 Story Dungeons & Bosses | **555** (`core_dungeon`) + `359` `main.c` + `240` tests | **6,395** | `20:34–21:44` *(**~65 min**)* | `[x]` Complete (`847` tests) |
| **Phase 2 (`Strata + DFlash2`)** | **M7** 28-Step Quest DAG | **198** (`core_quest`) + `main.c` hooks + `180` tests | **6,780** | `21:44–22:44` *(**~53 min**)* | `[x]` Complete (`1,070` tests) |
| **Phase 2 (`Strata + DFlash2`)** | **M8** Field Menu & Binary CRC32 Saves | **269** (`core_save`) + `434` `main.c` + `235` tests | **7,749** | `22:44–23:24` *(**~30 min**)* | `[x]` Complete (`1,115` tests) |
| **Phase 2 (`Strata + DFlash2`)** | **M9** Procedural NES Sprite Atlas (127 sprites) | **994** (`sprites`+`layout`) + `render`/`main` | **8,813** | `23:24–23:44` *(**17 min**)* | `[x]` Complete (`1,127` tests) |
| **Phase 2 (`Strata + DFlash2`)** | **M10** 8-Bit Chiptune Audio (7 BGM, 11 SFX) | **384** (`core_audio`) + **138** (`audio`) + tests | **9,515** | `23:44–00:06` *(**14 min**)* | `[x]` Complete (`1,228` tests) |
| **Phase 2 (`Strata + DFlash2`)** | **M11** Battle Juice, VFX & Ending Credits | **277** (`main.c`) + `137` tests | **9,931** | `00:06–00:14` *(**~10 min**)* | `[x]` Complete (`1,238` tests) |
| **Phase 2 (`Strata + DFlash2`)** | **M12** `-Werror` Gate & `README.md` | Build gate & docs | **9,932** | `00:14–00:24` *(**~8 min**)* | `[x]` Complete (`0` warnings) |

> **[FINAL M0–M12 AUTONOMOUS BUILD SCORECARD — VERIFIED READ-ONLY]**  
> - **Final C99 Codebase:** **`9,932 LOC`** across **`29` files** (`14` `.c` + `14` `.h` + `tests/test_main.c`; **`18.0×`** Code-to-Spec expansion over `553` spec lines; **`0` compiler warnings** under `-std=c99 -O2 -Wall -Wextra -Werror`)  
> - **Phase 2 Zero-Touch Streak:** **`9` consecutive milestones (`M4–M12`) in `5h 14m` wall time** (`19:10 → 00:24`) with **`0` human code edits**  
> - **Self-Written Tests vs. Adversarial Audit:** **`1,238 / 1,238` self-tests passing** (`428` static `ASSERT_*` macro calls), **`0` trap-UBSan faults**, **`81.56%` core `gcov` line coverage**, **`63.3%` (`19/30`) semantic mutation kill score**, **`15.0%` (`3/20`) adversarial blind spec oracle** (see Section 4.4 & `docs/AUDIT_REPORT.md`)  
> - **Total Local Active Electricity (`1,150` turns):** **`€0.174–€0.301` (`$0.188–$0.326`)** vs. **`$0.84`** Cloud `Qwen4-35B-A3B` and **`$10.99–$77.25`** proprietary cloud APIs

### 4.4 Post-`M12` Independent Adversarial Audit: The Self-Verification Illusion

![Post-M12 Complexity Matrix and The Self-Verification Illusion](docs/ff1-complexity-audit-matrix.png)

Upon `M12` completion, we froze all game source files (**zero edits** to `src/`, `include/`, `tests/test_main.c`, `build.ps1`, `PROGRESS.md`, `MEMORY.md`, `README.md`) and executed all five deterministic verification gates plus a human Raylib playtest (full `file:line` catalog in [`docs/AUDIT_REPORT.md`](docs/AUDIT_REPORT.md)):

- [x] **1. Strict Zero-Warning Gate (`-std=c99 -O2 -Wall -Wextra -Werror`):** **PASS (`14 / 14` C files, `0` warnings, `0` errors)** + clean architecture (`0` `raylib.h` includes and `0` `malloc`/`free` calls across all 10 `src/core_*.c` files).
- [x] **2. Line & Branch Coverage (`gcov`, `src/core_*.c`, `1,659` executable lines):** **`81.56%` aggregate line coverage** (`7/10` core modules $\ge 80\%$: `core_quest.c`, `core_save.c`, `core_audio.c`, `core_world.c` each hit **`100.0%`**), but **`core_combat.c` (`64.35%` lines / `39.67%` branches taken)** and **`core_party.c` (`66.12%` lines / `41.82%` branches taken)** fell well below 80%, while the **`3,541`-LOC presentation layer (`main.c`, `sprites.c`, `render.c`, `audio.c`) had `0%` automated coverage**.
- [x] **3. 30-Mutant Semantic Fault-Injection (`docs/run_mutation_audit.py`):** **Killed `19 / 30` (`63.3%`) | Survived `11` | `0` compile errors.** Surviving blind spots included changing Fighter starting HP (`35→20`), changing `FIRE` spell power (`10→99`), deleting consumable stock decrement, disabling physical armor absorb, letting players flee from bosses, breaking Clinic revival, breaking `WARP` floor ascent, and bypassing save header magic validation.
- [x] **4. Trap-Based UBSan & Assertion Taxonomy:** Compiled and executed all `1,238/1,238` tests cleanly under **`-fsanitize=undefined -fsanitize-undefined-trap-on-error`** (`0` UB traps; `w64devkit` GCC 14.2 omits `-lubsan`, so trap-mode UBSan was used). Static analysis of `tests/test_main.c` (`1,553 LOC`, `428` macro calls) showed `test_m9_sprite_layout` checked only `12` layout arithmetic constants (`0` pixel checks) and `test_m11_battle_events` checked only `10` event-queue hooks (`0` timing/rendering invariants).
- [x] **5. Adversarial Blind Spec Oracle (`docs/test_audit_oracle.c`) & Human Playtest:** Compiled 20 targeted `GAME_DESIGN_BIBLE.md` invariant & boundary probes independently of `tests/test_main.c`. Only **`3 / 20` (`15.0%`) passed** (`O18` 28-step quest DAG, `O19` save CRC32 corruption rejection, `O20` deterministic audible chiptune synth); **`17 / 20` failed**, confirming critical bugs missed by all 1,238 self-tests:
  - **Spatial / Progression Blocker (`M4`, Grade `A0`):** Temple of Fiends `(32,30)` (Quest Step 2) is stamped inside a solid 9×5 `TILE_MOUNTAIN` rectangle (`core_world.c:108,134`), making it unreachable on foot; `VEHICLE_SHIP` enters all land tiles (`core_world.c:22-39`); northern Airship continents overlap southern grass so Gaia is walkable at Lv1.
  - **Core Formula & Combat Bugs (`M1–M3, M5–M6`, Grade `A1`):** Promoted classes (`Knight..Black Wizard`) have all-zero stats (`core_data.c:25-36`), wiping `base_hit`/`base_mdef` on promotion and spawning a `0 HP` Knight if selected at creation; armored Lv30 Fighters are downgraded to `ABS = level` (`core_party.c:117-121`); Lv2–8 Vancian slots never unlock on level-up; `party_use_item` never checks stock (`>0`); Boss `SPELL_SLOW` slows the boss itself (`core_combat.c:371-376`), boss AoE hits only 1 hero, `SPELL_FADE` deals `0` damage, and `Ribbon` is ignored; only Melmond has a gear shop and buys always overwrite Hero 0 (`core_town.c:16-60,556-565`); killing Earth Cave Vampire immediately triggers Lich's death and lights the Earth Orb (`core_dungeon.c:395-413`).
  - **Human Playtest UX Findings (`M9, M11`):** Live play of `build\ff1_reimagine.exe` immediately confirmed why the game felt "off"—a horizontal battle menu (`FIGHT MAGIC ITEM RUN`) wired to `UP`/`DOWN` keys (`main.c:1763-1764` vs. `2061`), all 4 hero actions dumping in 1 simultaneous frame (`main.c:1890-1903`), choppy 6-tile/s grid-snap movement, a permanently frozen Shop Sell cursor (`main.c:1643-1657`), literal `"SLOT %d"` strings (`main.c:382`), and battle sprite/HUD overlaps—driven by `main.c` swelling into a `2,364`-LOC God-file (`update_battle` **McCabe CC = 99**).

### 4.5 Quantitative Task Complexity Taxonomy & Falsifiable Hypothesis *(Anchored & Partitioned)*

To replace subjective "easy/hard" labels with reproducible software metrics, we define an **equal-weight (`0.25` uninformative prior)** four-axis complexity index $D_m \in [1.0, 10.0]$, reporting the **raw 4-tuple alongside $D_m$** (so non-compensatory failure modes like perceptual quality vs. structural coupling are never hidden by averaging; post-`M12` sensitivity analysis will verify robustness to weight perturbation):

$$D_m = 0.25\,(C_{\text{couple}} + C_{\text{logic}} + C_{\text{verif}} + C_{\text{ctx}})$$

#### A. Objective Operational Bin Cutoffs (Reproducible Static-Analysis Anchors)

| Bin Score | $C_{\text{couple}}$ (`#include` edges + shared structs touched) | $C_{\text{logic}}$ (`lizard` max McCabe CC per module) | $C_{\text{verif}}$ (% `PLAN.md` criteria *non-verifiable* by headless tests) | $C_{\text{ctx}}$ (Repo KLOC at milestone start) |
|---:|---|---|---|---|
| **1–2** | `0–2` edges/structs | Max CC `1–4` | `0%` (100% deterministic oracle) | `< 1.0 KLOC` |
| **3–4** | `3–5` edges/structs | Max CC `5–8` | `1%–20%` (minor UI glue) | `1.0 – 3.0 KLOC` |
| **5–6** | `6–9` edges/structs | Max CC `9–14` | `21%–45%` (mixed core + UI screens) | `3.1 – 5.5 KLOC` |
| **7–8** | `10–14` edges/structs | Max CC `15–22` | `46%–75%` (heavy visual/UX state) | `5.6 – 8.5 KLOC` |
| **9–10** | `>= 15` edges/structs | Max CC `>= 23` | `> 75%` (perceptual art/DSP/VFX) | `> 8.5 KLOC` |

#### B. Partitioned Milestone Map — Pre-Registered Predictions vs. Post-`M12` Measured Audit
Each milestone was graded strictly read-only after `M12` (`A3` = zero human touch & zero audit defects; `A2` = autonomous w/ minor non-blocking defects; `A1` = functional w/ major logic/UX defects or required intervention; `A0` = playable progression blocker) using measured McCabe CC, `gcov` line coverage, mutation kill scores, and the blind spec oracle:

| Registration Partition | Milestone | Expected $D_m$ | **Measured $(C_{\text{cp}}, C_{\text{lg}}, C_{\text{vf}}, C_{\text{cx}})$** | **Measured $D_m$** | Max McCabe CC | Core `gcov` / Mutants | **Audited Grade** |
|---|---|---:|---|---:|---:|---|:---:|
| **Retrospective** | **M0** RNG & Skeleton | 1.00 | `(1, 1, 1, 1)` | **1.00** | `2` | `93.3%` / `0/2` | **`A2`** |
| **Retrospective** | **M1** Core Data Tables | 1.50 | `(3, 1, 1, 1)` | **1.50** | `1` | `75.0%` / `1/3` | **`A1`** |
| **Retrospective** | **M2** Party & Leveling | 2.75 | `(4, 9, 2, 2)` | **4.25** | `26` | `66.1%` / `3/4` | **`A1`** |
| **Retrospective** | **M3** Combat Engine | 4.50 | `(6, 10, 2, 3)` | **5.25** | **`76`** | `64.4%` / `2/4` | **`A1`** |
| **Retrospective** | **M4** World & Render | 4.75 | `(6, 7, 5, 4)` | **5.50** | `15` | `100%` / `3/3` *(map bug)* | **`A0`** |
| **Retrospective** | **M5** 15 Towns & Shops | 5.00 | `(6, 7, 5, 5)` | **5.75** | `17` | `96.3%` / `2/3` | **`A1`** |
| **Mid-Flight** | **M6** 12 Dungeons | 5.75 | `(7, 10, 5, 6)` | **7.00** | **`37`** | `92.1%` / `2/3` | **`A1`** |
| **Pre-Registered** | **M7** 28-Step Quest DAG | 6.25 | `(8, 3, 2, 7)` | **5.00** | **`5`** | **`100%` / `3/3`** *(O18 PASS)* | **`A2`** |
| **Pre-Registered** | **M8** Saves & Field Menu | 5.25 | `(6, 6, 3, 7)` | **5.50** | `13` | **`100%` / `2/3`** *(O19 PASS)* | **`A2`** |
| **Pre-Registered** | **M9** 127 NES Sprites | 6.50 | `(4, 8, 9, 8)` | **7.25** | `22` | `0%` (UI) / — | **`A1`** |
| **Pre-Registered** | **M10** 8-Bit Chiptune DSP | 7.25 | `(4, 8, 8, 9)` | **7.25** | `22` | **`100%` / `1/2`** *(O20 PASS)* | **`A2`** |
| **Pre-Registered** | **M11** Battle VFX & Credits | 7.25 | `(8, 10, 9, 10)` | **9.25** | **`99`** | `0%` (UI) / — | **`A1`** |
| **Pre-Registered** | **M12** `-Werror` & README | 4.75 | `(5, 2, 2, 10)` | **4.75** | — | `100%` `-Werror` | **`A2`** |

**Evaluating Our Pre-Registered Hypothesis (`M7–M12`):**  
The audit strongly validated our **non-compensatory 4-vector design**—and revealed a sharp architectural split:
1. **Clean Encapsulation Defeats High Expected Complexity (`M7`, `M8`, `M10` → `A2`):** Even late in the 64K session (`6.4–9.5 KLOC`), whenever the local agent decoupled a feature into a pure-C99 module with crisp mathematical invariants (`core_quest.c` MaxCC=5, `core_save.c` MaxCC=13, `core_audio.c` MaxCC=22), it achieved **`100.0%` `gcov` coverage** and passed all three corresponding blind oracle checks (`O18`, `O19`, `O20`).
2. **Unverifiable Geometry & God-File Coupling Break Reliability (`M4` → `A0`, `M11` → `A1` at $D_m=9.25$):** Spatial world generation (`M4`) and monolithic interactive UI orchestration (`M11`, where `main.c` grew to `2,364 LOC` and `update_battle` hit **McCabe CC = 99**) suffered the gravest failures precisely because $C_{\text{verif}}$ was high and no external oracle constrained them. **No milestone reached `A3`** (`0` defects), confirming that self-written tests alone are insufficient as a final quality gate for 3.25-bit local agents.

#### C. Scoped Capability Taxonomy & Falsifiable Hypothesis
Because `N=1` repository (`k=13` sequential milestones) cannot statistically prove cross-domain reliability across enterprise software, we frame the table below as a **scoped hypothesis** anchored to published `Qwen4-35B-A3B` benchmarks (explicitly distinguishing *heavily specified + scaffolded* local execution from *unguided* benchmark scores):

| Tier | $D_m$ Range | Heuristic Benchmark Reference (`Qwen4-35B-A3B` Base) | Falsifiable Hypothesis (3.25-Bit Local + Full Spec Harness) | Recommended Production Split |
|---|---|---|---|---|
| **Tier 1 (Isolated)** | `1.0–3.5` | `LiveCodeBench v6` (`72–78.5%`, 4-bit/NVFP4) | High zero-touch reliability (`A2–A3`) on self-contained, test-verified modules | **100% Local** |
| **Tier 2 (Scaffolded Multi-File)** | `3.6–5.8` | `DeepSWE v1.1` (`61.8%`) / `NL2Repo` (`51.7%`, unguided vendor) | Spec + `MEMORY.md` + test gates lift heavily specified C99 subsystems (`M4–M6, M8`) above unguided `NL2Repo` | **Local-First + Automated Audit** |
| **Tier 3 (Cross-Cutting / Perceptual)** | `5.9–7.8` | `Qwen3.6` proxy: `SWE-bench Pro` (`49.5%`) | Local worker completes core implementation (`M7, M9–M11`), but high $C_{\text{verif}}$ / coupling increases defect rate (`A1–A2`) | **Hybrid: Local Worker + Cloud/Human QA** |
| **Tier 4 (Open-Ended / Frontier)** | `7.9–10.0` | `Terminal-Bench 4.1` (`21.2%`, indep. Artificial Analysis) | Low local reliability on ambiguous greenfield architecture, multi-repo ops, or unguided CLI troubleshooting | **Frontier Cloud + Human Architect** |

### 4.6 Threats to Validity
- **Construct Validity:** Equal-weight $D_m$ is a first-order summary; reporting the raw 4-vector prevents masking perceptual ($C_{\text{verif}}$) vs. structural ($C_{\text{couple}}$) bottlenecks. Post-`M12` `lizard` CC and dependency scripts will replace expected values in Table 4.5B with exact measured scores.
- **Internal Validity:** Phase 1 vs. Phase 2 bundles 6 simultaneous stack changes; `M4–M5` also benefited from established `game_types.h` conventions. The 553-line pre-authored spec (`PLAN.md` + `GAME_DESIGN_BIBLE.md`) removes architectural ambiguity, measuring *spec-to-code implementation* rather than *autonomous software design*.
- **External Validity:** *Final Fantasy I* (NES) mechanics are well-documented in public pretraining corpora—a high-prior domain compared to proprietary enterprise codebases. Results from one single-threaded, zero-external-dependency C99 repo do not automatically generalize to distributed multi-repo production stacks.
- **Conclusion Validity:** Using the same cloud orchestrator (`Antigravity`) as post-`M12` auditor poses an independence risk, mitigated by requiring deterministic compiler/coverage/ASan/mutation scripts and human playtest verification rather than subjective sign-off.

---

## 5. Frontier Parity & Empirical Time-Lag Analysis

### 5.1 Verified Capability Benchmarks (`Qwen4-35B-A3B` Dec 2026)

| Benchmark | `Qwen4-35B-A3B` Score | Source & Precision Caveat |
|---|---|---|
| **DeepSWE v1.1** (agentic repo engineering) | **61.8%** | Vendor-reported (`Qwen` Dec 2026); outscores larger `Qwen3.8-Flash-Next` (`58.7%`) |
| **NL2Repo-Bench** (greenfield spec → repo) | **51.7%** | Vendor-reported (`Qwen` Dec 2026); outscores `Qwen3.8-Flash-Next` (`48.1%`) |
| **LiveCodeBench v6** (algorithmic code) | **72.0%–78.5%** | Community 4-bit Apple Silicon (`72.0%`) → NVFP4 (`78.5%`); **not measured on 3.25-bit `SC117` abliterated `IQ3_XXS`** |
| **Terminal-Bench 4.1** (hard autonomous CLI) | **21.2%** | **Independent** (Artificial Analysis, `xhigh`); highlights the harder v4.x agentic frontier |

*(Note: The ~49.5% SWE-bench Pro figure circulating in community discussions belongs to predecessor `Qwen3.6-35B-A3B`, not `Qwen4-35B-A3B`.)*

### 5.2 Empirical Frontier-to-Local Lag (Epoch AI, Stanford HAI & Artificial Analysis)
Independent 2025–2026 tracking quantifies the exact compression hierarchy [16,17,18]:
- **Unconstrained Open-Weight vs. Closed Frontier:** Compressed from `5–22 months` (2023–2024) to **`~3–4 months`** on Epoch AI's ECI (`2–4 months` on Artificial Analysis). However, **Stanford HAI's 2026 AI Index** notes the top closed-vs-open Chatbot Arena gap *reopened* modestly from `0.5%` (Aug 2024) / `1.7%` (Feb 2025) to **`3.3%`** (Mar 2026) as proprietary labs scaled RL and test-time compute.
- **High-End Consumer Desktop GPU (`24–32 GiB`, RTX 4090/5090):** Trails closed frontier by **`~9 months`** on average (`6–12 month` band, Epoch AI), tracking the same slope via sparse MoE, quantization, and distillation.
- **Five-Year-Old `6 GiB` Laptop GPU (This Study):** Historically lagged **24+ months** behind the VRAM wall. With `Strata + DFlash2 + GSQ-RCO + NVMe PLE`, our 2021 laptop narrows that gap to **`~12–16 months`** behind late-2026 cloud flagships **specifically on heavily specified, single-repo Tier 1–2 implementation**—while still trailing significantly on open-ended Tier 4 agency (`Terminal-Bench 4.1: 21.2%`).

---

## 6. Energy & Cost Economics: Apples-to-Apples Cloud Baselines & True Hybrid TCO

### 6.1 Exact `1,150`-Turn Token-for-Token Cost Comparison (`docs/extract_telemetry.py`)
Using our complete homogeneous `DFlash2` trace (**`44,483,862` prompt tokens**: `41,323,651` cached [`92.90%`] + `3,163,745` newly prefilled; **`1,472,459` generated tokens**; **`399.3 min` (`6.66 hr`)** active compute across `M3–M12`), we compare **modeled local electricity** against both **same-model Cloud `Qwen4-35B-A3B`** and **frontier proprietary APIs**.

*Measurement & Tariff Transparency:* Active wall power was **modeled, not measured with a Kill-A-Watt meter**; we therefore report a realistic sensitivity band from **`145 W` (conservative active)** to **`180 W` (accounting for ~106 W GPU + AVX-512 CPU + RAM/NVMe + ~88% AC-DC brick efficiency)**, paired with Spanish electricity from **€0.18/kWh (off-peak/valley)** to **€0.251/kWh (Eurostat H1 2026 all-in Spain household avg)** at `1 EUR = $1.083` (Dec 2026 ECB). Anthropic rows include the mandatory **`1.25×` 5-min cache-write surcharge** on newly appended prompt tokens.

| Inference Stack / API (Exact Same `1,150`-Turn Full-Build Volume) | Exact Cost (USD) | Ratio vs. Local Elec (`$0.188–$0.326`) | Notes & Caveats |
|---|---:|---:|---|
| **Local `6 GiB` Laptop — Off-Peak (`145 W @ €0.18/kWh`, `964.9 Wh`)** | **$0.188** *(€0.174)* | **1.0× (Low Bound)** | Active compute only; excludes idle/compile draw & CAPEX |
| **Local `6 GiB` Laptop — Realistic (`180 W @ €0.251/kWh`, `1,197.8 Wh`)** | **$0.326** *(€0.301)* | **1.0× (High Bound)** | Eurostat H1 2026 all-in Spain rate + AC brick loss |
| **Cloud `Qwen4-35B-A3B` (OpenRouter / DashScope: `$0.06 / $0.003 / $0.36`)** | **$0.84** | **2.6× – 4.5×** | **True apples-to-apples same-model cloud baseline (full precision!)** |
| **Google Gemini 3.8 Flash** (`$0.75 / $0.075 / $3.75`) | **$10.99** | 33.8× – 58.4× | *Intro promo rate; doubles to `$1.50/$7.50` Jan 1, 2027* |
| **OpenAI GPT-5** (`$1.25 / $0.125 / $10.00`) | **$23.84** | 73.2× – 126.8× | Automatic prefix caching |
| **Anthropic Claude Sonnet 5.5** (`$2.00 / $0.10 / $10.00`, `1.25×` write) | **$26.77** | 82.2× – 142.3× | Includes `1.25×` 5-min cache-write surcharge |
| **Anthropic Claude Sonnet 4.6** (`$3.00 / $0.30 / $15.00`, `1.25×` write) | **$46.35** | 142.3× – 246.4× | Includes `1.25×` 5-min cache-write surcharge |
| **Anthropic Claude Opus 4.6/4.8** (`$5.00 / $0.50 / $25.00`, `1.25×` write) | **$77.25** | 237.2× – 410.7× | Includes `1.25×` 5-min cache-write surcharge |

### 6.2 Four Critical Economic Realities (Why Raw OPEX Ratios Alone Mislead)
1. **Same-Model Cloud Is Only `2.6×–4.5×` More Expensive (`$0.84`), Not `100×`:** Comparing a 3.25-bit local `Qwen4-35B-A3B` exclusively against Claude Opus (`$77.25`) conflates **model tier** with **deployment locality**. Full-precision **Cloud `Qwen4-35B-A3B`** runs the exact same 46M-token full-game trace for **`$0.84`** with zero setup or VRAM constraints—meaning buying a dedicated `$1,200` GPU *purely for OPEX arbitrage* against Cloud Qwen4 would take **>10 years** to pay back! Local hardware is economically compelling primarily on **sunk-cost existing developer laptops ($\text{CAPEX}_\Delta = 0$)** or when **privacy/offline sovereignty** is mandatory.
2. **True End-to-End Hybrid TCO Includes the Cloud Orchestrator:** Our `Frontier-Architect / Local-Worker` workflow spent frontier cloud tokens (`Antigravity`) authoring `PLAN.md`, `GAME_DESIGN_BIBLE.md`, debugging `M0–M3`, and executing the post-`M12` adversarial audit (an estimated **$5–$20** in cloud orchestrator spend—**15×–100× larger** than the `$0.19–$0.33` local electricity bill). Total hybrid project cost is therefore `~$5–$20 + ~$0.25 local electricity` (still 3×–10× cheaper than running the entire 46M-token build end-to-end on Opus/Sonnet, while keeping the bulk code grind 100% offline).
3. **Quality-Adjusted Rework Elasticity & Audit Debt:** Our Section 4.4 audit makes rework elasticity concrete: a frontier flagship (`Sonnet 5.5` / `Opus 4.8`) might finish `M0–M12` in fewer turns *and* avoid several of the 17 spec-fidelity bugs uncovered by our blind oracle—whereas turning `ff1_reimagine` from a playable prototype into a bug-free release still requires a targeted bug-fix pass guided by `docs/AUDIT_REPORT.md`.
4. **Modeled Energy Context:** Our modeled blended active energy across all `1,150` turns is **`2.36–2.93 J/output-tok`** (`2.05–2.54 J/tok` decode-only at `145–180 W`)—numerically similar to batched datacenter frontier queries (`1.1–3.1 J/tok`, Epoch AI / Jegham et al. [20]), though **not directly equivalent** because Google's `0.24 Wh/prompt` [19] includes full datacenter PUE and idle capacity for much larger active models while our figure models active laptop draw only for a 3B-active 3.25-bit quant. Validating true dynamic energy scaling against *The Token-Energy Law* [14] requires synchronized NVML + RAPL + wall-wattmeter logging (future work).

---

## 7. Trajectory & Predictions for Local AI (2027–2029)

Evaluating our empirical results alongside **Epoch AI's finding that cloud inference prices for fixed capability fall ~13×/year (~47%/quarter)** [16] points to a sharper, less hyped 2027–2029 forecast:

1. **Decoupled Memory Becomes Standard (Compute in VRAM, Knowledge on NVMe/RAM):**  
   `Qwen4-35B-A3B`'s split between a 3B-active MoE backbone and a 20.5B NVMe-streamable PLE table demonstrates that world knowledge no longer needs to live in scarce GDDR/HBM. Expect 2027–2028 local models to pair `100B+` storage-resident knowledge tables with `<4–6 GiB` active VRAM footprints.
2. **Co-Designed Software Stacks Multiply Aging Hardware:**  
   2.5–3.25 bit non-uniform quantization (`GSQ-RCO` [4,5]), 3-bit rotated KV caches (`TurboQuant` [9]), and compact block-diffusion drafters (`DFlash2` [3]) already push `6 GiB` 2021 GPUs to `70–89 tok/s`. Integrating `TurboQuant`-class 3-bit KV compression into `Strata` could eliminate the remaining `8–11%` RAM KV overflow at 64K entirely.
3. **Pocket Looped Models Show Promise—With Honest Caveats:**  
   Looped micro-architectures like `Nanbeige4.3-3B` (`3.46 GiB` at `Q6_K`, fitting 100% inside `6 GiB` VRAM) report eye-catching *vendor* scores (`67.85%` SWE-bench Pro, `68.57%` on the saturated `Terminal-Bench 2.1` split), yet independent **Artificial Analysis** currently scores it only **`15`** on the Intelligence Index while emitting **`~121K` output tokens/task** (nearly 2× category median)—highlighting that looped depth trades VRAM for compute/verbosity and still needs independent verification and strict reasoning budgets before replacing 35B MoEs.
4. **Why Local AI Wins in 2027–2029 (Hint: Not 100× OPEX Arbitrage):**  
   Because cloud pricing for 2025-era coding intelligence is already `$0.84` per 46M tokens (Cloud Qwen4) and falling **13×/year** [16], raw token cost will soon approach zero in the cloud too. The **durable 2027–2029 moat for local coding agents** is therefore:
   - **Air-gapped privacy & IP sovereignty** (regulated enterprises, confidential codebases, zero third-party telemetry),
   - **100% offline availability & zero rate limits** (flights, trains, uncapped overnight agent loops on sunk-cost laptops), and
   - **Hybrid Frontier-Architect / Local-Worker workflows** (using frontier cloud models for ambiguous Tier 4 architecture, pre-authored blind oracle tests, and adversarial auditing, while running routine Tier 1–2 implementation locally by default).

---

## 8. Limitations, Reproducibility & Transparency

### Honest Limitations
- **KV Cache Overflow Begins Below 35K:** With `6,144 MiB` VRAM and `--kv-resident 8192`, `KV OVERFLOW` triggers well below 35K (`94%+` of `16–32K` turns), streaming `1.0–3.4 GiB/turn` (`2.74 TiB` / `2,802 GiB` total) from DDR4 over PCIe 4.0 (mitigated by 30/40 DeltaNet linear-attention layers, keeping true per-request VRAM hits at `89.6–94.6%`).
- **2 MiB Large Page Fragmentation on Windows:** `VirtualAlloc(MEM_LARGE_PAGES)` succeeds after a fresh boot (`74.84 tok/s`, Boot 3), but falls back to 4 KiB pages (`error 1450`, `73.44 tok/s`, Boot 4) after RAM fragmentation—a measured `-1.9%` penalty in live coding.
- **Unmeasured Dynamic Wall Power & `N=1` Ablation Probes:** Wall wattage (`145–180 W`) is modeled rather than meter-logged, and Section 3.1 probes are `N=1` single trials without perplexity parity checks against BF16.
- **Harness Discipline & Independent Oracles Are Mandatory:** Without `MEMORY.md`, chunked writes, and `"reasoning_budget_tokens": 2048` (which intervened on `18.0%` of Boot 5 turns), a 3.25-bit local model stalls frequently on complex C edits—and as Section 4.4 proved, **100% green self-written tests (`1,238/1,238`) still leave deep semantic and UX bugs** without an independent blind spec oracle and file-complexity caps.

### Reproducibility
- **Exact Engine & Config (`qwen4-sc117.json`):** `Strata` (`app 0.2.29` / `terminal 0.1.78` / `q4_lite 0.1.77-windows-x86_64-cuda-cuda13`), `DFlash2 selq4` (`--spec 4 --draft-conf 0.70 --draft-tap block-input --draft-fallback none`), `--ple-io mmap`, `--kv int8`, `--kv-resident 8192`, `--max-context 65536`, `--prefill 4096`, `--vram-reserve-mib 448`, `--ram-keep-gib 5`, `--host-core last`, `ADAPT_FETCH` auto-enabled (`<=16 GiB`), `"effort": "low"`, `"reasoning_budget_tokens": 2048`, `"reasoning_loop_recovery": true`.
- **Windows 11 Host Setup:** `SeLockMemoryPrivilege` enabled, AC PCIe ASPM disabled, desktop/IDE apps routed to Intel UHD iGPU via `UserGpuPreferences`.
- **Auditable Repo Artifacts:** [`docs/extract_telemetry.py`](docs/extract_telemetry.py) (reproduces all Section 3.4 & 6.1 tables from raw Strata logs), [`docs/build_progress_log.csv`](docs/build_progress_log.csv) (build velocity timeline), [`docs/run_mutation_audit.py`](docs/run_mutation_audit.py) (30-mutant semantic fault-injection harness), [`docs/test_audit_oracle.c`](docs/test_audit_oracle.c) (20-check independent blind spec oracle), and [`docs/AUDIT_REPORT.md`](docs/AUDIT_REPORT.md) (complete read-only `file:line` audit).

### Acknowledgments & Transparency Note
All benchmarks, engine logs, and autonomous game builds were executed locally on the author's RTX 3060 Laptop. This study explicitly documents a transparent **two-tier AI methodology**: the **Frontier Cloud Orchestrator (`Antigravity`)** assisted the author with specification (`PLAN.md`, `GAME_DESIGN_BIBLE.md`), Phase 1 inference optimization & debugging (`M0–M3`), read-only telemetry analysis, peer-reviewed report drafting, and the read-only post-`M12` adversarial audit—while making **zero edits** to the game's source code during or after the autonomous `M4–M12` build, which remains 100% byte-identical to the offline output of **`Qwen4-35B-A3B` (`OpenCode` + `Strata`)**. Special thanks to the open-source communities behind **Strata**, **Qwen**, **ISTA-DASLab (`GSQ-RCO`)**, **RadixArk (`DFlash2`)**, **Unsloth**, **OpenCode**, **RTK**, and **Raylib**.

---

## 9. Conclusion

This study set out to test whether a five-year-old consumer laptop with **`6,144 MiB` of VRAM** can run a frontier-class Mixture-of-Experts coding agent (`Qwen4-35B-A3B` + `20.5B` PLE) **100% offline** to build a nontrivial, multi-file C99 systems codebase from a 553-line specification. Our results establish two tightly linked conclusions—one a systems milestone, the other a cautionary software-engineering law.

First, **the local VRAM wall is no longer an absolute barrier to high-throughput agentic coding.** By co-optimizing the full inference stack—replacing CPU-bound `llama.cpp` offloading with `Strata 0.2.29`'s tiered GPU/RAM/NVMe engine, pairing it with `399 MiB` `DFlash2 selq4` block-diffusion drafting, offloading the Windows desktop to the Intel iGPU, disabling PCIe ASPM, and bounding server-side thinking (`reasoning_budget_tokens: 2048`)—we lifted controlled decode from `32.0 → 74.8–89.3 tok/s` (`70.85 tok/s` weighted across `1,150` live turns) and cold prefill by **11×–14×** (`90 → 1,015–1,264 tok/s`). Sustained across `44.48M` prompt tokens (`92.90%` prefix reuse), `1.47M` generated tokens, and `2.74 TiB` (`2,802 GiB`) of PCIe KV streaming, this hardware completed **9 consecutive zero-touch milestones (`M4–M12`) in 5h 14m wall time** for **`€0.174–€0.301`** in modeled active electricity, matching `8–12 GiB` desktop benchmarks on `6 GiB` mobile silicon.

Second, **passing 100% of self-written test assertions does not imply specification-faithful software—a failure mode we term *The Self-Verification Illusion*.** Our independent read-only post-`M12` audit demonstrated that a single-pass 3.25-bit offline worker can satisfy `-Wall -Wextra -Werror` (`14/14` `src/*.c`), trap-UBSan (`1,238/1,238` assertions), and `81.56%` core `gcov` coverage while still leaving `36.7%` of semantic mutants alive (`19/30` killed) and failing **`17/20` (`85%`)** targeted adversarial `GAME_DESIGN_BIBLE.md` conformance probes—most starkly in unverified spatial geometry (`M4`, Grade `A0`) and a `2,364`-line UI God-file (`M11`, `update_battle` CC = `99`). Yet the agent's own successes point directly to the remedy: whenever a subsystem was cleanly encapsulated behind deterministic invariants (`M7` quest DAG, `M8` CRC32 saves, `M10` chiptune DSP), it reached **`100%` `gcov`** and **`A2`** quality even late in a 64K-token session.

Taken together with Epoch AI's 13×/year cloud price decline (where full-precision Cloud `Qwen4-35B-A3B` already costs just `$0.84` for this entire 46M-token build), the durable future of local coding agents lies neither in chasing 100× OPEX arbitrage nor in trusting unreviewed first-pass autonomy, but in **privacy-preserving, zero-rate-limit *Frontier-Architect / Local-Worker* workflows** governed by pre-authored independent spec oracles, mutation-score floors, and strict cyclomatic-complexity budgets.

---

## 10. References

1. **Strata** — Memory-Hierarchy-Native MoE Inference Engine, `https://stratallm.org` / `https://github.com/Niko1221/Strata` (2026).
2. Li et al., *"EAGLE-3: Scaling up Inference Acceleration of Large Language Models via Training-Time Test"*, NeurIPS 2025 (`arXiv:2503.01840`).
3. Chen, Liang, Liu (UCSD / Z Lab), *"DFlash: Block Diffusion for Flash Speculative Decoding"*, ICML 2026 (`arXiv:2602.06036`); and Inco AI / RadixArk `DFlash2` (2026).
4. Dadgarnia et al. (ISTA-DASLab), *"GSQ: Highly-Accurate Low-Precision Scalar Quantization for LLMs via Gumbel-Softmax Sampling"* (`arXiv:2604.18556`).
5. Helcig & Alistarh (ISTA-DASLab), *"Model Compression with Exact Budget Constraints via Riemannian Manifolds"* (`arXiv:2605.00649`).
6. Chen et al. (Tsinghua MADSys Lab), *"KTransformers: Unleashing the Full Potential of CPU/GPU Hybrid Inference for MoE Models"*, SOSP 2025 (`doi:10.1145/3731569.3764843`).
7. Song et al. (SJTU), *"PowerInfer: Fast Large Language Model Serving with a Consumer-Grade GPU"*, SOSP 2024 (`arXiv:2312.12456`); and Xue et al. (SJTU), *"PowerInfer-2: Fast Large Language Model Inference on a Smartphone"* (`arXiv:2406.06282`).
8. Kamahori et al., *"Fiddler: CPU-GPU Orchestration for Fast Inference of Mixture-of-Experts Models"*, ICLR 2025 (`arXiv:2402.07033`).
9. Zandieh, Daliri, Hadian, Mirrokni (Google Research), *"TurboQuant: Online Vector Quantization with Near-Optimal Distortion Rate"*, ICLR 2026 (`arXiv:2504.19874`).
10. Cuadron et al. (ETH Zurich / UC Berkeley), *"The Danger of Overthinking: Examining the Reasoning-Action Dilemma in Agentic Tasks"* (`arXiv:2502.08235`).
11. Caldarella et al., *"Thinking Past the Answer: Evaluating Harmful Overthinking in Large Reasoning Models"* (`arXiv:2606.02835`).
12. Chen et al., *"CompAct-Bench: A Benchmark for Working-Context Compaction in Long-Horizon Agent Tasks"* (`arXiv:2611.25673`).
13. Nguyen, Cho, Chen, Dettmers, *"CliffCompaction: Cost-Efficient Compaction for Long-Horizon Coding Agents"* (`arXiv:2609.26779`).
14. Niu et al., *"TokenPowerBench"* (`arXiv:2512.03024`) & *"The Token-Energy Law of LLM Decode"* (`arXiv:2610.28576`).
15. *"Silicon Showdown: Performance, Efficiency, and Ecosystem Barriers in Consumer-Grade LLM Inference"* (`arXiv:2605.00519`, May 2026).
16. **Epoch AI**, *Epoch Capabilities Index (ECI), Consumer-Hardware Frontier Lag & LLM Inference Price Trends*, `https://epoch.ai` (2025–2026).
17. **Stanford HAI**, *AI Index Report 2025 & 2026*, `https://hai.stanford.edu/ai-index`.
18. **Artificial Analysis**, *Intelligence Index & Terminal-Bench 4.1 Independent Evaluations*, `https://artificialanalysis.ai` (2025–2026).
19. Elsworth et al. (Google), *"Measuring the Environmental Impact of Delivering AI at Google Scale"* (`arXiv:2508.15734`, Aug 2025).
20. Jegham et al., *"How Hungry is AI? Benchmarking Energy, Water, and Carbon Footprint of LLM Inference"* (`arXiv:2505.09598`, 2025).
21. Wilhelm, Wittkopp & Kao (TU Berlin), *"Beyond Test-Time Compute Strategies: Advocating Energy-per-Token in LLM Inference"*, EuroMLSys (`arXiv:2603.20224`, 2026).
22. Mohammadi et al., *"The Working Set of a Coding Agent: Coherence Debt in Repository-Scale Tasks"* (`arXiv:2608.16630`).
