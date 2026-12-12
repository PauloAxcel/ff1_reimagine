r"""30-Mutant Semantic Fault-Injection Audit for ff1_reimagine (READ-ONLY on repo).

Copies src/core_*.c into a temporary scratch workspace, injects 30 targeted
semantic faults (3 per core module), compiles & runs tests/test_main.c against
each mutant, and reports the exact Mutation Kill Score (%) per module.
"""
import shutil
import subprocess
import tempfile
from pathlib import Path

PROJ = Path(__file__).resolve().parent.parent
GCC = Path(r"C:\raylib\w64devkit\bin\gcc.exe")
WORK = Path(tempfile.gettempdir()) / "ff1_reimagine_mutants"

# (id, module, description, old_snippet, new_snippet)
MUTANTS = [
    # core_rng (2)
    ("M01", "core_rng.c", "RNG xorshift shift constant broken (13->12)", "x ^= x << 13;", "x ^= x << 12;"),
    ("M02", "core_rng.c", "rng_range off-by-one exclusive upper bound", "(uint32_t)(max_val - min_val) + 1u", "(uint32_t)(max_val - min_val)"),
    # core_data (3)
    ("M03", "core_data.c", "Fighter starting HP wrong (35->20)", "{ CLASS_FIGHTER, CLASS_KNIGHT, 35,", "{ CLASS_FIGHTER, CLASS_KNIGHT, 20,"),
    ("M04", "core_data.c", "FIRE spell power wrong (10->99)", "{ SPELL_FIRE, \"FIRE\", SCHOOL_BLACK, 1, P_L1, 10,", "{ SPELL_FIRE, \"FIRE\", SCHOOL_BLACK, 1, P_L1, 99,"),
    ("M05", "core_data.c", "Chaos HP halved (2000->1000)", "{ BOSS_CHAOS, \"Chaos\", 2000,", "{ BOSS_CHAOS, \"Chaos\", 1000,"),
    # core_party (4)
    ("M06", "core_party.c", "EXP curve L2-28 multiplier broken (39->20)", "return 39 * level * level;", "return 20 * level * level;"),
    ("M07", "core_party.c", "Unarmed Black Belt 2x hits disabled", "out->hits *= 2;", "out->hits *= 1;"),
    ("M08", "core_party.c", "party_use_item fails to decrement stock", "ps->consumables[idx]--;", "(void)0;"),
    ("M09", "core_party.c", "party_gain_exp gives full EXP to each hero (no split)", "int exp_each = total_exp / living;", "int exp_each = total_exp;"),
    # core_combat (4)
    ("M10", "core_combat.c", "FAST spell fails to double hit count", "if (status & STATUS_FAST) h *= 2;", "if (status & STATUS_FAST) h *= 1;"),
    ("M11", "core_combat.c", "Physical damage ignores target absorb", "int dmg = raw - tgt_abs;", "int dmg = raw;"),
    ("M12", "core_combat.c", "Magic weakness skips 1.5x bonus", "if (weak)    dmg = (dmg * 3) / 2;", "if (weak)    dmg = dmg;"),
    ("M13", "core_combat.c", "Bosses become runnable (unrunnable check bypassed)", "if (bs->unrunnable) return;", "if (false && bs->unrunnable) return;"),
    # core_world (3)
    ("M14", "core_world.c", "Ocean walkable on foot (vehicle gate broken)", "return veh == VEHICLE_SHIP || veh == VEHICLE_AIRSHIP;", "return true;"),
    ("M15", "core_world.c", "Mountains walkable without airship", "return veh == VEHICLE_AIRSHIP;", "return true;"),
    ("M16", "core_world.c", "Overworld poison step returns 0", "return dmg > 0 ? dmg : 1;", "return 0;"),
    # core_town (3)
    ("M17", "core_town.c", "Inn fails to deduct gil", "ps->gil -= price;", "ps->gil -= 0;"),
    ("M18", "core_town.c", "Clinic fails to revive STATUS_DEAD", "h->status &= ~STATUS_DEAD;", "/* mutant: keep dead */"),
    ("M19", "core_town.c", "Shop sell pays full price instead of half", "ps->gil += price / 2;", "ps->gil += price;"),
    # core_dungeon (3)
    ("M20", "core_dungeon.c", "Locked door allows walking straight through", "if (t == DT_LOCKED_DOOR) {\n        snprintf", "if (false && t == DT_LOCKED_DOOR) {\n        snprintf"),
    ("M21", "core_dungeon.c", "Chest pickup fails to grant key quest flag", "if (kf != 0) ps->quest_flags |= kf;", "/* mutant: no flag */"),
    ("M22", "core_dungeon.c", "WARP spell fails to ascend floor", "ds->floor--;", "/* mutant: stuck floor */"),
    # core_quest (3)
    ("M23", "core_quest.c", "quest_complete_step ignores required prerequisites", "if ((st->requires & ~ps->quest_flags) != 0) return false;", "if (false && (st->requires & ~ps->quest_flags) != 0) return false;"),
    ("M24", "core_quest.c", "quest_complete_step fails to set grants", "ps->quest_flags |= st->grants;", "/* mutant: no grant */"),
    ("M25", "core_quest.c", "Step 27 Chaos omits ORB_WIND requirement", "QFLAG_ORB_WIND | QFLAG_HAS_LUTE,", "QFLAG_HAS_LUTE,"),
    # core_save (3)
    ("M26", "core_save.c", "Save reader ignores corrupted CRC32", "if (save_crc32(g_blob, plen) != crc) return false;", "if (false && save_crc32(g_blob, plen) != crc) return false;"),
    ("M27", "core_save.c", "Save reader ignores wrong magic header", "if (magic != SAVE_MAGIC || version != SAVE_VERSION)", "if (false && (magic != SAVE_MAGIC || version != SAVE_VERSION))"),
    ("M28", "core_save.c", "Save writer drops gil serialization (writes 0)", "sw_i32(w, ps->gil);", "sw_i32(w, 0);"),
    # core_audio (2)
    ("M29", "core_audio.c", "Audio synth outputs silence (amp zeroed)", "float  e    = env_at(t_in) * v->amp;", "float  e    = 0.0f;"),
    ("M30", "core_audio.c", "LFSR noise feedback tap broken (0xB400->0)", "if (bit) lfsr ^= 0xB400u;", "if (bit) lfsr ^= 0u;"),
]

if WORK.exists():
    shutil.rmtree(WORK)
(WORK / "src").mkdir(parents=True)
for f in (PROJ / "src").glob("core_*.c"):
    shutil.copy2(f, WORK / "src" / f.name)

# Verify baseline passes first
base_exe = WORK / "base_test.exe"
core_files = sorted(str(p) for p in (WORK / "src").glob("core_*.c"))
res = subprocess.run([str(GCC), "-std=c99", "-O1", f"-I{PROJ/'include'}", *core_files, str(PROJ / "tests" / "test_main.c"), "-o", str(base_exe)], capture_output=True, text=True)
assert res.returncode == 0, f"Baseline compile failed: {res.stderr}"
run_base = subprocess.run([str(base_exe)], cwd=str(PROJ), capture_output=True, text=True, timeout=15)
assert run_base.returncode == 0, f"Baseline run failed: {run_base.stdout}"
print(f"Baseline: {run_base.stdout.strip()}")

killed = 0
survived = []
compile_err = 0
print(f"\n{'ID':<4} {'Module':<15} {'Status':<10} Description")
for mid, mod, desc, old, new in MUTANTS:
    target = WORK / "src" / mod
    orig = target.read_text(encoding="utf-8")
    if old not in orig:
        print(f"{mid:<4} {mod:<15} {'SKIP-NOMAT':<10} {desc}")
        continue
    target.write_text(orig.replace(old, new, 1), encoding="utf-8")
    exe = WORK / f"{mid}.exe"
    c = subprocess.run([str(GCC), "-std=c99", "-O1", f"-I{PROJ/'include'}", *core_files, str(PROJ / "tests" / "test_main.c"), "-o", str(exe)], capture_output=True, text=True)
    if c.returncode != 0:
        compile_err += 1
        status = "COMPILE_ER"
    else:
        try:
            r = subprocess.run([str(exe)], cwd=str(PROJ), capture_output=True, text=True, timeout=10)
            if r.returncode != 0 or "Failed: 0" not in r.stdout:
                killed += 1
                status = "KILLED"
            else:
                survived.append((mid, mod, desc))
                status = "SURVIVED!"
        except subprocess.TimeoutExpired:
            killed += 1
            status = "KILLED(TO)"
    # Restore original immediately
    target.write_text(orig, encoding="utf-8")
    print(f"{mid:<4} {mod:<15} {status:<10} {desc}")

total = killed + len(survived)
print(f"\n=== MUTATION AUDIT SUMMARY ===")
print(f"Killed: {killed}/{total} ({100.0*killed/max(1,total):.1f}%) | Survived: {len(survived)} | Compile errors: {compile_err}")
if survived:
    print("Surviving mutants (real test blind spots!):")
    for mid, mod, desc in survived:
        print(f"  - {mid} ({mod}): {desc}")
