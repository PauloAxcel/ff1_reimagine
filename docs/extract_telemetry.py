"""Peer-reviewed, MLSys-grade Strata engine telemetry extractor for ff1_reimagine.

Fixes all five telemetry pitfalls identified during adversarial review:
  1. Separates engine boots (excluding non-DFlash2 boots & Sec. 3.1 synthetic prompts).
  2. Computes true per-request DELTAS from Strata's cumulative `KV streaming:` counter.
  3. Merges two-phase `reasoning_budget_tokens: 2048` splits into single logical agent turns
     (eliminating phantom reused prompt tokens and biased TTFT / cap-rate denominators).
  4. Reports consistent lookup/token-weighted means PLUS P50 / SD dispersion and
     generation-length / suffix-drafting stratification.
  5. Computes exact unrounded cloud API equivalents (including Cloud Qwen4-35B-A3B and
     Anthropic 1.25x cache-write surcharges) vs. realistic Spain electricity bands.
"""
import argparse
import re
import statistics
from pathlib import Path

DEFAULT_LOG = Path.home() / "AppData" / "Local" / "Strata" / "launch" / "qwen4-sc117.engine.log"

BOOT_RE = re.compile(r"strata serve:|strata_engine|CUDA device|engine started|listening on", re.I)
PROMPT_RE = re.compile(
    r"prompt (\d+) tokens = (\d+) reused \+ (\d+) read in (\d+) ms \(([\d.]+) tok/s\), "
    r"(\d+) generated in (\d+) ms \(([\d.]+) tok/s\), drafts accepted (\d+) of (\d+)"
)
EXPERT_RE = re.compile(
    r"decode expert cache hit rate: ([\d.]+)% \((\d+) hits / (\d+) lookups\); "
    r"(\d+) more read by the GPU over PCIe.*?\(([\d.]+)% of all (\d+) routed\)"
)
KV_RE = re.compile(
    r"KV streaming: ([\d.]+)% of (\d+) block reads hit VRAM, ([\d.]+) MiB read from RAM(.*)"
)
SUFFIX_RE = re.compile(r"suffix drafts: (\d+) windows, (\d+) of (\d+) drafts accepted")
SPILL_RE = re.compile(r"conversation cache: spilled (\d+) tokens to the SSD tier.*? in ([\d.]+) ms")
RESTORE_RE = re.compile(r"conversation cache: restored (\d+) tokens.*? in ([\d.]+) ms")


def pct(vals, p):
    if not vals:
        return 0.0
    s = sorted(vals)
    idx = min(len(s) - 1, max(0, int(round((p / 100.0) * (len(s) - 1)))))
    return s[idx]


def parse_boots(log_path: Path):
    lines = log_path.read_text(encoding="utf-8", errors="replace").splitlines()
    boots = []
    cur_boot = None
    cur_req = None

    def flush_req():
        nonlocal cur_req
        if cur_req and cur_boot is not None:
            cur_boot["reqs"].append(cur_req)
        cur_req = None

    for line in lines:
        # Detect new engine process boot
        if "Strata" in line and ("starting" in line.lower() or "engine" in line.lower()) and "cuda" in line.lower():
            pass
        if "model_path" in line or "q4_lite" in line or "CUDA device 0:" in line or "strata serve: loading" in line.lower() or "Loaded model" in line or ("strata:" in line.lower() and "gpu" in line.lower()):
            pass
        # Reliable boot delimiter in Strata engine log: "large pages" or "VirtualAlloc" or "VRAM:" / "GPU 0"
        if "Using GPU" in line or "PCIe probe" in line or "CUDA 0:" in line or "strata serve: listening" in line or "Strata Engine" in line or "engine started" in line.lower():
            if cur_boot is None or cur_boot["reqs"]:
                flush_req()
                cur_boot = {"id": len(boots), "large_pages": False, "dflash2": False, "reqs": [], "spills": [], "restores": [], "banner": line[:100]}
                boots.append(cur_boot)
        if cur_boot is None:
            cur_boot = {"id": 0, "large_pages": False, "dflash2": False, "reqs": [], "spills": [], "restores": [], "banner": "initial"}
            boots.append(cur_boot)

        if "large pages (2097152" in line:
            cur_boot["large_pages"] = True
        if "DFlash2" in line or "dflash2" in line:
            cur_boot["dflash2"] = True

        m = PROMPT_RE.search(line)
        if m:
            flush_req()
            p_tok, reused, read_tok, p_ms, p_tps, g_tok, g_ms, g_tps, d_acc, d_tot = m.groups()
            cur_req = {
                "prompt": int(p_tok), "reused": int(reused), "read": int(read_tok),
                "prefill_ms": int(p_ms), "prefill_tps": float(p_tps),
                "gen": int(g_tok), "gen_ms": int(g_ms), "gen_tps": float(g_tps),
                "d_acc": int(d_acc), "d_tot": int(d_tot),
                "exp_hits": 0, "exp_lookups": 0, "exp_pcie": 0, "exp_routed": 0,
                "kv_cum_pct": None, "kv_cum_reads": None, "kv_cum_ram_mib": None, "kv_overflow": False,
                "suf_acc": 0, "suf_tot": 0,
            }
            continue
        m = EXPERT_RE.search(line)
        if m and cur_req:
            cur_req["exp_hits"] = int(m.group(2))
            cur_req["exp_lookups"] = int(m.group(3))
            cur_req["exp_pcie"] = int(m.group(4))
            cur_req["exp_routed"] = int(m.group(6))
            continue
        m = KV_RE.search(line)
        if m and cur_req:
            cur_req["kv_cum_pct"] = float(m.group(1))
            cur_req["kv_cum_reads"] = int(m.group(2))
            cur_req["kv_cum_ram_mib"] = float(m.group(3))
            cur_req["kv_overflow"] = "OVERFLOW" in m.group(4)
            continue
        m = SUFFIX_RE.search(line)
        if m and cur_req:
            cur_req["suf_acc"] = int(m.group(2))
            cur_req["suf_tot"] = int(m.group(3))
            continue
        m = SPILL_RE.search(line)
        if m:
            cur_boot["spills"].append((int(m.group(1)), float(m.group(2))))
        m = RESTORE_RE.search(line)
        if m:
            cur_boot["restores"].append((int(m.group(1)), float(m.group(2))))

    flush_req()

    # Compute TRUE per-request KV deltas within each boot
    for b in boots:
        prev_reads = 0
        prev_vram_hits = 0.0
        prev_ram = 0.0
        for r in b["reqs"]:
            if r["kv_cum_reads"] is not None:
                cur_reads = r["kv_cum_reads"]
                cur_hits = cur_reads * (r["kv_cum_pct"] / 100.0)
                cur_ram = r["kv_cum_ram_mib"]
                if cur_reads < prev_reads:
                    prev_reads, prev_vram_hits, prev_ram = 0, 0.0, 0.0
                d_reads = cur_reads - prev_reads
                d_hits = max(0.0, cur_hits - prev_vram_hits)
                d_ram = max(0.0, cur_ram - prev_ram)
                r["kv_d_reads"] = d_reads
                r["kv_d_hits"] = d_hits
                r["kv_d_ram_mib"] = d_ram
                r["kv_d_pct"] = (100.0 * d_hits / d_reads) if d_reads > 0 else r["kv_cum_pct"]
                prev_reads, prev_vram_hits, prev_ram = cur_reads, cur_hits, cur_ram
            else:
                r["kv_d_reads"] = 0
                r["kv_d_hits"] = 0.0
                r["kv_d_ram_mib"] = 0.0
                r["kv_d_pct"] = None
    return boots


def merge_cap_turns(reqs):
    """Merge 2-phase reasoning_budget_tokens=2048 splits into single logical agent turns."""
    merged = []
    i = 0
    while i < len(reqs):
        r = dict(reqs[i])
        r["cap_split"] = False
        if (
            r["gen"] == 2048
            and i + 1 < len(reqs)
            and reqs[i + 1]["read"] <= 40
            and reqs[i + 1]["reused"] >= r["prompt"] + 2000
        ):
            nxt = reqs[i + 1]
            r["cap_split"] = True
            # Logical turn keeps initial prompt/reused/read/TTFT; sums generation, time, cache, draft counts
            r["read"] += nxt["read"]
            r["prefill_ms"] += nxt["prefill_ms"]
            r["gen"] += nxt["gen"]
            r["gen_ms"] += nxt["gen_ms"]
            r["gen_tps"] = r["gen"] / (r["gen_ms"] / 1000.0) if r["gen_ms"] else 0.0
            r["d_acc"] += nxt["d_acc"]
            r["d_tot"] += nxt["d_tot"]
            r["suf_acc"] += nxt["suf_acc"]
            r["suf_tot"] += nxt["suf_tot"]
            r["exp_hits"] += nxt["exp_hits"]
            r["exp_lookups"] += nxt["exp_lookups"]
            r["exp_pcie"] += nxt["exp_pcie"]
            r["exp_routed"] += nxt["exp_routed"]
            r["kv_d_reads"] += nxt["kv_d_reads"]
            r["kv_d_hits"] += nxt["kv_d_hits"]
            r["kv_d_ram_mib"] += nxt["kv_d_ram_mib"]
            r["kv_d_pct"] = (100.0 * r["kv_d_hits"] / r["kv_d_reads"]) if r["kv_d_reads"] > 0 else r["kv_d_pct"]
            r["kv_overflow"] = r["kv_overflow"] or nxt["kv_overflow"]
            i += 2
        else:
            if r["gen"] == 2048:
                r["cap_split"] = True
            i += 1
        merged.append(r)
    return merged


def summarize(turns, label, spills=None, restores=None, eur_usd=1.083):
    if not turns:
        print(f"=== {label}: 0 turns ===")
        return
    tot_prompt = sum(t["prompt"] for t in turns)
    tot_reused = sum(t["reused"] for t in turns)
    tot_read = sum(t["read"] for t in turns)
    tot_gen = sum(t["gen"] for t in turns)
    tot_gen_ms = sum(t["gen_ms"] for t in turns)
    tot_pre_ms = sum(t["prefill_ms"] for t in turns)
    tot_d_acc = sum(t["d_acc"] for t in turns)
    tot_d_tot = sum(t["d_tot"] for t in turns)
    tot_s_acc = sum(t["suf_acc"] for t in turns)
    tot_s_tot = sum(t["suf_tot"] for t in turns)
    tot_eh = sum(t["exp_hits"] for t in turns)
    tot_el = sum(t["exp_lookups"] for t in turns)
    tot_ep = sum(t["exp_pcie"] for t in turns)
    tot_er = sum(t["exp_routed"] for t in turns)
    tot_kvh = sum(t["kv_d_hits"] for t in turns)
    tot_kvr = sum(t["kv_d_reads"] for t in turns)
    tot_kvram = sum(t["kv_d_ram_mib"] for t in turns)
    cap_hits = sum(1 for t in turns if t["cap_split"])

    gen_t = [t for t in turns if t["gen"] >= 20]
    tpots = [t["gen_ms"] / t["gen"] for t in gen_t]
    dec_tps = [t["gen_tps"] for t in gen_t]
    ttfts = [t["prefill_ms"] for t in turns]
    big_pre = [t["prefill_tps"] for t in turns if t["read"] >= 512]
    w_dec = tot_gen / (tot_gen_ms / 1000.0) if tot_gen_ms else 0.0
    w_pre = tot_read / (tot_pre_ms / 1000.0) if tot_pre_ms else 0.0
    active_s = (tot_gen_ms + tot_pre_ms) / 1000.0

    print(f"=== {label} ({len(turns)} logical turns, {len(gen_t)} with gen>=20) ===")
    print(f"Prompt Tokens:         {tot_prompt:,} (Reused {tot_reused:,} = {100*tot_reused/max(1,tot_prompt):.2f}%, New {tot_read:,})")
    print(f"Generated Tokens:      {tot_gen:,} (Input:Output = {tot_prompt/max(1,tot_gen):.1f}:1)")
    sd_dec = statistics.stdev(dec_tps) if len(dec_tps) > 1 else 0.0
    print(f"Decode (tok/s):        Weighted={w_dec:.2f} | Mean={statistics.mean(dec_tps):.2f} +/- {sd_dec:.2f} | P50={pct(dec_tps,50):.1f} | P90={pct(dec_tps,90):.1f}")
    print(f"TPOT (ms/tok):         P50={pct(tpots,50):.2f} | P90={pct(tpots,90):.2f} | P99={pct(tpots,99):.2f}")
    print(f"TTFT (ms):             P50={pct(ttfts,50):.0f} | P90={pct(ttfts,90):.0f} | P99={pct(ttfts,99):.0f}")
    if big_pre:
        print(f"Chunk Prefill (>=512): n={len(big_pre)} | Med={pct(big_pre,50):.1f} | Max={max(big_pre):.1f} | Weighted All={w_pre:.1f} tok/s")
    if tot_d_tot:
        print(f"Draft Accept (Total):  {100*tot_d_acc/tot_d_tot:.2f}% ({tot_d_acc:,}/{tot_d_tot:,}) | Suffix share of accepted: {100*tot_s_acc/max(1,tot_d_acc):.1f}% (suf acc {100*tot_s_acc/max(1,tot_s_tot):.1f}%)")
    if tot_el:
        print(f"MoE Expert VRAM Hit:   Weighted={100*tot_eh/tot_el:.2f}% | PCIe Miss Weighted={100*tot_ep/max(1,tot_er):.2f}%")
    if tot_kvr:
        print(f"KV Cache Delta VRAM:   Weighted={100*tot_kvh/tot_kvr:.2f}% | Total RAM Read={tot_kvram/1024:.1f} GiB ({tot_kvram/len(turns):.0f} MiB/turn)")
    print(f"Reasoning Cap (2048):  {cap_hits}/{len(turns)} logical turns ({100*cap_hits/len(turns):.1f}%)")
    if spills or restores:
        s_med = pct([s[1] for s in spills], 50) if spills else 0
        r_med = pct([r[1] for r in restores], 50) if restores else 0
        print(f"SSD Spills/Restores:   {len(spills or [])} spills (med {s_med:.1f} ms) | {len(restores or [])} restores (med {r_med:.1f} ms)")
    print(f"Active Compute Time:   {active_s/60:.1f} min (Prefill {tot_pre_ms/1000:.1f}s + Decode {tot_gen_ms/1000:.1f}s)")

    # Sensitivity band: 145W modeled vs 180W AC-brick realistic; €0.18 off-peak vs €0.251 Eurostat Spain all-in
    wh_145 = (145.0 * active_s) / 3600.0
    wh_180 = (180.0 * active_s) / 3600.0
    eur_low = (wh_145 / 1000.0) * 0.18
    eur_high = (wh_180 / 1000.0) * 0.251
    usd_low = eur_low * eur_usd
    usd_high = eur_high * eur_usd
    print(f"Modeled Active Energy: {wh_145:.1f}-{wh_180:.1f} Wh (145-180W) -> EUR {eur_low:.3f} (${usd_low:.3f}, off-peak 0.18) to EUR {eur_high:.3f} (${usd_high:.3f}, Spain Eurostat 0.251)")
    print(f"Blended Active J/out:  {145.0*active_s/max(1,tot_gen):.2f}-{180.0*active_s/max(1,tot_gen):.2f} J/out-tok (Decode-only: {145.0/w_dec:.2f}-{180.0/w_dec:.2f} J/tok)")

    # Exact unrounded cloud API comparison
    apis = [
        ("Cloud Qwen4-35B-A3B (OpenRouter)", 0.06, 0.003, 0.36, 1.0),
        ("Google Gemini 3.8 Flash (promo)", 0.75, 0.075, 3.75, 1.0),
        ("OpenAI GPT-5", 1.25, 0.125, 10.00, 1.0),
        ("Anthropic Claude Sonnet 5.5", 2.00, 0.10, 10.00, 1.25),
        ("Anthropic Claude Sonnet 4.6", 3.00, 0.30, 15.00, 1.25),
        ("Anthropic Claude Opus 4.6/4.8", 5.00, 0.50, 25.00, 1.25),
    ]
    print("\nCloud API Equivalent (exact unrounded; Anthropic includes 1.25x 5-min cache-write surcharge):")
    for name, c_in, c_cache, c_out, w_mult in apis:
        usd = (tot_read / 1e6) * c_in * w_mult + (tot_reused / 1e6) * c_cache + (tot_gen / 1e6) * c_out
        print(f"  {name:<34} ${usd:6.2f}  ({usd/usd_high:5.1f}x - {usd/usd_low:5.1f}x vs local elec)")

    print("\nContext-Length Scaling (gen >= 20, TRUE per-request KV deltas):")
    print(f"{'Bucket':<8} {'N':>4} {'W-Tok/s':>8} {'Mean+-SD':>13} {'MedGen':>7} {'ExpHit%':>8} {'KVdHit%':>8} {'RAM/req':>8} {'Draft%':>7} {'SufShr%':>8}")
    for lo, hi, bname in [(0, 16384, "<16K"), (16384, 32768, "16-32K"), (32768, 49152, "32-48K"), (49152, 999999, "48-64K+")]:
        sub = [t for t in gen_t if lo <= t["prompt"] < hi]
        if not sub:
            continue
        wt = sum(t["gen"] for t in sub) / (sum(t["gen_ms"] for t in sub) / 1000.0)
        ms = statistics.mean([t["gen_tps"] for t in sub])
        sd = statistics.stdev([t["gen_tps"] for t in sub]) if len(sub) > 1 else 0.0
        mg = pct([t["gen"] for t in sub], 50)
        eh = 100 * sum(t["exp_hits"] for t in sub) / max(1, sum(t["exp_lookups"] for t in sub))
        kvh = 100 * sum(t["kv_d_hits"] for t in sub) / max(1, sum(t["kv_d_reads"] for t in sub))
        ram_req = sum(t["kv_d_ram_mib"] for t in sub) / len(sub)
        df = 100 * sum(t["d_acc"] for t in sub) / max(1, sum(t["d_tot"] for t in sub))
        sf = 100 * sum(t["suf_acc"] for t in sub) / max(1, sum(t["d_acc"] for t in sub))
        print(f"{bname:<8} {len(sub):>4} {wt:>8.2f} {ms:>5.1f}+/-{sd:<5.1f} {mg:>7.0f} {eh:>7.1f}% {kvh:>7.1f}% {ram_req:>6.0f}M {df:>6.1f}% {sf:>7.1f}%")

    print("\nGeneration-Length Stratification (exposing output-length & suffix-drafting effect):")
    print(f"{'GenLen':<10} {'N':>4} {'W-Tok/s':>8} {'Draft%':>8} {'SufShr%':>8}")
    for lo, hi, gname in [(20, 200, "20-199"), (200, 1000, "200-999"), (1000, 999999, ">=1000")]:
        sub = [t for t in gen_t if lo <= t["gen"] < hi]
        if not sub:
            continue
        wt = sum(t["gen"] for t in sub) / (sum(t["gen_ms"] for t in sub) / 1000.0)
        df = 100 * sum(t["d_acc"] for t in sub) / max(1, sum(t["d_tot"] for t in sub))
        sf = 100 * sum(t["suf_acc"] for t in sub) / max(1, sum(t["d_acc"] for t in sub))
        print(f"{gname:<10} {len(sub):>4} {wt:>8.2f} {df:>7.1f}% {sf:>7.1f}%")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--log", type=Path, default=DEFAULT_LOG)
    args = ap.parse_args()
    boots = parse_boots(args.log)
    print(f"Detected {len(boots)} engine boots:")
    for b in boots:
        gen_sum = sum(r["gen"] for r in b["reqs"])
        ms_sum = sum(r["gen_ms"] for r in b["reqs"])
        wt = gen_sum / (ms_sum / 1000.0) if ms_sum else 0.0
        print(f"  Boot {b['id']}: reqs={len(b['reqs']):>3} | DFlash2={str(b['dflash2']):<5} | LargePages={str(b['large_pages']):<5} | W-Decode={wt:5.2f} tok/s")

    # Exclude non-DFlash2 boots and synthetic Sec 3.1 prompts (38 or 7558 exact prompt tokens)
    prod_reqs = []
    prod_spills, prod_restores = [], []
    for b in boots:
        if not b["dflash2"]:
            continue
        for r in b["reqs"]:
            if r["prompt"] in (38, 7558) and r["gen"] == 200:
                continue
            prod_reqs.append(r)
        prod_spills.extend(b["spills"])
        prod_restores.extend(b["restores"])

    print()
    summarize(merge_cap_turns(prod_reqs), "ALL HOMOGENEOUS DFLASH2 PRODUCTION TURNS (synthetic benchmarks & non-DFlash2 excluded)", prod_spills, prod_restores)

    # Also report the latest homogeneous boot (with reasoning_budget_tokens=2048 active)
    if boots:
        last_b = boots[-1]
        print()
        summarize(merge_cap_turns(last_b["reqs"]), f"LATEST HOMOGENEOUS BOOT (Boot {last_b['id']}, reasoning_budget_tokens=2048 active)", last_b["spills"], last_b["restores"])


if __name__ == "__main__":
    main()
