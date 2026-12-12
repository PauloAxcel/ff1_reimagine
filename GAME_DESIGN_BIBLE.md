# Final Fantasy I (NES) — Game Design & Data Bible

> **Purpose:** Modular reference data for `ff1_reimagine` (C99 + Raylib 5.5).
> **Context Tip for AI Agents:** Do NOT load this entire file every turn. Read only the numbered section you need for your current milestone!

---

## Section 1 — Classes & Class-Change Promotions

All stats cap at `99`; HP caps at `999`. Class Change occurs at **Bahamut (Cardia Islands)** after retrieving `KEY_RAT_TAIL` from the Citadel of Trials.

| ID | Starter -> Promoted | Start HP | STR | AGI | INT | VIT | LUCK | Base Hit (+/Lv) | Base MDef (+/Lv) | Primary Growth & Role |
| :-: | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| 0 | **Fighter -> Knight** | 35 | 20 | 5 | 1 | 10 | 5 | 10 (+3) | 15 (+3) | Tank & melee DPS. Heavy armor/shields/swords. Knight gains White Lv 1–3 (max 4 charges). |
| 1 | **Thief -> Ninja** | 30 | 5 | 10 | 5 | 5 | 15 | 5 (+2) | 15 (+2) | High AGI/LUCK, best flee. Ninja unlocks almost all gear + Black Lv 1–4 (max 4 charges). |
| 2 | **Black Belt -> Master** | 33 | 5 | 5 | 5 | 20 | 5 | 5 (+3) | 10 (+4) | Highest HP/VIT. Best **unarmed & unarmored** after ~Lv10! (Clean fix: keep +4 MDef on Master.) |
| 3 | **Red Mage -> Red Wizard** | 30 | 10 | 10 | 10 | 5 | 5 | 7 (+2) | 20 (+2) | Jack-of-all-trades. Swords + mid armor + White & Black Lv 1–5 (Wizard: Lv 1–7, no Lv8). |
| 4 | **White Mage -> White Wizard** | 28 | 5 | 5 | 15 | 10 | 5 | 5 (+1) | 20 (+2) | Healer/support. Hammers/staves + cloth/bracelets. White Lv 1–7 (Wizard: Lv 1–8, max 9 charges). |
| 5 | **Black Mage -> Black Wizard** | 25 | 1 | 10 | 20 | 1 | 10 | 5 (+1) | 20 (+2) | Glass-cannon nuker. Daggers/staves + cloth/bracelets. Black Lv 1–7 (Wizard: Lv 1–8, max 9 charges). |

---

## Section 2 — Authentic NES Combat, Magic & Leveling Formulas

### 2.1 Derived Hero Stats
- **Damage Rating (`D`):**
  - Fighter/Knight, Thief/Ninja, Red/White Mage: `D = (STR / 2) + weapon_dmg`
  - Black Mage & Armed Black Belt/Master: `D = (STR / 2) + 1 + weapon_dmg`
  - **Unarmed Black Belt / Master (`weapon == NONE`):** `D = level * 2`
- **Hit% (`HIT`):** `clamp(base_hit + weapon_hit, 0, 255)`
- **Absorb (`ABS`):**
  - Normal: sum of equipped body + shield + helm + gloves absorb
  - **Unarmored Black Belt / Master (or if `level > armor_abs`):** `ABS = level` (clean fix of NES menu bug!)
- **Evade% (`EVA`):** `clamp(48 + AGI - sum(armor_evade_penalty), 0, 255)`

### 2.2 Physical Attack Resolution
1. **Hit Count:**
   - Normal: `hits = 1 + (HIT / 32)` (max 8 base)
   - **Unarmed Black Belt / Master:** `hits = 2 * (1 + (HIT / 32))`
   - **FAST buff:** `hits *= 2`; **SLOW debuff:** `hits = max(1, hits / 2)`
2. **Per-Swing Accuracy (0..200 roll):**
   - `base = 168` (`-40` if attacker DARK; `+40` if target DARK/SLEEP/STUN)
   - `threshold = clamp(base + HIT - target_eva, 0, 255)`
   - `r = rand_range(0, 200)` → hit if `r == 0 || (r != 200 && r <= threshold)`
3. **Per-Swing Damage & Critical:**
   - `raw = rand_range(D, 2 * D)` (if weapon matches target weakness/type: `+4` to `D` and `+40` to hit threshold)
   - `dmg = max(1, raw - target_abs)`
   - **Crit:** if `r <= crit_rate` (`level * 2` for unarmed Black Belt/Master; `5..40` for weapons), add bonus ignoring absorb: `dmg += rand_range(D, 2 * D)`
   - Total damage = sum of connected swings (minimum 1 if >=1 swing hits).

### 2.3 Magic Resolution
- **Magic Hit Roll (0..200):**
  - `base = 148` (`+40` if target weak to spell element; `0` if target resists element)
  - `threshold = clamp(base + spell_acc - target_mdef, 0, 255)`
  - `r = rand_range(0, 200)` → full hit if `r == 0 || (r != 200 && r <= threshold)`
- **Damage Spell:**
  - `dmg = rand_range(eff, 2 * eff)` (optional clean INT bonus: `eff + INT / 8`)
  - If target resists: `dmg /= 2` (never doubles)
  - If target weak: `dmg = (dmg * 3) / 2`
  - If Magic Hit Roll succeeds (and not resisted): `dmg *= 2`
- **Healing Spell:** `heal = rand_range(eff, 2 * eff)` (no MDef check).
- **Status / Death Spell:** applies status if Magic Hit Roll succeeds and target does not resist element. (`XXXX`/`STUN`/`BLND`: auto-hit if `target_hp <= 300` and not resistant.)

### 2.4 Status Ailments
- `STATUS_POISON` (persists out of battle: 1 HP/overworld step min 1 HP; `max_hp / 20` per battle turn; cured by PURE / Inn)
- `STATUS_DARK` (battle-only: -40 Hit & -40 Evade; cured by LAMP)
- `STATUS_SLEEP` (battle-only: skips turn, +40 attacker Hit; 25% wake/turn or wakes on physical hit)
- `STATUS_MUTE` (battle-only: blocks magic; cured by AMUT)
- `STATUS_STUN` (battle-only: skips turn; 25% recover/turn)
- `STATUS_CONF` (battle-only: attacks random unit; cured on physical hit)
- `STATUS_STONE` (persists out of battle: counts as KO; cured by SOFT / Clinic)
- `STATUS_DEAD` (persists out of battle: 0 HP, 0 EXP; cured by LIFE / LIF2 / Clinic — NOT Inn!)

### 2.5 Flee & Level-Up Curve
- **Flee:** Unrunnable battles (bosses, trapped chests) always fail. Otherwise succeed if `rand_range(0, hero_level + 15) < hero_luck` (min 20%, max 95%).
- **EXP Split:** `exp_each = total_enemy_exp / living_party_count` (DEAD/STONE heroes get 0).
- **EXP Needed per Level (`1..50`):**
  - `L = 1`: 40 to reach Lv2.
  - `L = 2..28`: `exp_to_next(L) = 39 * L * L - 1` (Lv2→3: 156, Lv5→6: 975, Lv10→11: 3,900, Lv20→21: 15,600, Lv28→29: 30,576).
  - `L = 29..49`: flat `32,800` per level (Lv50 cap ≈ 989,641 total EXP).
- **On Level-Up:** `hp_gain = (VIT / 4) + 1` + strong-HP milestone bonus (`+20..25` every 2–3 levels depending on class); class-primary stats +1 guaranteed, secondary stats 25% chance +1; increment Vancian spell charges along class curve (up to max 9 per level; max 4 for Knight/Ninja).

---

## Section 3 — Vancian Spell Catalog (8 Levels, Max 9 Charges/Lv, Max 3 Spells/Lv)

**Magic Shop Prices:** Lv1 `100G` (Coneria), Lv2 `400G` (Pravoka), Lv3 `1,500G` (Elfland), Lv4 `4,000G` (Elfland), Lv5 `8,000G` (Melmond), Lv6 `20,000G` (Crescent Lake), Lv7 `45,000G` (Onrac/Gaia), Lv8 `60,000G` (Gaia/Lefein).

### Essential Playable White Magic (24 Core Spells; optional 8 extras for full 32)
| Lv | Spell | Eff / Acc | Target | Effect |
| :-: | :--- | :---: | :--- | :--- |
| 1 | `CURE` | 16 / - | 1 Ally | Heal 16–32 (field + battle) |
| 1 | `HARM` | 20 / 24 | All Undead | 20–80 dmg to Undead |
| 1 | `RUSE` | +80 EVA | Self | +80 Evade (stacks) |
| 1 | `FOG` | +8 ABS | 1 Ally | +8 Absorb (stacks) |
| 2 | `LAMP` | - | 1 Ally | Cure DARK |
| 2 | `MUTE` | - / 64 | All Enemies | Inflict MUTE |
| 2 | `ALIT` | - | Party | Resist Lightning |
| 2 | `INVS` | +40 EVA | 1 Ally | +40 Evade (stacks) |
| 3 | `CUR2` | 33 / - | 1 Ally | Heal 33–66 (field + battle) |
| 3 | `HRM2` | 40 / 24 | All Undead | 40–160 dmg to Undead |
| 3 | `AFIR` | - | Party | Resist Fire |
| 3 | `HEAL` | 12 / - | Party | Party heal 12–24 (field + battle) |
| 4 | `PURE` | - | 1 Ally | Cure POISON (field + battle) |
| 4 | `AICE` | - | Party | Resist Ice |
| 4 | `AMUT` | - | 1 Ally | Cure MUTE |
| 5 | `CUR3` | 66 / - | 1 Ally | Heal 66–132 (field + battle) |
| 5 | `LIFE` | - | 1 Dead | Revive at 1 HP (field + battle) |
| 5 | `HEL2` | 24 / - | Party | Party heal 24–48 |
| 6 | `SOFT` | - | 1 Stone | Cure STONE |
| 6 | `EXIT` | - | Party | Warp out of dungeon to overworld |
| 6 | `FOG2` | +12 ABS | Party | Party +12 Absorb |
| 6 | `INV2` | +40 EVA | Party | Party +40 Evade |
| 7 | `CUR4` | Full | 1 Ally | Full HP + cure non-KO status |
| 7 | `HEL3` | 48 / - | Party | Party heal 48–96 |
| 7 | `ARUB` | - | Party | Resist Death |
| 8 | `LIF2` | Full | 1 Dead | Revive at Full HP |
| 8 | `FADE` | 80 / 107 | All Enemies | 80–320 non-elemental dmg |
| 8 | `WALL` | - | 1 Ally | Resist ALL elements & statuses |

### Essential Playable Black Magic (24 Core Spells; optional 8 extras for full 32)
| Lv | Spell | Eff / Acc | Target | Effect |
| :-: | :--- | :---: | :--- | :--- |
| 1 | `FIRE` | 10 / 24 | 1 Enemy | Fire 10–40 |
| 1 | `LIT` | 10 / 24 | 1 Enemy | Lightning 10–40 |
| 1 | `SLEP` | - / 24 | All Enemies | Inflict SLEEP |
| 2 | `ICE` | 20 / 24 | 1 Enemy | Ice 20–80 |
| 2 | `DARK` | - / 24 | All Enemies | Inflict DARK |
| 2 | `TMPR` | +14 DMG | 1 Ally | Boost Damage Rating +14 (fixed!) |
| 2 | `SLOW` | - / 64 | All Enemies | Halve enemy hits |
| 3 | `FIR2` | 30 / 24 | All Enemies | Fire 30–120 all |
| 3 | `LIT2` | 30 / 24 | All Enemies | Lightning 30–120 all |
| 3 | `HOLD` | - / 64 | 1 Enemy | Inflict STUN |
| 4 | `FAST` | 2x Hits | 1 Ally | Double ally hit count (MVP buff!) |
| 4 | `ICE2` | 40 / 24 | All Enemies | Ice 40–160 all |
| 4 | `CONF` | - / 40 | All Enemies | Inflict CONF |
| 5 | `FIR3` | 50 / 24 | All Enemies | Fire 50–200 all |
| 5 | `BANE` | - / 24 | All Enemies | Poison instant KO |
| 5 | `WARP` | - | Party | Warp back 1 dungeon floor |
| 6 | `LIT3` | 60 / 24 | All Enemies | Lightning 60–240 all |
| 6 | `QAKE` | - / 24 | All Enemies | Earth instant KO (non-flying) |
| 6 | `RUB` | - / 24 | 1 Enemy | Death instant KO |
| 6 | `STUN` | - / auto | 1 Enemy | Auto-STUN if HP <= 300 |
| 7 | `ICE3` | 70 / 24 | All Enemies | Ice 70–280 all |
| 7 | `BRAK` | - / 24 | 1 Enemy | Petrify (instant KO) |
| 7 | `SABR` | +16D/+10H | Self | Self Damage +16, Hit +10 (fixed!) |
| 8 | `NUKE` | 100 / 107 | All Enemies | 100–400 non-elemental all |
| 8 | `STOP` | - / 48 | All Enemies | Paralyze all enemies |
| 8 | `ZAP!` | - / 24 | All Enemies | Time instant KO all |
| 8 | `XXXX` | - / auto | 1 Enemy | Auto-KO if HP <= 300 |

---

## Section 4 — Items, Shops & Equipment Tiers

### Consumables
- `HEAL` (60G): +30 HP to 1 ally (field + battle)
- `PURE` (75G): Cure Poison
- `SOFT` (800G): Cure Stone
- `TENT` (75G): Overworld — +30 HP party + Save
- `CABIN` (250G): Overworld — +120 HP party + Save
- `HOUSE` (3,000G): Overworld — Full HP + Full Spell Charges + Save

### Inn / Clinic Prices by Town
| Town | Inn | Clinic |
| :--- | :---: | :---: |
| Coneria | 30G | 40G |
| Pravoka | 50G | 80G |
| Elfland | 100G | 200G |
| Melmond | 100G | None |
| Crescent Lake | 200G | 400G |
| Onrac | 300G | 750G |
| Gaia | 500G | 750G |

### Equipment Progression (Compact Playable Roster)
- **Weapons (`dmg / hit / crit / price / class_mask`):**
  - `Wooden Staff` (6/0/5/5G), `Small Knife` (5/10/5/5G), `Rapier` (9/10/5/10G), `Wooden Nunchuck` (12/0/5/10G), `Scimtar` (10/10/5/200G), `Short Sword` (15/10/5/550G), `Iron Hammer` (9/0/5/10G), `Silver Knife` (10/15/10/800G), `Silver Sword` (23/15/10/4,000G), `Silver Axe` (25/10/10/4,500G), `Flame Sword` (26/20/10/chest, Fire), `Ice Sword` (29/25/10/chest, Ice), `Sun Sword` (32/30/15/chest, Undead+), `Katana` (33/35/30/chest, Ninja), `Defense` (30/35/15/chest), `Excalibur` (45/35/20/quest, Knight), `Masamune` (56/35/40/chest, All Classes).
- **Body Armor (`abs / eva_pen / price`):**
  - `Cloth` (1/2/10G), `Wooden` (4/8/50G), `Chain` (15/15/80G), `Iron` (24/23/800G), `Silver` (18/8/7,500G), `Copper Bracelet` (4/1/1,000G), `Silver Bracelet` (15/1/5,000G), `Gold Bracelet` (24/1/50,000G), `Opal Bracelet` (34/1/65,000G), `Flame Armor` (34/10/chest, resists Ice), `Ice Armor` (34/10/chest, resists Fire), `Opal Armor` (42/10/chest, resists Lit), `Dragon Armor` (42/10/chest, resists Fire/Ice/Lit).
- **Shield / Helm / Hands (`abs / eva_pen / price`):**
  - Shields: `Wooden` (2/0/15G), `Iron` (4/0/100G), `Silver` (8/0/2,500G), `Opal` (16/0/chest), `Aegis` (16/0/chest, resists Stone/Poison).
  - Helms: `Cap` (1/1/80G), `Iron Helm` (5/3/450G), `Opal Helm` (8/3/chest), `Ribbon` (1/1/chest, resists ALL elements & statuses!).
  - Hands: `Gloves` (1/1/60G), `ProRing` (8/1/20,000G, resists Death).

---

## Section 5 — Complete 28-Step Main Quest Progression & Flags

1. **Coneria Castle** → King asks to rescue Princess Sara.
2. **Temple of Fiends** → Defeat **Garland** → `FLAG_SARA_RESCUED`.
3. **Coneria Castle** → Receive `KEY_LUTE` + `FLAG_BRIDGE_BUILT` (North Bridge opens).
4. **Pravoka** → Defeat **9 Pirates** → Receive `VEHICLE_SHIP` (sail Aldi Inland Sea).
5. **Elfland** → Learn Prince is cursed asleep by Astos.
6. **Marsh Cave (B3)** → Defeat **Wizards** → Chest: `KEY_CROWN`.
7. **Northwest Castle** → Give Crown → Defeat **Astos** → Receive `KEY_CRYSTAL`.
8. **Matoya's Cave** → Give Crystal → Receive `KEY_HERB`.
9. **Elf Castle** → Give Herb to Prince → Receive `KEY_MYSTIC_KEY` (unlocks treasury doors).
10. **Coneria Castle Locked Room** → Open with Mystic Key → Chest: `KEY_TNT`.
11. **Dwarf Cave** → Give TNT to Nerrick → `FLAG_CANAL_OPEN` (Ship reaches Outer Ocean!).
12. **Melmond → Earth Cave (B3)** → Defeat **Vampire** → Chest: `KEY_RUBY`.
13. **Titan's Tunnel → Sarda's Cave** → Give Ruby to Titan → Sarda gives `KEY_ROD`.
14. **Earth Cave (B5)** → Use Rod on B3 plate → Defeat **Lich** → `ORB_EARTH` lit!
15. **Crescent Lake** → Speak to Sages → Receive `VEHICLE_CANOE` (cross rivers!).
16. **Gurgu Volcano (B5)** → Canoe river → Defeat **Kary (Marilith)** → `ORB_FIRE` lit!
17. **Ice Cave (B2)** → Canoe river → Defeat Eye → Chest: `KEY_FLOATER`.
18. **Ryukahn Desert** (south of Crescent Lake) → Use Floater → `VEHICLE_AIRSHIP`!
19. **Citadel of Trials** *(Optional)* → Grab `KEY_RAT_TAIL`.
20. **Cardia Islands** *(Optional)* → Give Rat's Tail to **Bahamut** → `FLAG_CLASS_CHANGE`!
21. **Desert Caravan (NW Oasis)** → Buy `KEY_BOTTLE` (`50,000G`).
22. **Gaia** → Use Bottle → Visit spring → Receive `KEY_OXYALE`.
23. **Onrac → Sea Shrine** → Board sub with Oxyale → Chest `KEY_SLAB` + Defeat **Kraken** → `ORB_WATER` lit!
24. **Melmond** → Give Slab to Dr. Unne → `FLAG_LEFEINISH_LEARNED`.
25. **Lefein** → Speak to villagers → Receive `KEY_CHIME`.
26. **Waterfall Cavern** (Canoe N of Onrac) → Speak to Robot → Receive `KEY_CUBE`.
27. **Mirage Tower → Sky Castle** → Enter with Chime, warp with Cube → Defeat **Tiamat** → `ORB_WIND` lit!
28. **Temple of Fiends Revisited** → With 4 Orbs + `KEY_LUTE` → Rematch Lich 2, Kary 2, Kraken 2, Tiamat 2 → Defeat **CHAOS** → `FLAG_GAME_CLEAR` (Ending Credits!).

---

## Section 6 — Overworld Geography (Scaled Faithful Grid: `64×64` Tiles)

To stay compact in C while keeping EVERY iconic NES landmark instantly recognizable, scale the 256×256 NES world to a **`64×64` wrapping tilemap** (divide NES coords by 4!):

- **South-Central (Aldi Sea Ring):** Coneria `(38,40)`, Bridge `(38,37)`, Temple of Fiends `(32,30)`, Matoya `(42,29)`, Pravoka `(52,37)`, Elfland `(34,55)`, NW Castle `(26,48)`, Marsh Cave `(25,59)`, Dwarf Cave & Canal `(26,41)`.
- **West (Post-Canal):** Melmond `(20,40)`, Earth Cave `(16,46)`, Titan's Tunnel `(11,43)`, Sarda's Cave `(8,46)`.
- **Southeast (Canoe & Airship):** Crescent Lake `(55,54)`, Gurgu Volcano `(47,51)`, Ice Cave `(49,46)`, Ryukahn Desert `(53,59)`.
- **North (Airship-Only):** Cardia Islands `(25,14)`, Citadel of Trials `(32,11)`, Onrac `(15,14)`, Waterfall `(12,6)`, Oasis Caravan `(7,12)`, Gaia `(55,7)`, Mirage Tower / Yahnikurm Desert `(48,14)`, Lefein `(59,24)`.

**Tile Movement Rules:**
- Walk: Grass, Forest, Desert, Marsh (no damage on overworld), Bridge, Towns/Dungeons.
- Ship: Deep/Shallow Ocean + Canal (once `FLAG_CANAL_OPEN`); dock onto any adjacent coastal tile.
- Canoe: River tiles (automatically activates when walking from land/ship into river once `VEHICLE_CANOE` owned).
- Airship: Flies over EVERYTHING; lands only on Grass tiles.

---

## Section 7 — Authentic NES Enemy & Boss Roster

### Regular Enemies (20 Representative NES Enemies Across 3 Tiers)
| Name | Tier/Region | HP | ATK (Hits) | DEF | MDef | EXP | Gil | Weak / Special |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| `IMP` | T1 Coneria | 8 | 4 (1) | 4 | 16 | 6 | 6 | — |
| `WOLF` | T1 Coneria/Pravoka | 20 | 8 (1) | 0 | 20 | 24 | 6 | — |
| `BONE` | T1 Temple/Marsh | 10 | 10 (1) | 0 | 17 | 9 | 3 | Weak: Fire, Dia (Undead) |
| `PIRATE` | T1 Pravoka | 6 | 8 (1) | 0 | 15 | 40 | 40 | Group of 9 in Pravoka |
| `CREEP` | T1 Elfland | 56 | 17 (1) | 8 | 28 | 63 | 15 | Weak: Fire |
| `MadPONY` | T1 Elfland | 64 | 10 (2) | 2 | 40 | 63 | 15 | 2 hits |
| `SAHAG` | T2 Ocean | 28 | 10 (1) | 4 | 28 | 30 | 30 | Weak: Lit |
| `SHARK` | T2 Ocean | 120 | 22 (1) | 0 | 70 | 267 | 66 | Weak: Lit |
| `OGRE` | T2 Elfland/Earth | 100 | 18 (1) | 10 | 65 | 195 | 195 | — |
| `SHADOW` | T2 Marsh/Earth | 50 | 10 (1) | 0 | 37 | 90 | 45 | Weak: Fire, Dia; DARK touch |
| `GHOUL` | T2 Marsh/Earth | 48 | 8 (3) | 6 | 36 | 93 | 50 | Weak: Fire, Dia; STUN touch |
| `WIZARD` | T2 Marsh (Crown) | 84 | 30 (2) | 16 | 98 | 276 | 300 | Guards Crown chest |
| `EARTH` | T2 Earth Cave | 288 | 66 (1) | 20 | 140 | 1,536 | 768 | Weak: Fire |
| `FIRE` | T2 Volcano | 276 | 50 (1) | 20 | 140 | 1,620 | 800 | Weak: Ice |
| `R.GIANT` | T2 Volcano | 300 | 73 (1) | 20 | 150 | 1,506 | 1,506 | Weak: Ice |
| `SORCERER` | T3 Ice/Sky | 112 | 1 (3) | 12 | 180 | 822 | 999 | Death touch + Trance |
| `FrostD` | T3 Ice/Ordeal | 200 | 53 (1) | 32 | 140 | 1,701 | 2,000 | Weak: Fire; Blizzard breath |
| `BlueD` | T3 Mirage/Sky | 454 | 92 (1) | 20 | 170 | 3,274 | 2,000 | Thunder breath |
| `GasD` | T3 Sky/ToFR | 352 | 72 (1) | 16 | 170 | 4,068 | 5,000 | Weak: Ice; Poison Gas |
| `WarMECH` | T3 Sky 5F (Rare!) | 1,000 | 128 (2) | 80 | 200 | 32,000 | 32,000 | Resists ALL; NUKE + 100 HP regen |

### All 12 Bosses (Exact NES ROM Stats; plus 9× PIRATE in Regular Enemies)
| Boss | HP | ATK (Hits) | DEF | MDef | EXP | Gil | Weak / Resists | Key Attacks & Spells |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :--- | :--- |
| **GARLAND** | 106 | 15 (1) | 10 | 64 | 130 | 250 | None | Physical |
| **ASTOS** | 168 | 26 (1) | 40 | 170 | 2,250 | 2,000 | None | RUB, SLO2, FAST, FIR2, LIT2, DARK |
| **VAMPIRE** | 156 | 76 (1) | 24 | 76 | 1,200 | 2,000 | Weak: Fire, Dia | Paralyze touch, Dazzle |
| **LICH (1)** | 400 | 40 (1) | 40 | 120 | 2,200 | 3,000 | Weak: Fire, Dia | ICE2, SLP2, FAST, LIT2, HOLD, FIR2 |
| **KARY (1)** | 600 | 40 (6) | 50 | 183 | 2,475 | 3,000 | Resists Fire/Ice/Lit | 6 hits, FIR2, DARK, STUN |
| **KRAKEN (1)** | 800 | 50 (8) | 60 | 160 | 3,245 | 5,000 | Weak: Lit | 8 hits, INK (party Dark) |
| **TIAMAT (1)** | 1,000 | 49 (4) | 80 | 200 | 5,500 | 6,000 | Weak: Poison/Stone | 4 hits, THUNDER, POISON, BLIZZARD, BLAZE |
| **LICH (2)** | 500 | 50 (1) | 50 | 140 | 2,000 | 1 | Weak: Fire, Dia | NUKE, STOP, ZAP!, XXXX |
| **KARY (2)** | 700 | 60 (6) | 60 | 183 | 2,000 | 1 | Resists Fire/Ice/Lit | 6 hits, FIR3, RUB, STUN |
| **KRAKEN (2)** | 900 | 70 (8) | 70 | 200 | 2,000 | 1 | Weak: Lit | 8 hits, LIT2, INK |
| **TIAMAT (2)** | 1,100 | 75 (4) | 90 | 200 | 2,000 | 1 | Weak: Poison/Stone | 4 hits, Breaths + BANE/FIR2/LIT2 |
| **CHAOS** | 2,000 | 100 (2) | 100 | 200 | 0 | 0 | **Resists ALL 8** | ICE3, BLAZE, INFERNO, TORNADO, SLO2, **CUR4**, FIR3, FAST, NUKE |
