#include "game_types.h"
#include "core_data.h"
#include "core_party.h"
#include "core_combat.h"
#include "core_world.h"
#include "core_town.h"
#include "core_dungeon.h"
#include "core_quest.h"
#include "core_save.h"
#include "render.h"
#include "sprites.h"
#include "audio.h"
#include "raylib.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* =====================================================================
 * ff1_reimagine — playable loop (M4): Title -> Party Create -> Field ->
 * random encounter -> Turn-Based Battle (M3 engine). Raylib lives here
 * and in render.c only; all core_* modules stay pure C99.
 * ===================================================================== */

typedef enum {
    MODE_TITLE = 0,
    MODE_PARTY_CREATE,
    MODE_FIELD,
    MODE_INTERIOR,
    MODE_DIALOGUE,
    MODE_SHOP,
    MODE_BATTLE,
    MODE_GAME_OVER,
    MODE_DUNGEON,       /* M6: story-dungeon exploration */
    MODE_FIELD_SPELLS,  /* M6: EXIT/WARP + white-mage field casting */
    MODE_ORB,           /* M6: orb-lighting cutscene */
    MODE_FIELD_MENU,    /* M8: NES-style field party menu */
    MODE_SLOT,          /* M8: save-slot select / load screen */
    MODE_ENDING         /* M11: Chaos defeated — epilogue + hall of fame */
} AppMode;

/* M11: floating damage-number effect (UI-only; main.c includes raylib). */
typedef struct {
    int   x, y;     /* spawn position (canvas pixels) */
    int   amount;   /* damage/heal shown; 0 + miss flag = "MISS" */
    int   ttl;      /* frames remaining */
    bool  miss;
    Color col;
} FxNum;

/* UI-only state (never saved; the engine state lives in GameState/BattleState). */
typedef struct {
    AppMode    mode;
    WorldMap   world;
    int        title_sel;     /* 0 = NEW GAME, 1 = CONTINUE */
    int        move_timer;    /* frames until next field step allowed */
    int        enc_counter;   /* overworld encounter step counter */

    /* Party creation screen */
    int        pc_cursor;
    HeroClass  pc_class[PARTY_SIZE];

    /* Battle UI */
    BattleState bs;
    int  bu_hero;    /* hero currently choosing a command */
    int  bu_stage;   /* 0 menu, 1 fight-target, 2 spell list, 3 spell target,
                      * 4 item list, 5 item target, 6 resolving, 7 result */
    int  bu_menu;    /* main-menu selection (0 FIGHT, 1 MAGIC, 2 ITEM, 3 RUN) */
    int  bu_sel;     /* submenu selection index */
    int  bu_timer;   /* resolve pacing */
    bool bu_spell_party; /* selected spell targets heroes (true) or enemies */
    int  bu_spell;   /* selected SpellId */

    /* Interior (town) UI — M5. InteriorState is runtime-only (never saved;
     * only PartyState persists, and interiors are rebuilt on entry). */
    InteriorState interior;
    int  itimer;     /* frames until next interior step allowed */
    int  ifx, ify;   /* last interior move direction (interaction facing) */
    int  shop_sell_sel; /* consumable index selected in sell mode */

    /* Dungeon UI — M6. DungeonState is runtime-only; rebuilt on every entry
     * from quest flags, so nothing here is ever saved. */
    DungeonState ds;
    int  dtimer;          /* frames until next dungeon step allowed */
    bool bu_from_dungeon; /* current battle is a dungeon boss fight */
    bool bu_victory;      /* M10: victory fanfare is playing (battle result) */

    /* M11 battle juice (UI-only, never saved) */
    int  bu_flash;      /* white screen-flash frames on battle entry */
    int  fx_shake;      /* hit-shake frames remaining */
    int  fx_lunge;      /* lunge/swing animation frames remaining */
    int  fx_lunge_unit; /* unit id performing the lunge (0..3 hero, 4+ enemy) */
    int  fx_elem_ttl;   /* element-flash frames remaining */
    Color fx_elem;      /* active element-flash color */
    FxNum fx_nums[16];  /* floating damage/heal numbers */

    /* M11 ending sequence (UI-only) */
    int  end_timer;     /* epilogue scroll pacing */
    int  end_phase;     /* 0 = epilogue scroll, 1 = hall of fame */
    int  fs_sel;          /* field-spell menu selection */
    bool fs_from_dungeon; /* field-spell menu was opened inside a dungeon */
    int  orb_timer;       /* orb cutscene pacing */

    /* M8 field-menu UI */
    int  fm_sel;          /* field-menu entry selection (0..8) */
    int  fm_stage;        /* 0 menu, 1 item list, 2 item target, 3 weapon,
                          * 4 armor, 5 status, 6 order, 7 keys, 8 orbs, 9 map */
    int  fm_hero;         /* hero cursor for item-target/status/order views */
    int  fm_item;         /* consumable index chosen in the item list */
    int  slot_sel;        /* save-slot select cursor (0..2) */

    char msg[96];
    int  msg_timer;
    bool has_save;
} AppUI;

static AppUI     ui;
static GameState game;

/* The 7 Light Warrior starter classes (party creation choices). */
static const HeroClass STARTER_CLASSES[7] = {
    CLASS_FIGHTER, CLASS_THIEF, CLASS_BLACK_BELT, CLASS_RED_MAGE,
    CLASS_WHITE_MAGE, CLASS_BLACK_MAGE, CLASS_KNIGHT
};

static const char *CLASS_NAMES[CLASS_COUNT] = {
    "FIGHTER", "THIEF", "BLACK BELT", "RED MAGE", "WHITE MAGE",
    "BLACK MAGE", "KNIGHT", "NINJA", "MASTER", "RED WIZARD",
    "WHITE WIZARD", "BLACK WIZARD"
};

static const char *CONSUMABLE_NAMES[6] = {
    "POTION", "PURE", "SOFT", "TENT", "CABIN", "HOUSE"
};

static void set_msg(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(ui.msg, sizeof(ui.msg), fmt, ap);
    va_end(ap);
    ui.msg_timer = 180; /* ~3 seconds at 60 fps */
}

/* ---- M11 battle-juice helpers (UI-only; never saved) ---- */

/* Element flash colors indexed by element bit (FIRE..DIA). */
static Color elem_flash_color(int element) {
    static const Color C[9] = {
        { 250, 120,  40, 255 }, /* 0 FIRE   */
        { 120, 200, 255, 255 }, /* 1 ICE    */
        { 250, 240, 120, 255 }, /* 2 LIT    */
        { 160, 110,  60, 255 }, /* 3 EARTH  */
        { 120, 200,  90, 255 }, /* 4 POISON */
        { 170,  90, 200, 255 }, /* 5 DEATH  */
        { 200, 200, 200, 255 }, /* 6 STATUS */
        { 240, 240, 255, 255 }, /* 7 TIME   */
        { 255, 160, 200, 255 }  /* 8 DIA    */
    };
    if (element <= 0) return WHITE;
    for (int b = 8; b >= 0; b--)
        if (element & (1 << b)) return C[b];
    return WHITE;
}

/* Canvas-space centre of a battle unit (0..3 heroes, 4+ enemies). */
static int unit_x(int unit) {
    if (unit < 0) return 128;
    if (unit < PARTY_SIZE) return 8 + unit * 62 + 31;
    return 16 + (unit - PARTY_SIZE) * 42 + 8;
}
static int unit_y(int unit) {
    if (unit < 0) return 120;
    return (unit < PARTY_SIZE) ? 108 : 26;
}

static void fx_reset(void) {
    ui.bu_flash      = 0;
    ui.fx_shake      = 0;
    ui.fx_lunge      = 0;
    ui.fx_lunge_unit = -1;
    ui.fx_elem       = WHITE;
    ui.fx_elem_ttl   = 0;
    for (int i = 0; i < 16; i++) ui.fx_nums[i].ttl = 0;
}

static void fx_spawn_num(int x, int y, int amount, bool miss, Color col) {
    int slot = -1;
    for (int i = 0; i < 16; i++)
        if (ui.fx_nums[i].ttl <= 0) { slot = i; break; }
    if (slot < 0) slot = 0; /* all busy: reuse the first */
    ui.fx_nums[slot].x      = x;
    ui.fx_nums[slot].y      = y;
    ui.fx_nums[slot].amount = amount;
    ui.fx_nums[slot].miss   = miss;
    ui.fx_nums[slot].col    = col;
    ui.fx_nums[slot].ttl    = 36;
}

/* Turn the round's event feed into flashes, numbers, shake and lunges. */
static void fx_consume_events(void) {
    for (int i = 0; i < ui.bs.event_count; i++) {
        const BattleEvent *ev = &ui.bs.events[i];
        switch (ev->kind) {
        case BEV_HIT: {
            Color col = (ev->element == ELEM_POISON)
                      ? (Color){ 120, 200, 90, 255 } : WHITE;
            fx_spawn_num(unit_x(ev->target), unit_y(ev->target),
                         ev->amount, false, col);
            ui.fx_shake = 8;
            if (ev->actor >= 0) { ui.fx_lunge = 12; ui.fx_lunge_unit = ev->actor; }
            break;
        }
        case BEV_MISS:
            fx_spawn_num(unit_x(ev->target), unit_y(ev->target), 0, true,
                         (Color){ 160, 160, 160, 255 });
            break;
        case BEV_SPELL:
            if (ev->element != ELEM_NONE) {
                ui.fx_elem     = elem_flash_color(ev->element);
                ui.fx_elem_ttl = 14;
            }
            if (ev->amount > 0)
                fx_spawn_num(unit_x(ev->target), unit_y(ev->target),
                             ev->amount, false, ui.fx_elem);
            if (ev->actor >= 0) { ui.fx_lunge = 12; ui.fx_lunge_unit = ev->actor; }
            break;
        case BEV_ITEM:
            fx_spawn_num(unit_x(ev->target), unit_y(ev->target), 0, false,
                         (Color){ 120, 230, 140, 255 });
            break;
        default:
            break;
        }
    }
}

static void fx_tick(void) {
    if (ui.bu_flash    > 0) ui.bu_flash--;
    if (ui.fx_shake    > 0) ui.fx_shake--;
    if (ui.fx_lunge    > 0) ui.fx_lunge--;
    if (ui.fx_elem_ttl > 0) ui.fx_elem_ttl--;
    for (int i = 0; i < 16; i++)
        if (ui.fx_nums[i].ttl > 0) ui.fx_nums[i].ttl--;
}

/* ---- Save / load (M8: 3 slots, magic header + CRC32 validation;
 *      the world map is rebuilt deterministically, only PartyState saves) ---- */

static int g_save_slot = 0; /* slot used by Inn / Tent / House / F5 autosaves */

static void refresh_has_save(void) {
    ui.has_save = false;
    for (int s = 0; s < SAVE_SLOTS; s++) {
        PartyState tmp;
        if (save_read_slot(s, &tmp)) { ui.has_save = true; return; }
    }
}

static void save_game(void) {
    if (save_write_slot(g_save_slot, &game.party)) ui.has_save = true;
}

/* ---- Party creation helpers ---- */

/* Apply a starter class to a hero (mirrors party_init's per-hero setup). */
static void apply_hero_class(Hero *h, HeroClass cls) {
    const ClassDef *cd = data_get_class(cls);
    h->hero_class = cls;
    strncpy(h->name, CLASS_NAMES[cls], sizeof(h->name) - 1);
    h->name[sizeof(h->name) - 1] = '\0';
    h->level = 1;
    h->exp   = 0;
    h->hp    = cd->start_hp;
    h->max_hp = cd->start_hp;
    h->str   = cd->str;
    h->agi   = cd->agi;
    h->intel = cd->intel;
    h->vit   = cd->vit;
    h->luck  = cd->luck;
    h->base_hit  = cd->hit_base;
    h->base_mdef = cd->mdef_base;
    h->status = STATUS_NONE;
    h->weapon_id = ITEM_NONE;
    h->armor_id  = ITEM_NONE;
    h->shield_id = ITEM_NONE;
    h->helm_id   = ITEM_NONE;
    h->gloves_id = ITEM_NONE;
    memset(&h->buffs, 0, sizeof(h->buffs));
    for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++) {
        h->spell_slots[lv]     = 0;
        h->spell_slots_max[lv] = 0;
        for (int s = 0; s < MAX_SPELLS_PER_LV; s++)
            h->spells_known[lv][s] = SPELL_NONE;
    }
    if (cd->base_school == SCHOOL_WHITE) {
        h->spell_slots[0]     = 1;
        h->spell_slots_max[0] = 1;
        h->spells_known[0][0] = SPELL_CURE;
    } else if (cd->base_school == SCHOOL_BLACK) {
        h->spell_slots[0]     = 1;
        h->spell_slots_max[0] = 1;
        h->spells_known[0][0] = SPELL_FIRE;
    }
}

/* Begin field exploration with the current party state. */
static void enter_field(void) {
    game.screen   = SCREEN_OVERWORLD;
    ui.mode       = MODE_FIELD;
    ui.move_timer = 0;
    ui.enc_counter = 0;
    save_game();
}

/* ---- Title screen ---- */

static void draw_title(void) {
    DrawRectangle(16, 24, 224, 84, (Color){ 0, 0, 40, 255 });
    DrawRectangleLinesEx((Rectangle){ 16, 24, 224, 84 }, 2.0f, WHITE);
    DrawText("FINAL FANTASY", 52, 40, 20, WHITE);
    DrawText("I  -  REIMAGINE", 60, 66, 12, (Color){ 255, 220, 80, 255 });
    DrawText("NES C99 + RAYLIB 5.5", 62, 88, 8, (Color){ 120, 160, 255, 255 });

    const char *items[2] = { "NEW GAME", "CONTINUE" };
    for (int i = 0; i < 2; i++) {
        int y = 140 + i * 24;
        Color c = (ui.title_sel == i) ? YELLOW : WHITE;
        DrawText(items[i], 100, y, 12, c);
        if (ui.title_sel == i) DrawText(">", 84, y, 12, YELLOW);
        if (i == 1 && !ui.has_save)
            DrawText("(no save)", 148, y + 3, 8, (Color){ 120, 120, 120, 255 });
    }
    DrawText("ARROWS: SELECT   ENTER: CONFIRM", 44, 210, 8, (Color){ 140, 140, 140, 255 });
}

static void update_title(void) {
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN)) {
        ui.title_sel = 1 - ui.title_sel;
        audio_play_sfx(SFX_BLIP);
    }

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
        if (ui.title_sel == 0) {
            audio_play_sfx(SFX_CONFIRM);
            g_save_slot = 0;
            ui.mode = MODE_PARTY_CREATE;
            ui.pc_cursor = 0;
            for (int i = 0; i < PARTY_SIZE; i++)
                ui.pc_class[i] = STARTER_CLASSES[i % 7];
        } else if (ui.has_save) {
            audio_play_sfx(SFX_CONFIRM);
            ui.slot_sel = 0;
            game.screen = SCREEN_PARTY_MENU;
            ui.mode     = MODE_SLOT;
        }
    }
}

/* ---- Save-slot select (CONTINUE from title, M8) ---- */

static void draw_slot_select(void) {
    DrawRectangle(16, 20, 224, 200, (Color){ 0, 0, 40, 255 });
    DrawRectangleLinesEx((Rectangle){ 16, 20, 224, 200 }, 2.0f, WHITE);
    DrawText("SELECT SAVE SLOT", 56, 30, 12, WHITE);

    for (int s = 0; s < SAVE_SLOTS; s++) {
        int y = 60 + s * 46;
        Color border = (ui.slot_sel == s) ? YELLOW : (Color){ 90, 90, 120, 255 };
        DrawRectangleLinesEx((Rectangle){ 32, y, 192, 40 }, 1.5f, border);

        PartyState ps;
        bool ok = save_read_slot(s, &ps);
        if (ok) {
            char line[48];
            snprintf(line, sizeof line, "SLOT %d  %s LV%d", s + 1,
                     ps.heroes[0].name[0] ? ps.heroes[0].name : "HERO",
                     ps.heroes[0].level);
            DrawText(line, 40, y + 6, 10, YELLOW);
            char gil[32];
            snprintf(gil, sizeof gil, "GIL: %d", ps.gil);
            DrawText(gil, 40, y + 22, 9, WHITE);
        } else {
            DrawText("SLOT %d   --- EMPTY ---", 40, y + 14, 10,
                     (Color){ 120, 120, 120, 255 });
        }
        if (ui.slot_sel == s) DrawText(">", 24, y + 12, 12, YELLOW);
    }
    DrawText("ENTER: LOAD   ESC: BACK", 66, 204, 8, (Color){ 140, 140, 140, 255 });
}

static void update_slot_select(void) {
    if (IsKeyPressed(KEY_UP))   { ui.slot_sel = (ui.slot_sel + SAVE_SLOTS - 1) % SAVE_SLOTS; audio_play_sfx(SFX_BLIP); }
    if (IsKeyPressed(KEY_DOWN)) { ui.slot_sel = (ui.slot_sel + 1) % SAVE_SLOTS;              audio_play_sfx(SFX_BLIP); }

    if (IsKeyPressed(KEY_ESCAPE)) {
        ui.mode = MODE_TITLE;
        return;
    }

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
        audio_play_sfx(SFX_CONFIRM);
        PartyState tmp;
        if (save_read_slot(ui.slot_sel, &tmp)) {
            game.party = tmp;
            g_save_slot = ui.slot_sel;
            ui.has_save = true;
            enter_field();
            set_msg("WELCOME BACK!");
        } else {
            /* Empty slot: start a fresh game here. */
            g_save_slot = ui.slot_sel;
            party_init(&game.party);
            enter_field();
            set_msg("NEW GAME - SLOT %d", ui.slot_sel + 1);
        }
    }
}

/* ---- Party creation screen ---- */

static void draw_party_create(void) {
    DrawText("CHOOSE YOUR LIGHT WARRIORS", 34, 16, 12, WHITE);
    DrawText("LEFT/RIGHT: CLASS   UP/DOWN: HERO   ENTER: NEXT/DONE", 12, 36, 8,
             (Color){ 140, 140, 140, 255 });

    for (int i = 0; i < PARTY_SIZE; i++) {
        int y = 64 + i * 30;
        bool cur = (ui.pc_cursor == i);
        if (cur) {
            DrawRectangle(24, y - 4, 208, 26, (Color){ 0, 0, 72, 255 });
            DrawText(">", 30, y, 12, YELLOW);
        }
        DrawText(CLASS_NAMES[ui.pc_class[i]], 48, y, 12, cur ? YELLOW : WHITE);
        const ClassDef *cd = data_get_class(ui.pc_class[i]);
        char buf[64];
        snprintf(buf, sizeof(buf), "HP %d  STR %d  AGI %d  INT %d  VIT %d",
                 cd->start_hp, cd->str, cd->agi, cd->intel, cd->vit);
        DrawText(buf, 48, y + 14, 8, (Color){ 150, 190, 255, 255 });
    }

    if (ui.pc_cursor == PARTY_SIZE - 1)
        DrawText("PRESS ENTER TO DEPART!", 66, 196, 10, (Color){ 255, 160, 60, 255 });
}

static void update_party_create(void) {
    if (IsKeyPressed(KEY_UP) && ui.pc_cursor > 0) { ui.pc_cursor--; audio_play_sfx(SFX_BLIP); }
    if (IsKeyPressed(KEY_DOWN) && ui.pc_cursor < PARTY_SIZE - 1) { ui.pc_cursor++; audio_play_sfx(SFX_BLIP); }

    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_RIGHT)) {
        int dir = IsKeyPressed(KEY_RIGHT) ? 1 : -1;
        int cur = 0;
        for (int i = 0; i < 7; i++)
            if (STARTER_CLASSES[i] == ui.pc_class[ui.pc_cursor]) cur = i;
        cur = (cur + dir + 7) % 7;
        ui.pc_class[ui.pc_cursor] = STARTER_CLASSES[cur];
        audio_play_sfx(SFX_BLIP);
    }

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
        audio_play_sfx(SFX_CONFIRM);
        if (ui.pc_cursor < PARTY_SIZE - 1) {
            ui.pc_cursor++;
        } else {
            /* Confirm: build the party with the chosen classes. */
            party_init(&game.party);
            for (int i = 0; i < PARTY_SIZE; i++)
                apply_hero_class(&game.party.heroes[i], ui.pc_class[i]);
            game.party.world_x = 37; /* just west of Coneria */
            game.party.world_y = 40;
            game.party.vehicle = VEHICLE_FOOT;
            enter_field();
            set_msg("THE LIGHT WARRIORS DEPART CONERIA!");
        }
    }
}

/* ---- Field (overworld) screen ---- */

static const char *VEHICLE_NAMES[4] = { "FOOT", "SHIP", "CANOE", "AIRSHIP" };

/* Random encounter pool (tier-1 enemies; richer pools arrive with M5+). */
static const EnemyId ENC_POOL[6] = {
    ENEMY_IMP, ENEMY_WOLF, ENEMY_BONE, ENEMY_CREEP, ENEMY_MAD_PONY, ENEMY_PIRATE
};

static void start_random_battle(void) {
    int ids[3];
    int n = 1 + (int)(rng_u32() % 3); /* 1..3 enemies */
    for (int i = 0; i < n; i++)
        ids[i] = ENC_POOL[rng_u32() % 6];
    battle_start(&ui.bs, ids, n);
    game.screen   = SCREEN_BATTLE;
    ui.mode       = MODE_BATTLE;
    ui.bu_hero    = 0;
    ui.bu_stage   = 0;
    ui.bu_menu    = 0;
    ui.bu_sel     = 0;
    ui.bu_timer   = 0;
    ui.bu_spell   = SPELL_NONE;
    ui.bu_spell_party = false;
    ui.bu_from_dungeon = false;
    ui.bu_victory = false;
    fx_reset();
    ui.bu_flash = 24; /* M11: white screen-flash into battle */
}

/* M6: field-spell menu (implemented with the dungeon UI below). */
static void open_field_spell_menu(void);

/* M8: field party menu (implemented below). */
static void open_field_menu(void);

/* Field poison tick: every living poisoned hero loses HP each step. */
static void field_poison_tick(void) {
    for (int i = 0; i < PARTY_SIZE; i++) {
        Hero *h = &game.party.heroes[i];
        if (h->status & (STATUS_DEAD | STATUS_STONE)) continue;
        if (!(h->status & STATUS_POISON)) continue;
        h->hp -= world_poison_step(h);
        if (h->hp <= 0) { h->hp = 0; h->status |= STATUS_DEAD; }
    }
}

/* ---- M6 dungeon helpers (defined here; full dungeon UI lives below) ---- */

/* dungeon_at returns a pointer; map it back to its table id. */
static int dungeon_id_of(const DungeonDef *dd) {
    int n = dungeon_count();
    for (int i = 0; i < n; i++)
        if (dungeon_def(i) == dd) return i;
    return -1;
}

static void enter_dungeon(int def_id) {
    dungeon_enter(&ui.ds, def_id, &game.party);
    game.screen = SCREEN_DUNGEON;
    ui.mode     = MODE_DUNGEON;
    ui.dtimer   = 0;
    if (ui.ds.message[0]) set_msg("%s", ui.ds.message);
}

/* ---- Quest wiring (M7) ---------------------------------------------
 * The ordered 28-step chain lives in core_quest.c. Flags granted by the
 * dungeon engine (Sara, Astos, the four Orbs, chest key items, GAME_CLEAR)
 * are set by core_dungeon.c; everything else is granted here — by talking
 * to NPCs in the matching town, by using the Floater at Ryukahn, and by
 * the Vampire kill. Completing a step also applies side effects: vehicle
 * acquisition and the Bahamut class change. */

/* Town id -> quest step indices advanced by talking to an NPC there. */
static const struct { int town; int steps[3]; } QUEST_TOWN_MAP[] = {
    {  0, { 0,      -1, -1 } },  /* Coneria:         the King's summons     */
    {  1, { 2,  9,  -1 } },      /* Coneria Castle:  Lute, locked room      */
    {  2, { 6,      -1, -1 } },  /* North Castle:    Crown -> Astos -> Crystal */
    {  3, { 3,      -1, -1 } },  /* Pravoka:         pirates -> Ship        */
    {  4, { 4,  8,  -1 } },      /* Elfland:         cursed Prince, cure    */
    {  5, { 23,     -1, -1 } },  /* Melmond:         Slab -> Lefeinish      */
    {  6, { 14,     -1, -1 } },  /* Crescent Lake:   sages -> Canoe         */
    {  8, { 21,     -1, -1 } },  /* Gaia:            fill the Bottle        */
    {  9, { 24,     -1, -1 } },  /* Lefein:          villagers -> Chime     */
    { 10, { 19,     -1, -1 } },  /* Cardia:          Rat's Tail -> Bahamut  */
    { 11, { 20,     -1, -1 } },  /* Desert Caravan:  buy the Bottle         */
    { 12, { 7,      -1, -1 } },  /* Matoya's Cave:   Crystal -> Herb        */
    { 13, { 10,     -1, -1 } },  /* Dwarf Cave:      TNT -> canal opens     */
    { 14, { 12,     -1, -1 } },  /* Sarda's Cave:    Ruby -> Titan -> Rod   */
};

/* Apply the side effects of completing quest step `st`: vehicles and the
 * Bahamut class change (base class N promotes to N + 6). */
static void quest_apply_effects(const QuestStep *st) {
    uint32_t g = st->grants;
    if (g & QFLAG_HAS_SHIP)    { game.party.vehicle = VEHICLE_SHIP;
                                 set_msg("YOU GOT THE SHIP!"); }
    if (g & QFLAG_HAS_CANOE)   { game.party.vehicle = VEHICLE_CANOE;
                                 set_msg("YOU GOT THE CANOE!"); }
    if (g & QFLAG_HAS_AIRSHIP) { game.party.vehicle = VEHICLE_AIRSHIP;
                                 set_msg("THE AIRSHIP APPEARS!"); }
    if (g & QFLAG_CLASS_CHANGED) {
        for (int i = 0; i < PARTY_SIZE; i++) {
            Hero *h = &game.party.heroes[i];
            if (h->hero_class < CLASS_KNIGHT)
                party_class_change(h, (HeroClass)(h->hero_class
                                 + (CLASS_KNIGHT - CLASS_FIGHTER)));
        }
        set_msg("BAHAMUT GRANTS A NEW POWER!");
    }
}

/* Complete every ready quest step tied to `town_id` (bible Section 5).
 * Called after any successful NPC talk inside a town interior. */
static void quest_town_sync(int town_id) {
    for (size_t m = 0; m < sizeof(QUEST_TOWN_MAP) / sizeof(QUEST_TOWN_MAP[0]); m++) {
        if (QUEST_TOWN_MAP[m].town != town_id) continue;
        for (int s = 0; s < 3 && QUEST_TOWN_MAP[m].steps[s] >= 0; s++) {
            int idx = QUEST_TOWN_MAP[m].steps[s];
            if (quest_step_done(&game.party, idx)) continue;
            if (quest_complete_step(&game.party, idx))
                quest_apply_effects(quest_step(idx));
        }
        return;
    }
}

static void field_try_step(int dx, int dy) {
    if (ui.move_timer > 0) return;

    int nx = world_wrap_x(game.party.world_x + dx);
    int ny = world_wrap_y(game.party.world_y + dy);
    TileType dest = world_tile(ui.world, nx, ny);
    if (!world_can_enter(dest, game.party.vehicle, game.party.quest_flags)) {
        set_msg("YOU CAN'T GO THAT WAY!");
        ui.move_timer = 8;
        return;
    }

    game.party.world_x = nx;
    game.party.world_y = ny;
    ui.move_timer = 10; /* ~6 steps per second */

    field_poison_tick();

    /* Landmark entry: any town/cave in the town table opens its interior. */
    const TownDef *td = town_at(nx, ny);
    if (td != NULL) {
        interior_enter(&ui.interior, td);
        ui.ifx = 0; ui.ify = -1;   /* face into the room */
        ui.itimer = 0;
        game.screen = SCREEN_MAP_INTERIOR;
        ui.mode     = MODE_INTERIOR;
        return;
    }

    /* Story-dungeon entrance (M6): landmark tiles registered in the dungeon
     * table. Towns take priority (checked above), so the NW Castle town at
     * (26,48) still swallows its tile; its dungeon sits at (26,49). */
    const DungeonDef *dd = dungeon_at(nx, ny, game.party.quest_flags);
    if (dd != NULL) {
        int id = dungeon_id_of(dd);
        if (id >= 0) { enter_dungeon(id); return; }
    }

    /* Ryukahn (53,59): the Floater summons the Airship (bible step 18). */
    if (nx == 53 && ny == 59 &&
        (game.party.quest_flags & QFLAG_HAS_FLOATER) &&
        !(game.party.quest_flags & QFLAG_HAS_AIRSHIP) &&
        quest_complete_step(&game.party, 17)) {
        quest_apply_effects(quest_step(17));
        return;
    }

    /* Flavor messages for volcano/tower tiles without a dungeon entry. */
    switch (dest) {
    case TILE_VOLCANO: set_msg("HOT AIR RISES FROM THE CRATER..."); break;
    case TILE_TOWER:   set_msg("A COLD DRAFT BLOWS FROM ABOVE..."); break;
    default: break;
    }

    /* Random encounters on grass/forest/desert/marsh. */
    if (world_encounter_zone(dest) && world_advance_encounter(&ui.enc_counter))
        start_random_battle();
}

static void update_field(void) {
    if (IsKeyPressed(KEY_F1)) game.show_debug = !game.show_debug;

    /* Vehicle cycling (test aid; real vehicles arrive with M6). */
    if (IsKeyPressed(KEY_V)) {
        game.party.vehicle = (VehicleType)((game.party.vehicle + 1) % 4);
        set_msg("VEHICLE: %s", VEHICLE_NAMES[game.party.vehicle]);
    }

    if (IsKeyDown(KEY_LEFT) || IsKeyPressed(KEY_LEFT))   field_try_step(-1,  0);
    if (IsKeyDown(KEY_RIGHT) || IsKeyPressed(KEY_RIGHT)) field_try_step( 1,  0);
    if (IsKeyDown(KEY_UP) || IsKeyPressed(KEY_UP))       field_try_step( 0, -1);
    if (IsKeyDown(KEY_DOWN) || IsKeyPressed(KEY_DOWN))   field_try_step( 0,  1);

    /* Field magic menu (M6): white support spells + EXIT/WARP. */
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
        open_field_spell_menu();

    /* M8: F5 quick-save to the active slot; TAB opens the field menu. */
    if (IsKeyPressed(KEY_F5)) {
        save_game();
        set_msg("GAME SAVED (SLOT %d)", g_save_slot + 1);
    }
    if (IsKeyPressed(KEY_TAB)) open_field_menu();

    if (ui.move_timer > 0) ui.move_timer--;

    /* Whole party KO'd (e.g. by poison) -> game over. */
    bool any_alive = false;
    for (int i = 0; i < PARTY_SIZE; i++)
        if (!(game.party.heroes[i].status & (STATUS_DEAD | STATUS_STONE)))
            any_alive = true;
    if (!any_alive) {
        game.screen = SCREEN_GAME_OVER;
        ui.mode     = MODE_GAME_OVER;
    }
}

static void draw_field(void) {
    /* Camera: 16x15 tiles centered on the party (256x240 canvas). */
    int base_x = game.party.world_x - 8;
    int base_y = game.party.world_y - 7;

    for (int ty = 0; ty < 15; ty++) {
        for (int tx = 0; tx < 16; tx++) {
            int wx = world_wrap_x(base_x + tx);
            int wy = world_wrap_y(base_y + ty);
            render_tile(world_tile(ui.world, wx, wy), tx * TILE_SIZE, ty * TILE_SIZE);
        }
    }

    /* Party on screen: vehicle sprite when riding, leader hero sprite on foot. */
    {
        int px = 8 * TILE_SIZE, py = 7 * TILE_SIZE;
        if (game.party.vehicle != VEHICLE_FOOT) {
            sprites_draw_vehicle(game.party.vehicle, px, py, sprites_anim_frame());
        } else {
            HeroClass lead = CLASS_FIGHTER;
            for (int i = 0; i < PARTY_SIZE; i++)
                if (game.party.heroes[i].hp > 0) { lead = game.party.heroes[i].hero_class; break; }
            sprites_draw_hero(lead, px, py, sprites_anim_frame());
        }
    }

    /* HUD: coordinates, vehicle, gil, per-hero HP. */
    render_ui_box(2, 2, 132, 34);
    char buf[64];
    snprintf(buf, sizeof(buf), "POS %d,%d  %s",
             game.party.world_x, game.party.world_y,
             VEHICLE_NAMES[game.party.vehicle]);
    DrawText(buf, 8, 6, 8, WHITE);
    snprintf(buf, sizeof(buf), "GIL %d", game.party.gil);
    DrawText(buf, 8, 18, 8, (Color){ 255, 220, 80, 255 });
    if (game.show_debug) {
        TileType t = world_tile(ui.world, game.party.world_x, game.party.world_y);
        snprintf(buf, sizeof(buf), "TILE %s ENC %d", render_tile_name(t), ui.enc_counter);
        DrawText(buf, 8, 28, 8, (Color){ 150, 255, 150, 255 });
    }

    render_ui_box(2, 178, 252, 60);
    for (int i = 0; i < PARTY_SIZE; i++) {
        const Hero *h = &game.party.heroes[i];
        int y = 184 + i * 13;
        Color c = (h->status & (STATUS_DEAD | STATUS_STONE))
                    ? (Color){ 120, 120, 120, 255 } : WHITE;
        DrawText(h->name, 8, y, 8, c);
        render_bar(96, y + 1, 90, 7, h->hp, h->max_hp);
        snprintf(buf, sizeof(buf), "%d/%d", h->hp, h->max_hp);
        DrawText(buf, 192, y, 8, c);
    }

    if (ui.msg_timer > 0) {
        ui.msg_timer--;
        render_ui_box(24, 150, 208, 24);
        DrawText(ui.msg, 32, 158, 10, WHITE);
    }
}

/* ---- Interior (town/cave) screen — M5 ---- */

/* Leave the interior back onto the landmark tile (no re-trigger: entry is
 * step-based, and the party stands ON the landmark after exiting). */
static void exit_interior(void) {
    game.screen    = SCREEN_OVERWORLD;
    ui.mode        = MODE_FIELD;
    ui.move_timer  = 10;
}

static void interior_interact(void) {
    InteriorState *st = &ui.interior;
    const TownDef *td = town_def(st->town_id);

    int fx = st->px + ui.ifx;
    int fy = st->py + ui.ify;
    if (fx < 0 || fx >= TOWN_INTERIOR_W || fy < 0 || fy >= TOWN_INTERIOR_H)
        return;
    InteriorTile t = st->tiles[fx][fy];

    if (t == TIT_NPC) {
        if (interior_talk(st, &game.party, fx, fy)) {
            quest_town_sync(st->town_id);  /* M7: town quest beats advance */
            if (st->shop_active) {
                game.screen = SCREEN_SHOP;     ui.mode = MODE_SHOP;
            } else if (st->dialogue_open) {
                game.screen = SCREEN_DIALOGUE; ui.mode = MODE_DIALOGUE;
            }
        }
        return;
    }

    if (t == TIT_INN && td != NULL) {
        if (town_do_inn(&game.party, td->inn_price)) {
            save_game();                    /* the Inn saves (bible Section 4) */
            set_msg("REST WELL... GAME SAVED!");
        } else {
            set_msg("NOT ENOUGH GIL!");
        }
        return;
    }

    if (t == TIT_CLINIC && td != NULL) {
        if (town_do_clinic(&game.party, td->clinic_price))
            set_msg("CARED FOR! STATUS CURED.");
        else
            set_msg("NOT ENOUGH GIL!");
        return;
    }

    if (t == TIT_SHOP) {
        for (int i = 0; i < st->shops.count; i++) {
            const ShopSpot *sp = &st->shops.spots[i];
            if (sp->x == fx && sp->y == fy) {
                shop_open(st, sp->service, sp->spell_level);
                game.screen = SCREEN_SHOP;   ui.mode = MODE_SHOP;
                return;
            }
        }
    }
}

static void update_interior(void) {
    InteriorState *st = &ui.interior;

    if (IsKeyPressed(KEY_F1)) game.show_debug = !game.show_debug;

    /* Movement with pacing (same cadence as the field). */
    if (ui.itimer <= 0) {
        int dx = 0, dy = 0;
        if (IsKeyDown(KEY_LEFT) || IsKeyPressed(KEY_LEFT))        dx = -1;
        else if (IsKeyDown(KEY_RIGHT) || IsKeyPressed(KEY_RIGHT)) dx =  1;
        else if (IsKeyDown(KEY_UP)   || IsKeyPressed(KEY_UP))     dy = -1;
        else if (IsKeyDown(KEY_DOWN) || IsKeyPressed(KEY_DOWN))   dy =  1;
        if (dx || dy) {
            if (interior_move(st, dx, dy)) {
                ui.ifx = dx; ui.ify = dy;
                ui.itimer = 10;
                if (strcmp(st->message, "YOU OPENED A CHEST!") == 0) {
                    game.party.gil += 200;   /* treasure grant (main layer) */
                    set_msg("FOUND 200 GIL!");
                }
                if (interior_at_door(st)) { exit_interior(); return; }
            }
        }
    }
    if (ui.itimer > 0) ui.itimer--;

    /* Confirm: interact with the faced tile. */
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
        interior_interact();
}

/* Interior tile art: 12x12 cells, 20x16 grid -> 240x192 px block. */
static void draw_interior_tile(InteriorTile t, int x, int y, bool underground) {
    Color wall  = underground ? (Color){ 60, 40, 90, 255 }
                              : (Color){ 96, 72, 52, 255 };
    Color floor = underground ? (Color){ 28, 22, 40, 255 }
                              : (Color){ 44, 38, 30, 255 };
    switch (t) {
    case TIT_WALL:   DrawRectangle(x, y, 12, 12, wall); break;
    case TIT_FLOOR:  DrawRectangle(x, y, 12, 12, floor); break;
    case TIT_DOOR:   DrawRectangle(x, y, 12, 12, (Color){ 150, 110, 60, 255 }); break;
    case TIT_INN:    DrawRectangle(x, y, 12, 12, (Color){ 210, 90, 130, 255 }); break;
    case TIT_CLINIC: DrawRectangle(x, y, 12, 12, (Color){ 90, 200, 130, 255 }); break;
    case TIT_SHOP:   DrawRectangle(x, y, 12, 12, (Color){ 210, 185, 70, 255 }); break;
    case TIT_NPC:
        DrawRectangle(x, y, 12, 12, floor);
        render_token(x + 2, y + 2, (Color){ 240, 130, 70, 255 });
        break;
    case TIT_CHEST:
        DrawRectangle(x, y, 12, 12, floor);
        DrawRectangle(x + 2, y + 4, 8, 6, (Color){ 225, 175, 60, 255 });
        break;
    default: break;
    }
}

static void draw_interior(void) {
    const InteriorState *st = &ui.interior;
    const TownDef *td = town_def(st->town_id);

    DrawRectangle(0, 0, 256, 240, (Color){ 10, 8, 14, 255 });

    char buf[64];
    DrawText(td ? td->name : "???", 8, 4, 10, WHITE);
    snprintf(buf, sizeof(buf), "GIL %d", game.party.gil);
    DrawText(buf, 176, 6, 8, (Color){ 255, 220, 80, 255 });

    int ox = 8, oy = 20;
    for (int ty = 0; ty < TOWN_INTERIOR_H; ty++)
        for (int tx = 0; tx < TOWN_INTERIOR_W; tx++)
            draw_interior_tile(st->tiles[tx][ty], ox + tx * 12, oy + ty * 12,
                               td ? td->underground : false);

    /* Party sprite on its tile (16x16 hero art over the 12x12 cell). */
    {
        HeroClass lead = CLASS_FIGHTER;
        for (int i = 0; i < PARTY_SIZE; i++)
            if (game.party.heroes[i].hp > 0) { lead = game.party.heroes[i].hero_class; break; }
        sprites_draw_hero(lead, ox + st->px * 12 - 2, oy + st->py * 12 - 2,
                          sprites_anim_frame());
    }

    DrawText("ARROWS MOVE  ENTER INTERACT  WALK INTO DOOR TO LEAVE",
             12, 216, 8, (Color){ 140, 140, 140, 255 });

    if (st->message[0] != '\0') {
        render_ui_box(24, 176, 208, 22);
        DrawText(st->message, 32, 182, 8, WHITE);
    }
    if (game.show_debug && td) {
        snprintf(buf, sizeof(buf), "TOWN %s (%d,%d) PX %d,%d",
                 td->name, td->wx, td->wy, st->px, st->py);
        DrawText(buf, 8, 228, 8, (Color){ 150, 255, 150, 255 });
    }
}

/* =====================================================================
 * M6 — Field magic (EXIT/WARP + white support), dungeon exploration,
 * and the orb-lighting cutscene.
 * ===================================================================== */

/* Collect field spells any hero can cast right now: white-school support
 * magic plus EXIT/WARP. Deduplicated; returns the count (capped at cap). */
static int field_spell_list(SpellId *out, int cap) {
    int n = 0;
    for (int i = 0; i < PARTY_SIZE; i++) {
        const Hero *h = &game.party.heroes[i];
        if (h->status & (STATUS_DEAD | STATUS_STONE | STATUS_MUTE)) continue;
        for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++) {
            if (h->spell_slots[lv] <= 0) continue;
            for (int s = 0; s < MAX_SPELLS_PER_LV; s++) {
                int sid = h->spells_known[lv][s];
                if (sid == SPELL_NONE) continue;
                const SpellDef *sd = data_get_spell((SpellId)sid);
                if (sd == NULL) continue;
                if (sd->school != SCHOOL_WHITE &&
                    sid != SPELL_EXIT && sid != SPELL_WARP)
                    continue;
                bool dup = false;
                for (int k = 0; k < n; k++)
                    if (out[k] == (SpellId)sid) { dup = true; break; }
                if (!dup && n < cap) out[n++] = (SpellId)sid;
            }
        }
    }
    return n;
}

static void open_field_spell_menu(void) {
    ui.fs_sel          = 0;
    ui.fs_from_dungeon = (ui.mode == MODE_DUNGEON);
    game.screen        = SCREEN_FIELD_SPELLS;
    ui.mode            = MODE_FIELD_SPELLS;
}

/* Return to whichever mode opened the menu (field or dungeon). */
static void close_field_spell_menu(void) {
    if (ui.fs_from_dungeon) {
        game.screen = SCREEN_DUNGEON;
        ui.mode     = MODE_DUNGEON;
    } else {
        game.screen = SCREEN_OVERWORLD;
        ui.mode     = MODE_FIELD;
    }
}

static void update_field_spell_menu(void) {
    SpellId list[12];
    int n = field_spell_list(list, 12);

    if (n == 0) {
        set_msg("NO FIELD MAGIC IS READY...");
        close_field_spell_menu();
        return;
    }

    if (IsKeyPressed(KEY_UP)   && ui.fs_sel > 0)     ui.fs_sel--;
    if (IsKeyPressed(KEY_DOWN) && ui.fs_sel < n - 1) ui.fs_sel++;

    if (IsKeyPressed(KEY_ESCAPE)) { close_field_spell_menu(); return; }

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
        if (ui.fs_sel >= n) ui.fs_sel = n - 1;
        SpellId sp = list[ui.fs_sel];
        const SpellDef *sd = data_get_spell(sp);

        if (!party_cast_field(&game.party, sp, 0)) {
            set_msg("THE SPELL FAILS...");
        } else if (sp == SPELL_EXIT) {
            if (ui.fs_from_dungeon) {
                dungeon_cast_exit(&ui.ds);
                game.screen   = SCREEN_OVERWORLD;
                ui.mode       = MODE_FIELD;
                ui.move_timer = 10;
                set_msg("YOU LEAVE THE DUNGEON.");
                return; /* mode switch already closed the menu */
            }
            set_msg("EXIT DOES NOTHING OUT HERE.");
        } else if (sp == SPELL_WARP) {
            if (ui.fs_from_dungeon) {
                if (dungeon_cast_warp(&ui.ds)) set_msg("YOU WARP UP ONE FLOOR!");
                else                           set_msg("YOU ARE ON THE TOP FLOOR.");
            } else {
                set_msg("WARP DOES NOTHING OUT HERE.");
            }
        } else {
            set_msg("%s!", sd ? sd->name : "MAGIC");
        }
        close_field_spell_menu();
    }
}

static void draw_field_spell_menu(void) {
    DrawRectangle(0, 0, 256, 240, (Color){ 8, 8, 24, 255 });
    DrawText("FIELD MAGIC", 84, 12, 14, YELLOW);

    SpellId list[12];
    int n = field_spell_list(list, 12);
    if (n == 0) {
        DrawText("NO FIELD MAGIC IS READY...", 44, 100, 10, WHITE);
        DrawText("PRESS ENTER", 84, 200, 8, (Color){ 140, 140, 140, 255 });
        return;
    }

    render_ui_box(24, 36, 208, 36 + n * 12);
    for (int k = 0; k < n; k++) {
        const SpellDef *sd = data_get_spell(list[k]);
        bool sel = (k == ui.fs_sel);
        DrawText(sd ? sd->name : "???", 44, 48 + k * 12, 10, sel ? YELLOW : WHITE);
        if (sel) DrawText(">", 30, 48 + k * 12, 10, YELLOW);
    }
    DrawText("UP/DOWN SELECT  ENTER CAST  ESC BACK", 30, 220, 8,
             (Color){ 140, 140, 140, 255 });
}

/* =====================================================================
 * M8 — Field party menu (ITEM / MAGIC / WEAPON / ARMOR / STATUS /
 * ORDER / KEY ITEMS / ORB STATUS / MAP). Presentation only; the core
 * logic lives in core_party / core_data / core_save.
 * ===================================================================== */

static const struct { uint32_t flag; ItemId item; } KEY_ITEM_TABLE[] = {
    { QFLAG_HAS_LUTE,       ITEM_LUTE },
    { QFLAG_HAS_CROWN,      ITEM_CROWN },
    { QFLAG_HAS_CRYSTAL,    ITEM_CRYSTAL },
    { QFLAG_HAS_HERB,       ITEM_HERB },
    { QFLAG_HAS_MYSTIC_KEY, ITEM_MYSTIC_KEY },
    { QFLAG_HAS_TNT,        ITEM_TNT },
    { QFLAG_HAS_RUBY,       ITEM_RUBY },
    { QFLAG_HAS_ROD,        ITEM_ROD },
    { QFLAG_HAS_FLOATER,    ITEM_FLOATER },
    { QFLAG_HAS_RAT_TAIL,   ITEM_RAT_TAIL },
    { QFLAG_HAS_BOTTLE,     ITEM_BOTTLE },
    { QFLAG_HAS_OXYALE,     ITEM_OXYALE },
    { QFLAG_HAS_SLAB,       ITEM_SLAB },
    { QFLAG_HAS_CHIME,      ITEM_CHIME },
    { QFLAG_HAS_CUBE,       ITEM_CUBE }
};

/* One color per overworld tile type, for the mini-map viewer. */
static const Color TILE_COLORS[13] = {
    {  24,  64, 160, 255 }, /* OCEAN */
    {  48, 120, 220, 255 }, /* RIVER */
    {  40, 140,  48, 255 }, /* GRASS */
    {  16,  88,  32, 255 }, /* FOREST */
    { 216, 192, 112, 255 }, /* DESERT */
    {  72, 112,  72, 255 }, /* MARSH */
    { 128, 112,  96, 255 }, /* MOUNTAIN */
    { 160, 128,  64, 255 }, /* BRIDGE */
    {  96,  96, 128, 255 }, /* CANAL BLOCKED */
    { 232, 232, 232, 255 }, /* TOWN */
    { 200,  48,  48, 255 }, /* CASTLE */
    {  64,  48,  40, 255 }, /* CAVE */
    { 224,  96,  32, 255 }  /* VOLCANO / TOWER */
};

static void open_field_menu(void) {
    ui.fm_sel   = 0;
    ui.fm_stage = 0;
    ui.fm_hero  = 0;
    ui.fm_item  = 0;
    game.screen = SCREEN_PARTY_MENU;
    ui.mode     = MODE_FIELD_MENU;
}

static void field_menu_back(void) {
    ui.fm_stage = 0;
    game.screen = SCREEN_OVERWORLD;
    ui.mode     = MODE_FIELD;
}

/* TENT / CABIN / HOUSE heal the WHOLE party and save; single-target
 * consumables drop to a hero-choice stage (fm_stage 2). */
static void field_use_consumable(int idx) {
    ItemId item = (ItemId)((int)ITEM_HEAL_POTION + idx);
    const ItemDef *it = data_get_item(item);

    if (game.party.consumables[idx] <= 0) {
        set_msg("NONE LEFT...");
        return;
    }
    if (it->save) {
        for (int h = 0; h < PARTY_SIZE; h++)
            party_use_item(&game.party, item, h);
        save_game();
        set_msg("%s USE! THE PARTY IS RESTORED.", it->name);
        field_menu_back();
        return;
    }
    ui.fm_item  = idx;
    ui.fm_stage = 2;
}

static void field_apply_target_item(void) {
    ItemId item = (ItemId)((int)ITEM_HEAL_POTION + ui.fm_item);
    if (!party_use_item(&game.party, item, ui.fm_hero)) {
        set_msg("IT HAS NO EFFECT...");
        return;
    }
    const ItemDef *it = data_get_item(item);
    set_msg("%s USED!", it ? it->name : "ITEM");
    field_menu_back();
}

static void update_field_menu(void) {
    switch (ui.fm_stage) {
    case 0: /* main menu */
        if (IsKeyPressed(KEY_UP))   ui.fm_sel = (ui.fm_sel + 8) % 9;
        if (IsKeyPressed(KEY_DOWN)) ui.fm_sel = (ui.fm_sel + 1) % 9;
        if (IsKeyPressed(KEY_ESCAPE)) { field_menu_back(); return; }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
            switch (ui.fm_sel) {
            case 0: ui.fm_stage = 1; break;                    /* ITEM */
            case 1: open_field_spell_menu(); break;            /* MAGIC */
            case 2: ui.fm_stage = 3; break;                    /* WEAPON */
            case 3: ui.fm_stage = 4; break;                    /* ARMOR */
            case 4: ui.fm_stage = 5; ui.fm_hero = 0; break;    /* STATUS */
            case 5: ui.fm_stage = 6; break;                    /* ORDER */
            case 6: ui.fm_stage = 7; break;                    /* KEY ITEMS */
            case 7: ui.fm_stage = 8; break;                    /* ORB STATUS */
            case 8: ui.fm_stage = 9; break;                    /* MAP */
            }
        }
        break;

    case 1: /* consumable list */
        if (IsKeyPressed(KEY_UP))   ui.fm_sel = (ui.fm_sel + 5) % 6;
        if (IsKeyPressed(KEY_DOWN)) ui.fm_sel = (ui.fm_sel + 1) % 6;
        if (IsKeyPressed(KEY_ESCAPE)) { ui.fm_stage = 0; ui.fm_sel = 0; return; }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
            field_use_consumable(ui.fm_sel);
        break;

    case 2: /* single-target hero choice */
        if (IsKeyPressed(KEY_UP))   ui.fm_hero = (ui.fm_hero + 3) % 4;
        if (IsKeyPressed(KEY_DOWN)) ui.fm_hero = (ui.fm_hero + 1) % 4;
        if (IsKeyPressed(KEY_ESCAPE)) { ui.fm_stage = 1; return; }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
            field_apply_target_item();
        break;

    case 5: /* STATUS: flip through heroes */
        if (IsKeyPressed(KEY_UP))   ui.fm_hero = (ui.fm_hero + 3) % 4;
        if (IsKeyPressed(KEY_DOWN)) ui.fm_hero = (ui.fm_hero + 1) % 4;
        if (IsKeyPressed(KEY_ESCAPE)) { ui.fm_stage = 0; return; }
        break;

    case 6: /* ORDER: swap the selected hero with a neighbor */
        if (IsKeyPressed(KEY_UP))   ui.fm_hero = (ui.fm_hero + 3) % 4;
        if (IsKeyPressed(KEY_DOWN)) ui.fm_hero = (ui.fm_hero + 1) % 4;
        if (IsKeyPressed(KEY_ESCAPE)) { ui.fm_stage = 0; return; }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
            int a = ui.fm_hero;
            int b = (a > 0) ? a - 1 : a + 1; /* bounce at the ends */
            Hero tmp = game.party.heroes[a];
            game.party.heroes[a] = game.party.heroes[b];
            game.party.heroes[b] = tmp;
            ui.fm_hero = b;
        }
        break;

    default: /* 3 WEAPON, 4 ARMOR, 7 KEYS, 8 ORBS, 9 MAP: read-only */
        if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER) ||
            IsKeyPressed(KEY_SPACE)) {
            ui.fm_stage = 0;
        }
        break;
    }
}

static void draw_field_menu(void) {
    DrawRectangle(0, 0, 256, 240, (Color){ 8, 8, 24, 255 });
    char buf[96];

    switch (ui.fm_stage) {
    case 0: {
        static const char *entries[9] = {
            "ITEM", "MAGIC", "WEAPON", "ARMOR", "STATUS",
            "ORDER", "KEY ITEMS", "ORB STATUS", "MAP"
        };
        DrawText("PARTY MENU", 88, 14, 14, YELLOW);
        render_ui_box(48, 40, 160, 9 * 16 + 8);
        for (int i = 0; i < 9; i++) {
            int y = 50 + i * 16;
            bool sel = (i == ui.fm_sel);
            DrawText(entries[i], 68, y, 11, sel ? YELLOW : WHITE);
            if (sel) DrawText(">", 56, y, 11, YELLOW);
        }
        DrawText("UP/DOWN SELECT  ESC CLOSE  F5 SAVE", 40, 216, 8,
                 (Color){ 140, 140, 140, 255 });
        break;
    }

    case 1: {
        DrawText("ITEMS", 104, 14, 14, YELLOW);
        render_ui_box(40, 40, 176, 6 * 16 + 8);
        for (int i = 0; i < 6; i++) {
            int y = 50 + i * 16;
            bool sel = (i == ui.fm_sel);
            int cnt = game.party.consumables[i];
            snprintf(buf, sizeof buf, "%-8s %2d", CONSUMABLE_NAMES[i], cnt);
            DrawText(buf, 60, y, 11, sel ? YELLOW : (cnt > 0 ? WHITE : (Color){ 110, 110, 110, 255 }));
            if (sel) DrawText(">", 48, y, 11, YELLOW);
        }
        DrawText("TENT/CABIN/HOUSE HEAL ALL + SAVE", 40, 176, 8,
                 (Color){ 140, 140, 140, 255 });
        DrawText("ESC BACK", 96, 216, 8, (Color){ 140, 140, 140, 255 });
        break;
    }

    case 2: {
        DrawText("USE ON WHOM?", 80, 14, 14, YELLOW);
        render_ui_box(48, 40, 160, 4 * 20 + 8);
        for (int i = 0; i < PARTY_SIZE; i++) {
            const Hero *h = &game.party.heroes[i];
            int y = 50 + i * 20;
            bool sel = (i == ui.fm_hero);
            bool dead = (h->status & (STATUS_DEAD | STATUS_STONE)) != 0;
            Color c = dead ? (Color){ 110, 110, 110, 255 } : WHITE;
            snprintf(buf, sizeof buf, "%-12s %d/%d", h->name, h->hp, h->max_hp);
            DrawText(buf, 68, y, 10, sel ? YELLOW : c);
            if (sel) DrawText(">", 56, y, 10, YELLOW);
        }
        DrawText("ENTER USE  ESC BACK", 72, 150, 8, (Color){ 140, 140, 140, 255 });
        break;
    }

    case 3: case 4: {
        bool weapons = (ui.fm_stage == 3);
        DrawText(weapons ? "WEAPONS" : "ARMOR", 96, 14, 14, YELLOW);
        render_ui_box(24, 40, 208, 4 * 24 + 8);
        for (int i = 0; i < PARTY_SIZE; i++) {
            const Hero *h = &game.party.heroes[i];
            int y = 50 + i * 24;
            int id = weapons ? h->weapon_id : h->armor_id;
            const ItemDef *it = (id >= 0) ? data_get_item((ItemId)id) : NULL;
            DrawText(h->name, 36, y, 10, WHITE);
            DrawText(it ? it->name : "NONE", 36, y + 11, 9,
                     it ? (Color){ 150, 255, 150, 255 } : (Color){ 110, 110, 110, 255 });
        }
        DrawText("ESC BACK", 96, 170, 8, (Color){ 140, 140, 140, 255 });
        break;
    }

    case 5: {
        const Hero *h = &game.party.heroes[ui.fm_hero];
        DrawText("STATUS", 100, 10, 14, YELLOW);
        render_ui_box(16, 32, 224, 176);
        DrawText(h->name, 28, 40, 12, YELLOW);
        snprintf(buf, sizeof buf, "%s  LV %d", CLASS_NAMES[h->hero_class], h->level);
        DrawText(buf, 28, 56, 10, WHITE);
        snprintf(buf, sizeof buf, "HP %d/%d   GIL %d", h->hp, h->max_hp, game.party.gil);
        DrawText(buf, 28, 70, 10, WHITE);
        snprintf(buf, sizeof buf, "STR %d  AGI %d  INT %d  VIT %d  LCK %d",
                 h->str, h->agi, h->intel, h->vit, h->luck);
        DrawText(buf, 28, 86, 9, WHITE);
        snprintf(buf, sizeof buf, "HIT %d  MDEF %d", h->base_hit, h->base_mdef);
        DrawText(buf, 28, 98, 9, WHITE);

        uint32_t bad = h->status & (STATUS_POISON | STATUS_DEAD | STATUS_STONE |
                                    STATUS_SLEEP | STATUS_STUN | STATUS_CONF |
                                    STATUS_MUTE);
        snprintf(buf, sizeof buf, "STATE: %s", bad ? "AFFLICTED" : "OK");
        DrawText(buf, 28, 112, 9, bad ? (Color){ 255, 120, 120, 255 }
                                      : (Color){ 150, 255, 150, 255 });

        DrawText("SPELLS", 28, 128, 10, YELLOW);
        int y = 142;
        for (int lv = 0; lv < MAX_SPELL_LEVELS && y < 196; lv++) {
            if (h->spell_slots_max[lv] <= 0) continue;
            for (int s = 0; s < MAX_SPELLS_PER_LV; s++) {
                int sid = h->spells_known[lv][s];
                if (sid == SPELL_NONE) continue;
                const SpellDef *sd = data_get_spell((SpellId)sid);
                snprintf(buf, sizeof buf, "L%d %-10s %d/%d", lv + 1,
                         sd ? sd->name : "?", h->spell_slots[lv], h->spell_slots_max[lv]);
                DrawText(buf, 28, y, 8, h->spell_slots[lv] > 0 ? WHITE
                                                              : (Color){ 110, 110, 110, 255 });
                y += 10;
                if (y >= 196) break;
            }
        }
        DrawText("UP/DOWN HERO  ESC BACK", 56, 216, 8, (Color){ 140, 140, 140, 255 });
        break;
    }

    case 6: {
        DrawText("ORDER", 104, 14, 14, YELLOW);
        render_ui_box(48, 40, 160, 4 * 20 + 8);
        for (int i = 0; i < PARTY_SIZE; i++) {
            const Hero *h = &game.party.heroes[i];
            int y = 50 + i * 20;
            bool sel = (i == ui.fm_hero);
            bool dead = (h->status & (STATUS_DEAD | STATUS_STONE)) != 0;
            snprintf(buf, sizeof buf, "%d. %-12s %d/%d", i + 1, h->name, h->hp, h->max_hp);
            DrawText(buf, 68, y, 10, sel ? YELLOW
                             : (dead ? (Color){ 110, 110, 110, 255 } : WHITE));
            if (sel) DrawText(">", 56, y, 10, YELLOW);
        }
        DrawText("ENTER SWAP WITH NEIGHBOR", 56, 150, 8, (Color){ 140, 140, 140, 255 });
        DrawText("ESC BACK", 96, 216, 8, (Color){ 140, 140, 140, 255 });
        break;
    }

    case 7: {
        DrawText("KEY ITEMS", 84, 14, 14, YELLOW);
        render_ui_box(40, 36, 176, 15 * 12 + 8);
        for (int i = 0; i < 15; i++) {
            int y = 44 + i * 12;
            bool has = (game.party.quest_flags & KEY_ITEM_TABLE[i].flag) != 0;
            const ItemDef *it = data_get_item(KEY_ITEM_TABLE[i].item);
            snprintf(buf, sizeof buf, "%s", has && it ? it->name : "???");
            DrawText(buf, 60, y, 9, has ? WHITE : (Color){ 100, 100, 100, 255 });
        }
        DrawText("ESC BACK", 96, 224, 8, (Color){ 140, 140, 140, 255 });
        break;
    }

    case 8: {
        DrawText("ORB STATUS", 80, 14, 14, YELLOW);
        static const struct { uint32_t flag; const char *name; } ORBS[4] = {
            { QFLAG_ORB_EARTH, "EARTH ORB" },
            { QFLAG_ORB_FIRE,  "FIRE ORB"  },
            { QFLAG_ORB_WATER, "WATER ORB" },
            { QFLAG_ORB_WIND,  "WIND ORB"  }
        };
        render_ui_box(56, 44, 144, 4 * 24 + 8);
        for (int i = 0; i < 4; i++) {
            int y = 54 + i * 24;
            bool lit = (game.party.quest_flags & ORBS[i].flag) != 0;
            DrawRectangle(68, y, 16, 16, lit ? (Color){ 255, 220, 80, 255 }
                                             : (Color){ 40, 40, 60, 255 });
            DrawRectangleLinesEx((Rectangle){ 68, y, 16, 16 }, 1.0f, WHITE);
            DrawText(ORBS[i].name, 96, y + 4, 10, lit ? YELLOW : (Color){ 110, 110, 110, 255 });
        }
        DrawText("ESC BACK", 96, 170, 8, (Color){ 140, 140, 140, 255 });
        break;
    }

    default: { /* 9: MAP — whole 64x64 world scaled 3x into a 192x192 box */
        DrawText("WORLD MAP", 88, 8, 12, YELLOW);
        int ox = 32, oy = 26;
        for (int y = 0; y < 64; y++) {
            for (int x = 0; x < 64; x++) {
                TileType t = world_tile(ui.world, x, y);
                Color c = TILE_COLORS[t < 13 ? t : 12];
                DrawRectangle(ox + x * 3, oy + y * 3, 3, 3, c);
            }
        }
        DrawRectangle(ox + game.party.world_x * 3 - 1, oy + game.party.world_y * 3 - 1,
                      5, 5, YELLOW);
        DrawRectangleLinesEx((Rectangle){ ox - 1, oy - 1, 194, 194 }, 1.0f, WHITE);
        snprintf(buf, sizeof buf, "POS %d,%d  ESC BACK",
                 game.party.world_x, game.party.world_y);
        DrawText(buf, 72, 224, 8, (Color){ 140, 140, 140, 255 });
        break;
    }
    }

    if (ui.msg_timer > 0) {
        render_ui_box(24, 190, 208, 22);
        DrawText(ui.msg, 32, 196, 8, WHITE);
    }
}

/* ---- Dungeon exploration ---- */

static void start_boss_battle(BossId boss) {
    battle_start_boss(&ui.bs, boss, NULL, 0);
    game.screen   = SCREEN_BATTLE;
    ui.mode       = MODE_BATTLE;
    ui.bu_hero    = 0;
    ui.bu_stage   = 0;
    ui.bu_menu    = 0;
    ui.bu_sel     = 0;
    ui.bu_timer   = 0;
    ui.bu_spell   = SPELL_NONE;
    ui.bu_spell_party = false;
    ui.bu_from_dungeon = true;
    ui.bu_victory = false;
    fx_reset();
    ui.bu_flash = 24; /* M11: white screen-flash into battle */
}

static void update_dungeon(void) {
    if (IsKeyPressed(KEY_F1)) game.show_debug = !game.show_debug;

    if (ui.msg_timer > 0) ui.msg_timer--;

    if (ui.dtimer <= 0) {
        int dx = 0, dy = 0;
        if (IsKeyDown(KEY_LEFT) || IsKeyPressed(KEY_LEFT))        dx = -1;
        else if (IsKeyDown(KEY_RIGHT) || IsKeyPressed(KEY_RIGHT)) dx =  1;
        else if (IsKeyDown(KEY_UP)   || IsKeyPressed(KEY_UP))     dy = -1;
        else if (IsKeyDown(KEY_DOWN) || IsKeyPressed(KEY_DOWN))   dy =  1;
        if (dx || dy) {
            BossId boss = BOSS_NONE;
            if (dungeon_move(&ui.ds, dx, dy, &game.party, &boss)) {
                ui.dtimer = 10;
                if (ui.ds.message[0] != '\0') {
                    set_msg("%s", ui.ds.message);
                    if (strstr(ui.ds.message, "CHEST")) audio_play_sfx(SFX_CHEST);
                    else                                audio_play_sfx(SFX_BLIP);
                }
                if (boss != BOSS_NONE) { start_boss_battle(boss); return; }
            }
        }
    }
    if (ui.dtimer > 0) ui.dtimer--;

    /* Confirm: on the entrance tile, leave; elsewhere, open field magic. */
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
        if (ui.ds.tiles[ui.ds.py][ui.ds.px] == DT_EXIT) {
            audio_play_sfx(SFX_CONFIRM);
            dungeon_cast_exit(&ui.ds);
            game.screen   = SCREEN_OVERWORLD;
            ui.mode       = MODE_FIELD;
            ui.move_timer = 10;
            set_msg("YOU LEAVE THE DUNGEON.");
        } else {
            open_field_spell_menu();
        }
    }
}

/* Theme colors per dungeon kind: [wall, floor, accent]. */
static const Color DUNGEON_THEME[6][3] = {
    { { 70, 58, 48, 255 }, { 34, 28, 24, 255 }, { 150, 120, 90, 255 } },  /* cave */
    { { 96, 88, 70, 255 }, { 52, 48, 40, 255 }, { 200, 180, 120, 255 } }, /* temple */
    { { 120, 44, 30, 255 }, { 60, 24, 18, 255 }, { 255, 140, 60, 255 } }, /* volcano */
    { { 70, 76, 110, 255 }, { 36, 40, 60, 255 }, { 160, 170, 220, 255 } },/* tower */
    { { 88, 88, 96, 255 }, { 48, 48, 54, 255 }, { 180, 180, 190, 255 } }, /* castle */
    { { 40, 90, 96, 255 }, { 22, 48, 52, 255 }, { 120, 220, 220, 255 } }  /* shrine */
};

static void draw_dungeon_tile(DungeonTile t, int x, int y, int kind) {
    Color wall   = DUNGEON_THEME[kind][0];
    Color floor  = DUNGEON_THEME[kind][1];
    Color accent = DUNGEON_THEME[kind][2];

    switch (t) {
    case DT_WALL:
        DrawRectangle(x, y, 10, 10, wall);
        break;
    case DT_FLOOR:
        DrawRectangle(x, y, 10, 10, floor);
        break;
    case DT_DOOR:
        DrawRectangle(x, y, 10, 10, floor);
        DrawRectangle(x + 2, y + 1, 6, 8, accent);
        break;
    case DT_LOCKED_DOOR:
        DrawRectangle(x, y, 10, 10, floor);
        DrawRectangle(x + 2, y + 1, 6, 8, (Color){ 200, 60, 60, 255 });
        DrawRectangle(x + 4, y + 4, 2, 3, (Color){ 255, 220, 80, 255 });
        break;
    case DT_CHEST:
        DrawRectangle(x, y, 10, 10, floor);
        DrawRectangle(x + 1, y + 3, 8, 6, (Color){ 225, 175, 60, 255 });
        DrawRectangle(x + 1, y + 5, 8, 1, (Color){ 120, 90, 30, 255 });
        break;
    case DT_BOSS:
    case DT_BOSS2:
        DrawRectangle(x, y, 10, 10, floor);
        DrawRectangle(x + 1, y + 1, 8, 8, (Color){ 200, 40, 40, 255 });
        break;
    case DT_ORB: {
        DrawRectangle(x, y, 10, 10, floor);
        Color oc = ui.ds.orb_lit ? (Color){ 120, 220, 255, 255 }
                                 : (Color){ 90, 90, 110, 255 };
        DrawCircle(x + 5, y + 5, 3, oc);
        break;
    }
    case DT_STAIRS_UP:
    case DT_STAIRS_DOWN:
        DrawRectangle(x, y, 10, 10, floor);
        DrawRectangle(x + 2, y + 2, 6, 6, accent);
        DrawRectangle(x + 4, y + 4, 2, 2, (Color){ 20, 20, 20, 255 });
        break;
    case DT_EXIT:
        DrawRectangle(x, y, 10, 10, floor);
        DrawRectangle(x + 1, y + 1, 8, 8, (Color){ 60, 160, 90, 255 });
        break;
    default:
        DrawRectangle(x, y, 10, 10, floor);
        break;
    }
}

static void draw_dungeon(void) {
    const DungeonState *ds = &ui.ds;
    const DungeonDef *dd = dungeon_def(ds->def_id);
    int kind = dd ? (int)dd->kind : 0;

    DrawRectangle(0, 0, 256, 240, (Color){ 6, 6, 10, 255 });

    /* Dungeon grid centered: 24x10 tiles at 10px -> 240x100 block. */
    int ox = 8, oy = 22;
    for (int ty = 0; ty < DUNGEON_H; ty++)
        for (int tx = 0; tx < DUNGEON_W; tx++)
            draw_dungeon_tile(ds->tiles[ty][tx], ox + tx * 10, oy + ty * 10, kind);

    /* Party sprite (16x16 hero art over the 10x10 cell). */
    {
        HeroClass lead = CLASS_FIGHTER;
        for (int i = 0; i < PARTY_SIZE; i++)
            if (game.party.heroes[i].hp > 0) { lead = game.party.heroes[i].hero_class; break; }
        sprites_draw_hero(lead, ox + ds->px * 10 - 3, oy + ds->py * 10 - 3,
                          sprites_anim_frame());
    }

    /* HUD: name, floor, gil. */
    char buf[64];
    DrawText(dd ? dd->name : "DUNGEON", 8, 4, 10, WHITE);
    snprintf(buf, sizeof(buf), "B%dF", ds->floor + 1);
    DrawText(buf, 200, 6, 8, YELLOW);
    snprintf(buf, sizeof(buf), "GIL %d", game.party.gil);
    DrawText(buf, 8, 14, 8, (Color){ 255, 220, 80, 255 });

    DrawText("ARROWS MOVE  ENTER: EXIT TILE LEAVES / ELSE FIELD MAGIC",
             8, 226, 8, (Color){ 140, 140, 140, 255 });

    if (ui.msg_timer > 0 && ui.msg[0] != '\0') {
        render_ui_box(16, 196, 224, 24);
        DrawText(ui.msg, 24, 204, 8, WHITE);
    }
    if (game.show_debug && dd) {
        snprintf(buf, sizeof(buf), "DUNGEON %s PX %d,%d FLOOR %d",
                 dd->name, ds->px, ds->py, ds->floor);
        DrawText(buf, 8, 216, 8, (Color){ 150, 255, 150, 255 });
    }
}

/* ---- Orb-lighting cutscene ---- */

static void update_orb(void) {
    if (ui.orb_timer > 0) { ui.orb_timer--; return; }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        ui.orb_timer < -240) {
        game.screen = SCREEN_DUNGEON;
        ui.mode     = MODE_DUNGEON;
        ui.dtimer   = 0;
        return;
    }
    ui.orb_timer--; /* keeps counting so the auto-advance timeout fires */
}

static void draw_orb(void) {
    DrawRectangle(0, 0, 256, 240, BLACK);

    /* Pulsing orb of light. */
    int r = 20 + (ui.orb_timer / 6) % 12;
    DrawCircle(128, 96, r + 8, (Color){ 30, 60, 90, 255 });
    DrawCircle(128, 96, r,     (Color){ 120, 200, 255, 255 });
    DrawCircle(128, 96, r / 2, WHITE);

    DrawText("AN ORB GLOWS WITH LIGHT...", 44, 150, 12, (Color){ 160, 220, 255, 255 });
    DrawText("THE LIGHT OF THE ORB SHINES FORTH", 30, 172, 8, WHITE);
    if (ui.orb_timer <= 0)
        DrawText("PRESS ENTER", 88, 208, 10, (Color){ 140, 140, 140, 255 });
}

/* ---- Dialogue screen — M5 ---- */

static void update_dialogue(void) {
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
        interior_dialogue_close(&ui.interior);
        game.screen = SCREEN_MAP_INTERIOR;
        ui.mode     = MODE_INTERIOR;
    }
}

static void draw_dialogue(void) {
    draw_interior();   /* the room stays visible behind the box */
    const InteriorState *st = &ui.interior;

    render_ui_box(16, 150, 224, 56);
    const Npc *n = (st->npc_talk >= 0 && st->npc_talk < st->npc_count)
                   ? &st->npcs[st->npc_talk] : NULL;
    DrawText(n ? "NPC" : "???", 24, 156, 8, (Color){ 255, 220, 80, 255 });
    DrawText(st->dialogue_text, 24, 170, 8, WHITE);
    DrawText("PRESS ENTER", 156, 196, 8, (Color){ 140, 140, 140, 255 });
}

/* ---- Shop screen — M5 ---- */

static int shop_consumable_count(void) {
    int n = 0;
    for (int i = 0; i < 6; i++)
        if (game.party.consumables[i] > 0) n++;
    return n;
}

static void update_shop(void) {
    InteriorState *st = &ui.interior;

    if (IsKeyPressed(KEY_ESCAPE)) {
        shop_close(st);
        game.screen = SCREEN_MAP_INTERIOR;
        ui.mode     = MODE_INTERIOR;
        return;
    }

    /* Toggle buy/sell with TAB (or X). */
    if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_X)) {
        st->shop_mode = 1 - st->shop_mode;
        st->shop_sel      = 0;
        ui.shop_sell_sel  = 0;
        st->message[0]    = '\0';
        return;
    }

    if (st->shop_mode == 0) {
        int n = shop_offer_count(st);
        if (IsKeyPressed(KEY_UP)   && st->shop_sel > 0)   st->shop_sel--;
        if (IsKeyPressed(KEY_DOWN) && st->shop_sel < n-1) st->shop_sel++;
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
            if (n > 0) shop_buy(st, &game.party, st->shop_sel);
        }
    } else {
        int n = shop_consumable_count();
        if (IsKeyPressed(KEY_UP)   && st->shop_sel > 0)   st->shop_sel--;
        if (IsKeyPressed(KEY_DOWN) && st->shop_sel < n-1) st->shop_sel++;
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
            if (n > 0) {
                /* Map the selected list row back to its consumable index. */
                int seen = 0;
                for (int i = 0; i < 6; i++) {
                    if (game.party.consumables[i] <= 0) continue;
                    if (seen == ui.shop_sell_sel) {
                        shop_sell(st, &game.party, ITEM_HEAL_POTION + i);
                        break;
                    }
                    seen++;
                }
            }
        }
    }
}

static const char *shop_title(const InteriorState *st) {
    static char buf[64];
    const TownDef *td = town_def(st->town_id);
    const char *town = td ? td->name : "???";
    switch (st->shop_service) {
    case SRV_ITEM:   snprintf(buf, sizeof(buf), "%s ITEM SHOP", town); break;
    case SRV_WEAPON: snprintf(buf, sizeof(buf), "%s GEAR SHOP", town); break;
    case SRV_MAGIC:  snprintf(buf, sizeof(buf), "%s MAGIC LV%d",
                              town, st->shop_spell_level); break;
    default:         snprintf(buf, sizeof(buf), "%s SHOP", town); break;
    }
    return buf;
}

static void draw_shop(void) {
    const InteriorState *st = &ui.interior;
    char buf[64];

    DrawRectangle(0, 0, 256, 240, (Color){ 12, 10, 18, 255 });
    DrawText(shop_title(st), 8, 4, 10, WHITE);
    snprintf(buf, sizeof(buf), "GIL %d", game.party.gil);
    DrawText(buf, 176, 6, 8, (Color){ 255, 220, 80, 255 });

    render_ui_box(8, 20, 240, 176);

    if (st->shop_mode == 0) {
        int n = shop_offer_count(st);
        /* Scroll window of 8 offers centered on the selection. */
        int view = st->shop_sel - 3;
        if (view > n - 8) view = n - 8;
        if (view < 0) view = 0;
        for (int row = 0; row < 8; row++) {
            int i = view + row;
            if (i >= n) break;
            const char *nm = shop_offer_name(st, i);
            int price = shop_offer_price(st, i);
            bool sel = (i == st->shop_sel);
            if (sel) DrawRectangle(12, 26 + row * 20, 232, 18,
                                   (Color){ 0, 0, 72, 255 });
            DrawText(nm ? nm : "?", 16, 28 + row * 20, 8, sel ? YELLOW : WHITE);
            snprintf(buf, sizeof(buf), "%d G", price);
            DrawText(buf, 208, 28 + row * 20, 8,
                     (game.party.gil >= price) ? (Color){ 160, 220, 160, 255 }
                                               : (Color){ 220, 120, 120, 255 });
        }
        DrawText("BUY MODE - ENTER BUY  TAB SELL  ESC LEAVE", 12, 202, 8,
                 (Color){ 140, 140, 140, 255 });
    } else {
        int seen = 0;
        for (int i = 0; i < 6 && seen < 8; i++) {
            int cnt = game.party.consumables[i];
            if (cnt <= 0) continue;
            bool sel = (seen == ui.shop_sell_sel);
            if (sel) DrawRectangle(12, 26 + seen * 20, 232, 18,
                                   (Color){ 0, 0, 72, 255 });
            snprintf(buf, sizeof(buf), "%s x%d", CONSUMABLE_NAMES[i], cnt);
            DrawText(buf, 16, 28 + seen * 20, 8, sel ? YELLOW : WHITE);
            snprintf(buf, sizeof(buf), "%d G",
                     data_get_item((ItemId)(ITEM_HEAL_POTION + i))->price / 2);
            DrawText(buf, 208, 28 + seen * 20, 8, (Color){ 160, 220, 160, 255 });
            seen++;
        }
        if (seen == 0)
            DrawText("NOTHING TO SELL", 88, 100, 10,
                     (Color){ 140, 140, 140, 255 });
        DrawText("SELL MODE - ENTER SELL  TAB BUY  ESC LEAVE", 12, 202, 8,
                 (Color){ 140, 140, 140, 255 });
    }

    if (st->message[0] != '\0') {
        render_ui_box(24, 210, 208, 20);
        DrawText(st->message, 32, 215, 8, WHITE);
    }
}

/* ---- Battle screen ---- */

static bool hero_wants_spell_target_hero(const SpellDef *sd) {
    return sd->heals || sd->cures_status ||
           (sd->effect == STATUS_NONE && sd->accuracy == 0);
}

/* Queue a command for the current hero and advance to the next hero. */
static void battle_queue_current(void) {
    ui.bu_hero++;
    ui.bu_stage = 0;
    ui.bu_menu  = 0;
    ui.bu_sel   = 0;
}

static void update_battle(void) {
    fx_tick(); /* M11: juice timers run every frame */
    switch (ui.bu_stage) {
    case 0: /* main menu */ {
        const Hero *h = &game.party.heroes[ui.bu_hero];
        if (h->status & (STATUS_DEAD | STATUS_STONE)) {
            /* KO'd heroes act automatically (no command). */
            ui.bs.cmds[ui.bu_hero].action = BACT_NONE;
            battle_queue_current();
            return;
        }
        if (IsKeyPressed(KEY_UP) && ui.bu_menu > 0) { ui.bu_menu--; audio_play_sfx(SFX_BLIP); }
        if (IsKeyPressed(KEY_DOWN) && ui.bu_menu < 3) { ui.bu_menu++; audio_play_sfx(SFX_BLIP); }

        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
            audio_play_sfx(SFX_CONFIRM);
            switch (ui.bu_menu) {
            case 0: /* FIGHT -> pick enemy target */
                ui.bu_stage = 1;
                break;
            case 1: { /* MAGIC -> list castable spells */
                int n = 0;
                for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++)
                    for (int s = 0; s < MAX_SPELLS_PER_LV; s++)
                        if (h->spells_known[lv][s] != SPELL_NONE &&
                            h->spell_slots[lv] > 0)
                            n++;
                if (n == 0) { set_msg("NO SPELLS TO CAST!"); break; }
                ui.bu_stage = 2;
                ui.bu_sel   = 0;
                break;
            }
            case 2: { /* ITEM -> list consumables in hand */
                int n = 0;
                for (int i = 0; i < 6; i++)
                    if (game.party.consumables[i] > 0) n++;
                if (n == 0) { set_msg("NO ITEMS!"); break; }
                ui.bu_stage = 4;
                ui.bu_sel   = 0;
                break;
            }
            case 3: /* RUN */
                ui.bs.cmds[ui.bu_hero].action = BACT_RUN;
                battle_queue_current();
                break;
            }
        }
        break;
    }
    case 1: { /* FIGHT target: choose an enemy */
        if (IsKeyPressed(KEY_LEFT) && ui.bu_sel > 0) ui.bu_sel--;
        if (IsKeyPressed(KEY_RIGHT) && ui.bu_sel < ui.bs.enemy_count - 1) ui.bu_sel++;
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
            ui.bs.cmds[ui.bu_hero].action = BACT_ATTACK;
            ui.bs.cmds[ui.bu_hero].target = ui.bu_sel;
            battle_queue_current();
        }
        break;
    }
    case 2: { /* MAGIC: choose a spell */
        int n = 0;
        for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++)
            for (int s = 0; s < MAX_SPELLS_PER_LV; s++)
                if (game.party.heroes[ui.bu_hero].spells_known[lv][s] != SPELL_NONE &&
                    game.party.heroes[ui.bu_hero].spell_slots[lv] > 0)
                    n++;
        if (IsKeyPressed(KEY_UP) && ui.bu_sel > 0) ui.bu_sel--;
        if (IsKeyPressed(KEY_DOWN) && ui.bu_sel < n - 1) ui.bu_sel++;
        if (IsKeyPressed(KEY_ESCAPE)) { ui.bu_stage = 0; break; }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
            int k = 0;
            for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++) {
                for (int s = 0; s < MAX_SPELLS_PER_LV; s++) {
                    int sid = game.party.heroes[ui.bu_hero].spells_known[lv][s];
                    if (sid == SPELL_NONE || game.party.heroes[ui.bu_hero].spell_slots[lv] <= 0)
                        continue;
                    if (k == ui.bu_sel) {
                        ui.bu_spell = sid;
                        const SpellDef *sd = data_get_spell((SpellId)sid);
                        ui.bs.cmds[ui.bu_hero].action = BACT_MAGIC;
                        ui.bs.cmds[ui.bu_hero].spell  = sid;
                        if (hero_wants_spell_target_hero(sd)) {
                            ui.bu_spell_party = true;   /* target a hero */
                            ui.bu_stage = 3;
                            ui.bu_sel   = ui.bu_hero;
                        } else if (sd->party) {
                            ui.bs.cmds[ui.bu_hero].target = 0; /* whole party/enemies */
                            battle_queue_current();
                        } else {
                            ui.bu_spell_party = false; /* target an enemy */
                            ui.bu_stage = 3;
                            ui.bu_sel   = 0;
                        }
                        return;
                    }
                    k++;
                }
            }
        }
        break;
    }
    case 3: { /* MAGIC target: hero (party mode) or enemy */
        if (ui.bu_spell_party) {
            if (IsKeyPressed(KEY_UP) && ui.bu_sel > 0) ui.bu_sel--;
            if (IsKeyPressed(KEY_DOWN) && ui.bu_sel < PARTY_SIZE - 1) ui.bu_sel++;
        } else {
            if (IsKeyPressed(KEY_LEFT) && ui.bu_sel > 0) ui.bu_sel--;
            if (IsKeyPressed(KEY_RIGHT) && ui.bu_sel < ui.bs.enemy_count - 1) ui.bu_sel++;
        }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
            ui.bs.cmds[ui.bu_hero].target = ui.bu_sel;
            battle_queue_current();
        }
        break;
    }
    case 4: { /* ITEM: choose a consumable (applies to the caster) */
        int n = 0;
        for (int i = 0; i < 6; i++)
            if (game.party.consumables[i] > 0) n++;
        if (IsKeyPressed(KEY_UP) && ui.bu_sel > 0) ui.bu_sel--;
        if (IsKeyPressed(KEY_DOWN) && ui.bu_sel < n - 1) ui.bu_sel++;
        if (IsKeyPressed(KEY_ESCAPE)) { ui.bu_stage = 0; break; }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
            int k = 0;
            for (int i = 0; i < 6; i++) {
                if (game.party.consumables[i] <= 0) continue;
                if (k == ui.bu_sel) {
                    ui.bs.cmds[ui.bu_hero].action = BACT_ITEM;
                    ui.bs.cmds[ui.bu_hero].item   = ITEM_HEAL_POTION + i;
                    ui.bs.cmds[ui.bu_hero].target = ui.bu_hero;
                    battle_queue_current();
                    return;
                }
                k++;
            }
        }
        break;
    }
    case 6: { /* resolve the round */
        if (ui.bu_timer > 0) { ui.bu_timer--; break; }
        /* M10: play one SFX per queued command before resolving. */
        for (int i = 0; i < PARTY_SIZE; i++) {
            switch (ui.bs.cmds[i].action) {
            case BACT_ATTACK: audio_play_sfx(SFX_SLASH); break;
            case BACT_MAGIC:  audio_play_sfx(SFX_CAST);  break;
            case BACT_ITEM:   audio_play_sfx(SFX_HEAL);  break;
            case BACT_RUN:    audio_play_sfx(SFX_RUN);   break;
            default: break;
            }
        }
        BattleResult r = battle_round(&ui.bs, &game.party);
        fx_consume_events(); /* M11: animate the round just resolved */
        if (r == BRES_ONGOING) {
            /* Next round: everyone queues again. */
            ui.bu_hero = 0;
            ui.bu_stage = 0;
            ui.bu_menu  = 0;
            ui.bu_sel   = 0;
            break;
        }
        if (r == BRES_VICTORY) {
            int any_levelup = 0;
            for (int i = 0; i < PARTY_SIZE; i++)
                if (ui.bs.levelups[i] > 0) any_levelup = 1;
            audio_play_sfx(any_levelup ? SFX_LEVELUP : SFX_CONFIRM);
            ui.bu_victory = true;   /* M10: victory fanfare BGM override */
            char buf[96];
            snprintf(buf, sizeof(buf), "VICTORY! %d EXP  %d GIL",
                     ui.bs.total_exp, ui.bs.total_gil);
            set_msg(buf);
        } else if (r == BRES_FLED) {
            set_msg("ESCAPED!");
        }
        ui.bu_stage = 7;
        ui.bu_timer = 120;
        break;
    }
    case 7: { /* show result, then leave battle */
        if (ui.bu_timer > 0) { ui.bu_timer--; break; }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || ui.bu_timer <= 0) {
            if (ui.bs.result == BRES_DEFEAT) {
                battle_clear_battle_statuses(&game.party);
                game.screen = SCREEN_GAME_OVER;
                ui.mode     = MODE_GAME_OVER;
            } else if (ui.bu_from_dungeon) {
                /* M6: dungeon boss fight — record the kill, then return to
                 * the dungeon (or the orb cutscene when an orb lights). */
                bool was_boss2 = ui.ds.boss2_alive;
                dungeon_boss_defeated(&ui.ds, &game.party);
                /* M7: the Vampire (Earth Cave second boss) carries the quest
                 * flag; sync quest step 11 (Vampire + Ruby) as well. */
                if (was_boss2) {
                    const DungeonDef *dd = dungeon_def(ui.ds.def_id);
                    if (dd != NULL && dd->boss2 == BOSS_VAMPIRE) {
                        game.party.quest_flags |= QFLAG_VAMPIRE_DEFEATED;
                        quest_complete_step(&game.party, 11);
                    }
                }
                battle_clear_battle_statuses(&game.party);
                if (game.party.quest_flags & QFLAG_GAME_CLEAR) {
                    /* M11: Chaos has fallen — the 2,000-year loop is broken. */
                    game.screen = SCREEN_ENDING;
                    ui.mode     = MODE_ENDING;
                    ui.end_timer = 0;
                    ui.end_phase = 0;
                } else if (ui.ds.orb_lit) {
                    game.screen = SCREEN_ORB;
                    ui.mode     = MODE_ORB;
                    ui.orb_timer = 240;
                    audio_play_sfx(SFX_ORB);
                } else {
                    game.screen = SCREEN_DUNGEON;
                    ui.mode     = MODE_DUNGEON;
                    ui.dtimer   = 0;
                }
            } else {
                battle_clear_battle_statuses(&game.party);
                enter_field();
            }
        }
        break;
    }
    default:
        break;
    }

    /* All four heroes queued -> resolve. */
    if (ui.bu_stage == 0 && ui.bu_hero >= PARTY_SIZE) {
        ui.bu_stage = 6;
        ui.bu_timer = 20;
    }
}

static void draw_status_icons(int x, int y, uint32_t status) {
    static const struct { uint32_t bit; Color col; } T[] = {
        { STATUS_POISON, { 120, 200,  90, 255 } },
        { STATUS_DARK,   {  90,  40, 120, 255 } },
        { STATUS_SLEEP,  { 120, 160, 255, 255 } },
        { STATUS_MUTE,   { 140, 140, 140, 255 } },
        { STATUS_STUN,   { 250, 240, 120, 255 } },
        { STATUS_CONF,   { 255, 160, 200, 255 } },
        { STATUS_STONE,  { 150, 150, 150, 255 } },
        { STATUS_DEAD,   { 180,  40,  40, 255 } },
        { STATUS_SLOW,   { 120, 220, 220, 255 } },
        { STATUS_FAST,   { 250, 160,  60, 255 } }
    };
    int k = 0;
    for (int i = 0; i < 10 && k < 8; i++) {
        if (!(status & T[i].bit)) continue;
        DrawRectangle(x + k * 5, y, 4, 4, T[i].col);
        k++;
    }
}

static void draw_battle(void) {
    DrawRectangle(0, 0, 256, 240, (Color){ 8, 8, 24, 255 });

    /* M11: hit-shake offsets the whole battlefield a couple of pixels. */
    int shake = (ui.fx_shake > 0) ? ((ui.fx_shake & 2) ? 3 : -3) : 0;

    /* Enemy row: real NES monster/boss art; dead foes fall back to grey token. */
    for (int i = 0; i < ui.bs.enemy_count; i++) {
        const BattleEnemy *e = &ui.bs.enemies[i];
        int x = 16 + i * 42 + shake;
        int y = 32;
        if (ui.fx_lunge > 0 && ui.fx_lunge_unit == PARTY_SIZE + i)
            y += 4; /* M11: enemy lunge dips toward the heroes */
        int bob = sprites_anim_frame();
        if (!e->alive) {
            render_token(x, y, (Color){ 60, 60, 60, 255 });
        } else if (e->is_boss) {
            /* center the larger sprite on the 16px slot */
            sprites_draw_boss((BossId)e->boss_id, x - 8, y - 8, bob);
        } else {
            sprites_draw_enemy((EnemyId)e->enemy_id, x, y, bob);
        }
        if (ui.bu_stage == 1 || (ui.bu_stage == 3 && !ui.bu_spell_party)) {
            if (ui.bu_sel == i)
                DrawRectangleLines(x - 3, y - 3, 14, 14, YELLOW);
        }
        const char *nm = e->is_boss ? "BOSS" : data_get_enemy((EnemyId)e->enemy_id)->name;
        DrawText(nm, x - 6, y + 12, 8, e->alive ? WHITE : (Color){ 100, 100, 100, 255 });
        render_bar(x - 6, y + 22, 34, 5, e->hp, e->max_hp);
        if (e->alive)
            draw_status_icons(x - 6, y + 30, e->status); /* M11: status tokens */
    }

    /* Command panel */
    render_ui_box(2, 128, 252, 110);
    const Hero *cur = &game.party.heroes[ui.bu_hero < PARTY_SIZE ? ui.bu_hero : 0];

    char buf[96];
    if (ui.bu_stage == 6) {
        DrawText("RESOLVING ROUND...", 60, 140, 12, YELLOW);
    } else if (ui.bu_stage == 7) {
        DrawText(ui.bs.result == BRES_VICTORY ? "VICTORY!" :
                 ui.bs.result == BRES_FLED ? "ESCAPED!" : "DEFEAT...",
                 84, 136, 14, YELLOW);
        DrawText(ui.msg, 12, 160, 10, WHITE);
        DrawText("PRESS ENTER", 84, 216, 8, (Color){ 140, 140, 140, 255 });
    } else {
        snprintf(buf, sizeof(buf), "%s  LV %d", cur->name, cur->level);
        DrawText(buf, 8, 132, 10, YELLOW);

        switch (ui.bu_stage) {
        case 0: {
            const char *menu[4] = { "FIGHT", "MAGIC", "ITEM", "RUN" };
            for (int i = 0; i < 4; i++) {
                bool sel = (ui.bu_menu == i);
                DrawText(menu[i], 24 + i * 56, 152, 12, sel ? YELLOW : WHITE);
                if (sel) DrawText(">", 12 + i * 56, 152, 12, YELLOW);
            }
            DrawText("ARROWS + ENTER", 76, 172, 8, (Color){ 140, 140, 140, 255 });
            break;
        }
        case 1:
            DrawText("CHOOSE TARGET (LEFT/RIGHT, ENTER)", 24, 152, 10, WHITE);
            break;
        case 2: {
            DrawText("CHOOSE SPELL (ENTER, ESC BACK)", 24, 146, 8, WHITE);
            int y = 160;
            int k = 0;
            for (int lv = 0; lv < MAX_SPELL_LEVELS && y < 224; lv++) {
                for (int s = 0; s < MAX_SPELLS_PER_LV; s++) {
                    int sid = cur->spells_known[lv][s];
                    if (sid == SPELL_NONE || cur->spell_slots[lv] <= 0) continue;
                    bool sel = (k == ui.bu_sel);
                    snprintf(buf, sizeof(buf), "%s (%d)",
                             data_get_spell((SpellId)sid)->name, cur->spell_slots[lv]);
                    DrawText(buf, 24, y, 8, sel ? YELLOW : WHITE);
                    if (sel) DrawText(">", 12, y, 8, YELLOW);
                    y += 10;
                    k++;
                }
            }
            break;
        }
        case 3:
            DrawText(ui.bu_spell_party ? "CHOOSE HERO (UP/DOWN, ENTER)"
                                       : "CHOOSE TARGET (LEFT/RIGHT, ENTER)",
                     24, 152, 10, WHITE);
            break;
        case 4: {
            DrawText("CHOOSE ITEM (ENTER, ESC BACK)", 24, 146, 8, WHITE);
            int y = 160;
            int k = 0;
            for (int i = 0; i < 6 && y < 224; i++) {
                if (game.party.consumables[i] <= 0) continue;
                bool sel = (k == ui.bu_sel);
                snprintf(buf, sizeof(buf), "%s x%d",
                         CONSUMABLE_NAMES[i], game.party.consumables[i]);
                DrawText(buf, 24, y, 8, sel ? YELLOW : WHITE);
                if (sel) DrawText(">", 12, y, 8, YELLOW);
                y += 10;
                k++;
            }
            break;
        }
        default:
            break;
        }
    }

    /* Hero sprite row: idle walk, KO pose when down; M11 lunge/attack pose. */
    for (int i = 0; i < PARTY_SIZE; i++) {
        const Hero *h = &game.party.heroes[i];
        int x = 8 + i * 62 + 23 + shake;
        int y = 122;
        int pose = (h->hp <= 0) ? 4 : sprites_anim_frame();
        if (ui.fx_lunge > 0 && ui.fx_lunge_unit == i) {
            /* M11: step-forward lunge with the attack sprite pose. */
            if (ui.fx_lunge > 6) { x += 6; y -= 4; }
            if (h->hp > 0) pose = 2;
        }
        sprites_draw_hero(h->hero_class, x, y, pose);
    }

    /* Hero HP strip */
    for (int i = 0; i < PARTY_SIZE; i++) {
        const Hero *h = &game.party.heroes[i];
        int x = 8 + i * 62;
        DrawText(h->name, x, 96, 8, (i == ui.bu_hero && ui.bu_stage < 6) ? YELLOW : WHITE);
        render_bar(x, 106, 54, 6, h->hp, h->max_hp);
        snprintf(buf, sizeof(buf), "%d/%d", h->hp, h->max_hp);
        DrawText(buf, x, 114, 8, (Color){ 180, 180, 180, 255 });
        draw_status_icons(x + 36, 96, h->status); /* M11: status tokens */
    }

    /* M11: floating damage / MISS numbers drift upward. */
    for (int i = 0; i < 16; i++) {
        const FxNum *f = &ui.fx_nums[i];
        if (f->ttl <= 0) continue;
        int rise = (36 - f->ttl) / 3; /* drifts up to ~12px over its life */
        if (f->miss) {
            DrawText("MISS", f->x - 10, f->y - rise, 8, f->col);
        } else {
            char nb[12];
            snprintf(nb, sizeof(nb), "%d", f->amount);
            DrawText(nb, f->x - 5, f->y - rise, 8, f->col);
        }
    }

    /* M11: element spell flash tint over the battlefield. */
    if (ui.fx_elem_ttl > 0) {
        DrawRectangle(0, 0, 256, 240,
                      (Color){ ui.fx_elem.r, ui.fx_elem.g, ui.fx_elem.b,
                               (unsigned char)(ui.fx_elem_ttl * 14) });
    }

    /* M11: white screen-flash on battle entry (fades out). */
    if (ui.bu_flash > 0) {
        DrawRectangle(0, 0, 256, 240,
                      (Color){ 255, 255, 255, (unsigned char)(ui.bu_flash * 10) });
    }
}

/* ---- Game over screen ---- */

static void update_game_over(void) {
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
        game.screen = SCREEN_TITLE;
        ui.mode     = MODE_TITLE;
        ui.title_sel = 0;
    }
}

static void draw_game_over(void) {
    DrawRectangle(0, 0, 256, 240, BLACK);
    DrawText("GAME  OVER", 76, 96, 20, (Color){ 200, 40, 40, 255 });
    DrawText("THE LIGHT WARRIORS HAVE FALLEN", 40, 132, 8, WHITE);
    DrawText("PRESS ENTER", 92, 180, 10, (Color){ 140, 140, 140, 255 });
}

/* ---- M11: Ending sequence — epilogue scroll + hall of fame ---- */

static const char *END_LINES[6] = {
    "CHAOS HAS FALLEN...",
    "THE 2,000-YEAR TIME LOOP IS BROKEN",
    "LIGHT RETURNS TO THE WORLD",
    "THE ORBS SHINE FORTH ONCE MORE",
    "THE FOUR CORNERS OF THE WORLD",
    "ARE AT PEACE... FOREVER"
};

static void update_ending(void) {
    if (ui.end_phase < 6) {
        /* Epilogue beat: one line at a time, ENTER skips ahead. */
        ui.end_timer++;
        if (ui.end_timer >= 100 || IsKeyPressed(KEY_ENTER) ||
            IsKeyPressed(KEY_SPACE)) {
            ui.end_timer = 0;
            ui.end_phase++;
        }
    } else {
        /* Hall of fame: ENTER returns to the title screen. */
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
            game.screen  = SCREEN_TITLE;
            ui.mode      = MODE_TITLE;
            ui.title_sel = 0;
        }
    }
}

static void draw_ending(void) {
    DrawRectangle(0, 0, 256, 240, BLACK);

    if (ui.end_phase < 6) {
        /* Epilogue line, gently pulsing. */
        int pulse = (ui.end_timer / 8) & 1;
        Color c = pulse ? WHITE : (Color){ 190, 190, 210, 255 };
        int w = MeasureText(END_LINES[ui.end_phase], 10);
        DrawText(END_LINES[ui.end_phase], (256 - w) / 2, 112, 10, c);
        return;
    }

    /* Hall of fame: party stats + playtime. */
    DrawText("HALL  OF  FAME", 76, 16, 14, YELLOW);

    char buf[96];
    int y = 44;
    for (int i = 0; i < PARTY_SIZE; i++) {
        const Hero *h = &game.party.heroes[i];
        snprintf(buf, sizeof(buf), "%s", h->name);
        DrawText(buf, 16, y, 10, WHITE);
        snprintf(buf, sizeof(buf), "%s", CLASS_NAMES[h->hero_class]);
        DrawText(buf, 16, y + 10, 8, (Color){ 160, 200, 255, 255 });
        snprintf(buf, sizeof(buf), "LV %d   HP %d/%d", h->level, h->hp, h->max_hp);
        DrawText(buf, 110, y + 4, 8, (Color){ 180, 180, 180, 255 });
        y += 28;
    }

    /* Playtime as h:mm:ss. */
    int t = (int)game.party.playtime_sec;
    snprintf(buf, sizeof(buf), "PLAY TIME  %d:%02d:%02d",
             t / 3600, (t / 60) % 60, t % 60);
    int w = MeasureText(buf, 8);
    DrawText(buf, (256 - w) / 2, 176, 8, WHITE);

    DrawText("THE LIGHT WARRIORS REST NOW", 52, 198, 8,
             (Color){ 160, 220, 255, 255 });
    DrawText("PRESS ENTER", 88, 220, 8, (Color){ 140, 140, 140, 255 });
}

/* ---- Main ---- */

int main(void) {
    const int SCALE = 4; /* 256x240 -> 1024x960 */
    InitWindow(256 * SCALE, 240 * SCALE, "FINAL FANTASY I - REIMAGINE");
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);

    RenderTexture2D canvas = LoadRenderTexture(256, 240);
    SetTextureFilter(canvas.texture, TEXTURE_FILTER_POINT);
    sprites_init();
    audio_init();

    /* Engine boot state. */
    memset(&ui, 0, sizeof(ui));
    memset(&game, 0, sizeof(game));
    rng_seed(0xFF1);
    world_init(ui.world);
    ui.mode      = MODE_TITLE;
    ui.title_sel = 0;
    game.screen  = SCREEN_TITLE;
    refresh_has_save();

    while (!WindowShouldClose()) {
        /* M11: track total playtime for the ending's hall of fame. */
        game.party.playtime_sec += GetFrameTime();

        /* Update */
        switch (ui.mode) {
        case MODE_TITLE:        update_title();         break;
        case MODE_PARTY_CREATE: update_party_create();  break;
        case MODE_FIELD:        update_field();         break;
        case MODE_INTERIOR:     update_interior();      break;
        case MODE_DIALOGUE:     update_dialogue();      break;
        case MODE_SHOP:         update_shop();          break;
        case MODE_BATTLE:       update_battle();        break;
        case MODE_DUNGEON:      update_dungeon();       break;
        case MODE_FIELD_SPELLS: update_field_spell_menu(); break;
        case MODE_ORB:          update_orb();           break;
        case MODE_FIELD_MENU:   update_field_menu();    break;
        case MODE_SLOT:         update_slot_select();   break;
        case MODE_GAME_OVER:    update_game_over();     break;
        case MODE_ENDING:       update_ending();        break;
        }

        /* M10: master mute toggle. */
        if (IsKeyPressed(KEY_M)) {
            game.muted = !game.muted;
            audio_set_muted(game.muted ? 1 : 0);
        }

        /* M10: BGM context — pick the track for the current screen, then
         * loop it. Victory fanfare overrides the battle theme briefly. */
        {
            int trk = TRK_TOWN;
            if (ui.mode == MODE_TITLE || ui.mode == MODE_PARTY_CREATE) {
                trk = TRK_TITLE;
            } else if (ui.mode == MODE_BATTLE) {
                trk = ui.bu_victory ? TRK_VICTORY
                    : (ui.bu_from_dungeon ? TRK_BOSS : TRK_BATTLE);
            } else if (ui.mode == MODE_DUNGEON || ui.mode == MODE_ORB) {
                trk = TRK_DUNGEON;
            } else if (ui.mode == MODE_FIELD) {
                trk = TRK_OVERWORLD;
            } else if (ui.mode == MODE_GAME_OVER) {
                trk = -1;   /* silence */
            } else if (ui.mode == MODE_ENDING) {
                trk = TRK_TITLE; /* M11: gentle loop under the epilogue */
            }
            audio_set_music(trk);
            audio_update();
        }

        /* Render to the 256x240 canvas */
        BeginTextureMode(canvas);
        ClearBackground(BLACK);
        switch (ui.mode) {
        case MODE_TITLE:        draw_title();          break;
        case MODE_PARTY_CREATE: draw_party_create();   break;
        case MODE_FIELD:        draw_field();          break;
        case MODE_INTERIOR:     draw_interior();       break;
        case MODE_DIALOGUE:     draw_dialogue();       break;
        case MODE_SHOP:         draw_shop();           break;
        case MODE_BATTLE:       draw_battle();         break;
        case MODE_DUNGEON:      draw_dungeon();        break;
        case MODE_FIELD_SPELLS: draw_field_spell_menu(); break;
        case MODE_ORB:          draw_orb();            break;
        case MODE_FIELD_MENU:   draw_field_menu();     break;
        case MODE_SLOT:         draw_slot_select();    break;
        case MODE_GAME_OVER:    draw_game_over();      break;
        case MODE_ENDING:       draw_ending();         break;
        }
        EndTextureMode();

        /* Blit the canvas to the window (negative source height: FBO flip) */
        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexturePro(canvas.texture,
                       (Rectangle){ 0, 0, 256.0f, -240.0f },
                       (Rectangle){ 0, 0, (float)(256 * SCALE), (float)(240 * SCALE) },
                       (Vector2){ 0, 0 }, 0.0f, WHITE);
        EndDrawing();
    }

    audio_unload();
    sprites_unload();
    UnloadRenderTexture(canvas);
    CloseWindow();
    return 0;
}