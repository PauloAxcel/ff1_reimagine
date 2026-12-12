#include "sprites.h"
#include "sprite_layout.h"
#include "raylib.h"
#include <string.h>

/* =====================================================================
 * M9: procedural NES pixel-art sprite & tile atlas (presentation layer).
 *
 * ONE static RGBA buffer is used as the atlas source (no malloc). Every
 * sprite is drawn procedurally with at most ~4 colors (NES style) via a
 * tiny canvas API, then uploaded once with TEXTURE_FILTER_POINT.
 * ===================================================================== */

#define ATLAS_W SPRITE_ATLAS_W
#define ATLAS_H SPRITE_ATLAS_H

#define CL(r, g, b) (((unsigned)(r) << 16) | ((unsigned)(g) << 8) | (unsigned)(b))

/* NES-flavored palette ------------------------------------------------ */
#define C_BLACK    CL(16, 12, 24)
#define C_SKIN     CL(252, 188, 140)
#define C_HAIR     CL(112, 68, 28)
#define C_WHITE    CL(240, 240, 244)
#define C_SILVER   CL(184, 192, 208)
#define C_GOLD     CL(248, 216, 80)
#define C_BROWN    CL(140, 92, 48)
#define C_DARKWOOD CL(92, 56, 28)
#define C_OCEAN    CL(8, 8, 200)
#define C_OCEAN_HI CL(72, 104, 244)
#define C_RIVER    CL(56, 140, 244)
#define C_RIVER_HI CL(148, 204, 252)
#define C_GRASS    CL(0, 152, 40)
#define C_GRASS_DK CL(0, 108, 24)
#define C_FOREST   CL(0, 116, 32)
#define C_FOREST_DK CL(0, 76, 16)
#define C_SAND     CL(236, 204, 120)
#define C_SAND_DK  CL(192, 152, 72)
#define C_MARSH    CL(92, 116, 56)
#define C_MARSH_DK CL(52, 76, 32)
#define C_ROCK     CL(132, 132, 140)
#define C_ROCK_HI  CL(196, 196, 204)
#define C_ROCK_DK  CL(76, 76, 88)
#define C_RED      CL(200, 48, 40)
#define C_RED_HI   CL(240, 96, 64)
#define C_GREEN    CL(64, 160, 72)
#define C_PURPLE   CL(120, 56, 176)
#define C_DARKBLUE CL(40, 56, 104)
#define C_STEEL    CL(152, 152, 168)

/* Tiny canvas API: Cnv carries a draw origin so generators can paint a
 * sprite at any atlas location while writing local 0-based coords. ----- */
typedef struct { uint8_t *buf; int pitch; int ox, oy; } Cnv;

static void cpx(Cnv c, int x, int y, unsigned col) {
    if (col == 0) return; /* 0 = transparent */
    x += c.ox; y += c.oy;
    if (x < 0 || y < 0) return;
    size_t off = (size_t)y * c.pitch + (size_t)x * 4;
    if (off + 4 > (size_t)ATLAS_W * ATLAS_H * 4) return;
    uint8_t *p = c.buf + off;
    p[0] = (uint8_t)(col >> 16);
    p[1] = (uint8_t)(col >> 8);
    p[2] = (uint8_t)(col & 0xFFu);
    p[3] = 255;
}

static void cfill(Cnv c, int x, int y, int w, int h, unsigned col) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            cpx(c, x + i, y + j, col);
}

static void ccirc(Cnv c, int cx, int cy, int r, unsigned col) {
    int rr = r * r;
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++)
            if (x * x + y * y <= rr) cpx(c, cx + x, cy + y, col);
}

static void cline(Cnv c, int x0, int y0, int x1, int y1, unsigned col) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    for (;;) {
        cpx(c, x0, y0, col);
        if (x0 == x1 && y0 == y1) break;
        int e2 = err * 2;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 <  dx) { err += dx; y0 += sy; }
    }
}

/* Sprite rect allocator (static, row-pack) ------------------------------ */
typedef struct { int x, y, w, h; } SprRect;

static uint8_t g_px[ATLAS_W * ATLAS_H * 4];
static SprRect g_rect[NSPR_TOTAL];
static int     g_nspr;   /* allocator cursor */
static int     g_ax, g_ay, g_arow;
static Texture2D g_atlas = { 0 };
static bool      g_ready = false;

static SprRect *spr_alloc(int w, int h) {
    if (g_ax + w > ATLAS_W) { g_ax = 0; g_ay += g_arow; g_arow = 0; }
    SprRect *r = &g_rect[g_nspr++];
    r->x = g_ax; r->y = g_ay; r->w = w; r->h = h;
    g_ax += w;
    if (h > g_arow) g_arow = h;
    return r;
}

/* Slot index helpers live in sprite_layout.h (allocation order matches). */

/* Hero pose indices ------------------------------------------------------ */
enum { POSE_WALK_A = 0, POSE_WALK_B = 1, POSE_ATTACK = 2, POSE_CAST = 3, POSE_KO = 4 };

/* Forward declarations of art generators (Cnv carries the sprite origin) */
static void gen_tile(Cnv c, TileType t, int frame);
static void gen_hero(Cnv c, int cls, int pose);
static void gen_enemy(Cnv c, int id);
static void gen_vehicle(Cnv c, int v, int frame);
static void gen_boss(Cnv c, int id);

void sprites_unload(void) {
    if (g_ready) { UnloadTexture(g_atlas); g_atlas = (Texture2D){ 0 }; g_ready = false; }
}

bool sprites_ready(void) { return g_ready; }

int sprites_anim_frame(void) {
    double t = GetTime();
    return (int)(t * 4.0) & 1; /* ~4 Hz, 2 frames */
}

void sprites_init(void) {
    if (g_ready) return;
    memset(g_px, 0, sizeof(g_px));
    g_nspr = 0; g_ax = 0; g_ay = 0; g_arow = 0;

    Cnv base; base.buf = g_px; base.pitch = ATLAS_W * 4; base.ox = 0; base.oy = 0;

    /* Tiles: 14 types x 2 frames (static tiles get identical frames). */
    for (int t = 0; t <= TILE_TOWER; t++) {
        for (int f = 0; f < 2; f++) {
            SprRect *r = spr_alloc(16, 16);
            Cnv c = base; c.ox = r->x; c.oy = r->y;
            gen_tile(c, (TileType)t, f);
        }
    }
    /* Heroes: 12 classes x 5 poses. */
    for (int cls = 0; cls < 12; cls++) {
        for (int p = 0; p < 5; p++) {
            SprRect *r = spr_alloc(16, 16);
            Cnv c = base; c.ox = r->x; c.oy = r->y;
            gen_hero(c, cls, p);
        }
    }
    /* Enemies: 20. */
    for (int id = 0; id < 20; id++) {
        SprRect *r = spr_alloc(16, 16);
        Cnv c = base; c.ox = r->x; c.oy = r->y;
        gen_enemy(c, id);
    }
    /* Vehicles: ship/canoe/airship x 2 frames (FOOT has no vehicle art). */
    for (int v = VEHICLE_SHIP; v <= VEHICLE_AIRSHIP; v++) {
        for (int f = 0; f < 2; f++) {
            SprRect *r = spr_alloc(16, 16);
            Cnv c = base; c.ox = r->x; c.oy = r->y;
            gen_vehicle(c, v, f);
        }
    }
    /* Bosses: 13 (Chaos 48x48, others 32x32). */
    for (int id = 0; id < 13; id++) {
        int sz = (id == BOSS_CHAOS) ? 48 : 32;
        SprRect *r = spr_alloc(sz, sz);
        Cnv c = base; c.ox = r->x; c.oy = r->y;
        gen_boss(c, id);
    }

    Image img;
    img.data = g_px;
    img.width = ATLAS_W;
    img.height = ATLAS_H;
    img.mipmaps = 1;
    img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    g_atlas = LoadTextureFromImage(img);
    SetTextureFilter(g_atlas, TEXTURE_FILTER_POINT);
    g_ready = true;
}

/* ---- Terrain tiles (16x16, NES style) -------------------------------- */

static void gen_tile(Cnv c, TileType t, int frame) {
    switch (t) {
    case TILE_OCEAN: {
        cfill(c, 0, 0, 16, 16, C_OCEAN);
        int ph = frame ? 3 : 0;
        for (int k = 0; k < 3; k++) {
            int yy = (2 + k * 5 + ph) & 15;
            int xx = (1 + k * 5 + ph * 2) & 13;
            cpx(c, xx, yy, C_OCEAN_HI);
            cpx(c, xx + 1, yy, C_OCEAN_HI);
            cpx(c, xx + 2, yy, C_OCEAN_HI);
        }
        break;
    }
    case TILE_RIVER: {
        cfill(c, 0, 0, 16, 16, C_RIVER);
        int ph = frame ? 2 : 0;
        for (int k = 0; k < 3; k++) {
            int yy = (3 + k * 5 + ph) & 15;
            int xx = (2 + k * 4) & 11;
            cpx(c, xx, yy, C_RIVER_HI);
            cpx(c, xx + 1, yy, C_RIVER_HI);
        }
        break;
    }
    case TILE_GRASS: {
        cfill(c, 0, 0, 16, 16, C_GRASS);
        static const int GP[6][2] = { {2,3},{9,2},{13,7},{4,10},{11,13},{7,6} };
        for (int i = 0; i < 6; i++) {
            cpx(c, GP[i][0], GP[i][1], C_GRASS_DK);
            cpx(c, GP[i][0] + 1, GP[i][1], C_GRASS_DK);
        }
        break;
    }
    case TILE_FOREST: {
        cfill(c, 0, 0, 16, 16, C_FOREST_DK);
        ccirc(c, 5, 5, 3, C_FOREST);
        ccirc(c, 11, 10, 3, C_FOREST);
        cpx(c, 5, 9, C_DARKWOOD); cpx(c, 5, 10, C_DARKWOOD);
        cpx(c, 11, 14, C_DARKWOOD);
        cpx(c, 4, 4, C_GRASS); cpx(c, 10, 9, C_GRASS);
        break;
    }
    case TILE_DESERT: {
        cfill(c, 0, 0, 16, 16, C_SAND);
        static const int DP[5][2] = { {3,4},{10,2},{13,9},{6,12},{1,10} };
        for (int i = 0; i < 5; i++) {
            cpx(c, DP[i][0], DP[i][1], C_SAND_DK);
            cpx(c, DP[i][0] + 1, DP[i][1], C_SAND_DK);
        }
        break;
    }
    case TILE_MARSH: {
        cfill(c, 0, 0, 16, 16, C_MARSH);
        cfill(c, 2, 9, 4, 3, C_MARSH_DK);
        cfill(c, 9, 3, 4, 3, C_MARSH_DK);
        cpx(c, 12, 12, C_MARSH_DK); cpx(c, 5, 5, C_MARSH_DK);
        cpx(c, 10, 10, C_GRASS_DK); cpx(c, 3, 13, C_GRASS_DK);
        break;
    }
    case TILE_MOUNTAIN: {
        cfill(c, 0, 0, 16, 16, C_GRASS_DK);
        /* rocky peak: shrinking rows */
        cfill(c, 7, 2, 2, 1, C_ROCK_HI);
        cfill(c, 6, 3, 4, 1, C_ROCK);
        cfill(c, 5, 4, 6, 2, C_ROCK);
        cfill(c, 3, 6, 10, 3, C_ROCK);
        cfill(c, 2, 9, 12, 4, C_ROCK_DK);
        cpx(c, 7, 3, C_WHITE); cpx(c, 8, 3, C_WHITE);
        break;
    }
    case TILE_BRIDGE: {
        cfill(c, 0, 0, 16, 16, C_OCEAN);
        cfill(c, 0, 2, 16, 12, C_BROWN);
        cfill(c, 0, 2, 16, 1, C_DARKWOOD);
        cfill(c, 0, 13, 16, 1, C_DARKWOOD);
        for (int i = 1; i < 16; i += 4)
            cfill(c, i, 3, 1, 10, C_DARKWOOD);
        break;
    }
    case TILE_CANAL_BLOCKED: {
        cfill(c, 0, 0, 16, 16, C_ROCK_DK);
        cfill(c, 0, 0, 16, 2, C_ROCK);
        cfill(c, 0, 14, 16, 2, C_ROCK);
        cfill(c, 5, 2, 6, 12, C_ROCK);
        cfill(c, 6, 4, 4, 8, C_ROCK_DK);
        cpx(c, 7, 7, C_BLACK); cpx(c, 8, 7, C_BLACK);
        break;
    }
    case TILE_TOWN: {
        cfill(c, 0, 0, 16, 16, C_GRASS);
        cfill(c, 3, 8, 10, 6, C_SAND);            /* walls */
        cfill(c, 2, 4, 12, 4, C_RED);             /* roof */
        cfill(c, 4, 5, 8, 1, C_RED_HI);
        cfill(c, 7, 10, 3, 4, C_DARKWOOD);        /* door */
        cpx(c, 4, 9, C_DARKWOOD); cpx(c, 11, 9, C_DARKWOOD);
        break;
    }
    case TILE_CASTLE: {
        cfill(c, 0, 0, 16, 16, C_GRASS_DK);
        cfill(c, 2, 5, 12, 10, C_ROCK);           /* keep */
        cfill(c, 1, 2, 3, 4, C_ROCK);             /* towers */
        cfill(c, 12, 2, 3, 4, C_ROCK);
        cfill(c, 1, 2, 3, 1, C_ROCK_DK);
        cfill(c, 12, 2, 3, 1, C_ROCK_DK);
        cfill(c, 6, 10, 4, 5, C_BLACK);           /* gate */
        cfill(c, 7, 11, 2, 4, CL(60, 40, 20));
        cpx(c, 7, 6, C_GOLD); cpx(c, 8, 6, C_GOLD);
        break;
    }
    case TILE_CAVE: {
        cfill(c, 0, 0, 16, 16, C_BROWN);
        ccirc(c, 8, 12, 7, C_SAND_DK);
        ccirc(c, 8, 13, 5, C_BLACK);              /* mouth */
        cpx(c, 3, 4, C_SAND_DK); cpx(c, 12, 3, C_SAND_DK);
        break;
    }
    case TILE_VOLCANO: {
        cfill(c, 0, 0, 16, 16, C_ROCK_DK);
        cfill(c, 3, 6, 10, 10, CL(132, 60, 44));  /* cone */
        cfill(c, 5, 3, 6, 3, CL(132, 60, 44));
        cfill(c, 6, 3, 4, 2, C_RED);              /* crater */
        cfill(c, 7, 1, 2, 2, C_RED_HI);           /* smoke/lava */
        cpx(c, 7, 5, C_RED_HI); cpx(c, 8, 5, C_RED_HI);
        break;
    }
    case TILE_TOWER: {
        cfill(c, 0, 0, 16, 16, C_GRASS_DK);
        cfill(c, 5, 4, 6, 11, C_PURPLE);          /* tower body */
        cfill(c, 4, 2, 8, 2, C_PURPLE);
        cfill(c, 4, 2, 8, 1, CL(80, 32, 120));
        cfill(c, 7, 6, 2, 2, C_GOLD);             /* window */
        cfill(c, 7, 11, 2, 4, C_BLACK);           /* door */
        cpx(c, 7, 0, C_GOLD); cpx(c, 8, 0, C_GOLD);
        break;
    }
    default:
        cfill(c, 0, 0, 16, 16, C_BLACK);
        break;
    }
}

/* ---- Heroes: 12 classes x 5 poses (16x16 humanoid template) ---------- */

typedef struct {
    unsigned cloth, cloth2, trim, leg, hat; /* 0 = none */
    int bare;     /* bare-chested (belt/white mage style) */
    int weapon;   /* 0 sword, 1 staff, 2 fist/claw */
} HeroLook;

static const HeroLook LOOKS[12] = {
    /* cloth      cloth2     trim       leg        hat       bare weapon */
    { C_RED,    C_RED,    C_GOLD,   C_DARKBLUE, 0,       0, 0 }, /* Fighter */
    { C_GREEN,  C_GREEN,  C_DARKWOOD, C_DARKWOOD, C_FOREST_DK, 0, 0 }, /* Thief */
    { C_SKIN,   C_SKIN,   C_BROWN,  C_BROWN,    C_WHITE,  1, 2 }, /* Black Belt */
    { C_RED,    C_RED,    C_GOLD,   C_RED,      C_RED,    0, 1 }, /* Red Mage */
    { C_WHITE,  C_WHITE,  C_SILVER, C_WHITE,    C_WHITE,  0, 1 }, /* White Mage */
    { C_DARKBLUE, C_DARKBLUE, C_PURPLE, C_DARKBLUE, C_DARKBLUE, 0, 1 }, /* Black Mage */
    { C_STEEL,  C_STEEL,  C_GOLD,   C_ROCK_DK,  C_STEEL,  0, 0 }, /* Knight */
    { CL(32,32,48), CL(32,32,48), C_RED, CL(24,24,36), CL(32,32,48), 0, 2 }, /* Ninja */
    { C_SKIN,   C_SKIN,   C_WHITE,  C_BROWN,    C_WHITE,  1, 2 }, /* Master */
    { CL(176,32,32), CL(176,32,32), C_GOLD, CL(176,32,32), CL(176,32,32), 0, 1 }, /* Red Wizard */
    { C_WHITE,  C_WHITE,  C_GOLD,   C_WHITE,    C_WHITE,  0, 1 }, /* White Wizard */
    { CL(48,24,88), CL(48,24,88), C_GOLD, CL(48,24,88), CL(48,24,88), 0, 1 }, /* Black Wizard */
};

/* Headgear: 0 none, 1 mage hat, 2 helmet, 3 hood, 4 headband. */
static void hero_head(Cnv c, int cls, const HeroLook *L, int ey) {
    int hat = (cls == CLASS_THIEF) ? 3 : (cls == CLASS_NINJA) ? 3 : 0;
    if (cls == CLASS_FIGHTER || cls == CLASS_KNIGHT) hat = 2;
    if (cls == CLASS_BLACK_BELT || cls == CLASS_MASTER) hat = 4;
    if (cls == CLASS_RED_MAGE || cls == CLASS_WHITE_MAGE || cls == CLASS_BLACK_MAGE ||
        cls == CLASS_RED_WIZARD || cls == CLASS_WHITE_WIZARD || cls == CLASS_BLACK_WIZARD)
        hat = 1;

    /* face */
    cfill(c, 5, 2, 6, 4, C_SKIN);
    cpx(c, 6, ey, C_BLACK); cpx(c, 9, ey, C_BLACK);   /* eyes */

    switch (hat) {
    case 1: /* tall mage hat */
        cfill(c, 4, 0, 8, 2, L->hat);
        cfill(c, 6, 0, 4, 1, L->cloth2);
        break;
    case 2: /* helmet with visor slit */
        cfill(c, 4, 0, 8, 3, L->hat);
        cfill(c, 5, 1, 6, 1, CL(90, 96, 110));
        cfill(c, 7, 0, 2, 1, C_GOLD);
        break;
    case 3: /* hood */
        cfill(c, 4, 0, 8, 2, L->hat);
        cpx(c, 4, 2, L->hat); cpx(c, 11, 2, L->hat);
        break;
    case 4: /* headband */
        cfill(c, 5, 1, 6, 1, L->hat);
        cpx(c, 11, 1, L->hat); cpx(c, 12, 2, L->hat); /* tail */
        break;
    default: /* hair */
        cfill(c, 5, 0, 6, 2, C_HAIR);
        cpx(c, 4, 1, C_HAIR); cpx(c, 11, 1, C_HAIR);
        break;
    }
}

static void hero_torso(Cnv c, const HeroLook *L) {
    unsigned body = L->bare ? C_SKIN : L->cloth;
    cfill(c, 5, 6, 6, 4, body);                     /* torso */
    cfill(c, 4, 6, 1, 3, body); cfill(c, 11, 6, 1, 3, body); /* arms */
    cpx(c, 4, 9, C_SKIN); cpx(c, 11, 9, C_SKIN);    /* hands */
    cfill(c, 5, 10, 6, 1, L->trim);                 /* belt */
    if (L->bare) { cfill(c, 7, 6, 2, 2, CL(200, 140, 100)); } /* chest shade */
}

static void hero_legs(Cnv c, const HeroLook *L, int pose) {
    unsigned leg = L->leg;
    if (pose == POSE_WALK_A) {
        cfill(c, 5, 11, 2, 3, leg); cfill(c, 5, 14, 3, 1, C_BLACK); /* fwd leg */
        cfill(c, 9, 11, 2, 3, leg); cfill(c, 9, 14, 2, 1, C_BLACK);
    } else if (pose == POSE_WALK_B) {
        cfill(c, 6, 11, 2, 3, leg); cfill(c, 5, 14, 2, 1, C_BLACK);
        cfill(c, 8, 11, 2, 3, leg); cfill(c, 9, 14, 3, 1, C_BLACK);
    } else { /* attack/cast stand */
        cfill(c, 6, 11, 2, 3, leg); cfill(c, 6, 14, 2, 1, C_BLACK);
        cfill(c, 8, 11, 2, 3, leg); cfill(c, 8, 14, 2, 1, C_BLACK);
    }
}

static void gen_hero(Cnv c, int cls, int pose) {
    const HeroLook *L = &LOOKS[cls];
    int ey = 3; /* eye row */

    if (pose == POSE_KO) {
        /* lying on side: head left, body horizontal */
        cfill(c, 1, 9, 4, 4, C_SKIN);               /* head */
        cpx(c, 2, 10, C_BLACK); cpx(c, 3, 11, C_BLACK); /* X eyes */
        cpx(c, 2, 11, C_BLACK); cpx(c, 3, 10, C_BLACK);
        cfill(c, 5, 10, 6, 4, L->bare ? C_SKIN : L->cloth); /* torso */
        cfill(c, 5, 10, 6, 1, L->trim);             /* belt band */
        cfill(c, 11, 11, 4, 2, L->leg);             /* legs */
        cfill(c, 11, 13, 4, 1, C_BLACK);            /* shoes */
        return;
    }

    hero_head(c, cls, L, ey);
    hero_torso(c, L);
    hero_legs(c, L, pose);

    if (pose == POSE_ATTACK) {
        /* raised right arm + weapon */
        cfill(c, 12, 4, 1, 3, L->bare ? C_SKIN : L->cloth);
        cpx(c, 12, 3, C_SKIN);
        if (L->weapon == 0) {        /* sword up */
            cfill(c, 12, 0, 1, 3, C_SILVER);
            cpx(c, 12, 3, C_GOLD);
        } else if (L->weapon == 1) { /* staff up */
            cfill(c, 12, 1, 1, 4, C_BROWN);
            cpx(c, 12, 0, C_GOLD);
        } else {                     /* fist */
            cfill(c, 12, 2, 2, 2, C_SKIN);
        }
    } else if (pose == POSE_CAST) {
        /* both arms raised, staff planted, glow orb */
        cfill(c, 3, 4, 1, 3, L->bare ? C_SKIN : L->cloth);
        cfill(c, 12, 4, 1, 3, L->bare ? C_SKIN : L->cloth);
        cpx(c, 3, 3, C_SKIN); cpx(c, 12, 3, C_SKIN);
        cfill(c, 2, 1, 1, 5, C_BROWN);              /* staff */
        cfill(c, 1, 0, 3, 1, C_GOLD);               /* orb */
        cpx(c, 2, 0, C_WHITE);
    } else {
        /* walk frames: slight arm swing */
        if (pose == POSE_WALK_A) cpx(c, 11, 10, C_SKIN);
        else cpx(c, 4, 10, C_SKIN);
    }
}

/* ---- Regular enemies: 20 distinct 16x16 creature sprites -------------- */

static void eyes2(Cnv c, int y, int x1, int x2, unsigned col) {
    cpx(c, x1, y, col); cpx(c, x2, y, col);
}

static void gen_enemy(Cnv c, int id) {
    switch (id) {
    case ENEMY_IMP: { /* small red imp with horns */
        ccirc(c, 8, 9, 4, C_RED);
        cfill(c, 5, 4, 1, 2, C_RED); cfill(c, 10, 4, 1, 2, C_RED); /* horns */
        cpx(c, 4, 3, C_RED); cpx(c, 11, 3, C_RED);
        eyes2(c, 8, 6, 9, C_GOLD);
        cfill(c, 6, 11, 4, 1, C_BLACK);              /* grin */
        cfill(c, 6, 13, 1, 2, C_RED); cfill(c, 9, 13, 1, 2, C_RED);
        break;
    }
    case ENEMY_WOLF: { /* grey wolf, side view */
        cfill(c, 3, 7, 9, 4, C_ROCK);                /* body */
        cfill(c, 10, 4, 4, 4, C_ROCK);               /* head */
        cfill(c, 10, 3, 1, 2, C_ROCK_DK);            /* ears */
        cfill(c, 12, 3, 1, 2, C_ROCK_DK);
        cpx(c, 11, 5, C_RED);                        /* eye */
        cfill(c, 13, 7, 2, 1, C_WHITE);              /* snout teeth */
        cfill(c, 4, 11, 1, 3, C_ROCK_DK);            /* legs */
        cfill(c, 10, 11, 1, 3, C_ROCK_DK);
        cline(c, 2, 8, 0, 6, C_ROCK_DK);             /* tail */
        break;
    }
    case ENEMY_BONE: { /* white skeleton */
        ccirc(c, 8, 4, 3, C_WHITE);                  /* skull */
        cpx(c, 6, 4, C_BLACK); cpx(c, 9, 4, C_BLACK);
        cfill(c, 7, 7, 2, 5, C_WHITE);               /* spine */
        cline(c, 4, 8, 11, 8, C_WHITE);              /* ribs */
        cline(c, 5, 10, 10, 10, C_SILVER);
        cfill(c, 6, 12, 1, 3, C_WHITE);              /* legs */
        cfill(c, 9, 12, 1, 3, C_WHITE);
        break;
    }
    case ENEMY_PIRATE: { /* bandana + eye patch + saber */
        cfill(c, 5, 2, 6, 4, C_SKIN);
        cfill(c, 4, 1, 8, 2, C_RED);                 /* bandana */
        cpx(c, 6, 4, C_BLACK);                       /* eye patch */
        cpx(c, 9, 4, C_BLACK);
        cfill(c, 5, 6, 6, 5, CL(120, 40, 40));       /* coat */
        cfill(c, 4, 6, 1, 4, CL(120, 40, 40));
        cfill(c, 11, 6, 1, 4, C_SKIN);               /* saber arm */
        cfill(c, 12, 2, 1, 5, C_SILVER);             /* saber */
        cfill(c, 6, 11, 2, 3, C_DARKBLUE);
        cfill(c, 9, 11, 2, 3, C_DARKBLUE);
        break;
    }
    case ENEMY_CREEP: { /* green slime blob */
        ccirc(c, 8, 10, 5, C_GREEN);
        cfill(c, 4, 12, 8, 3, C_GREEN);
        eyes2(c, 9, 6, 9, C_BLACK);
        cpx(c, 6, 6, CL(140, 220, 140));             /* shine */
        break;
    }
    case ENEMY_MAD_PONY: { /* brown horse */
        cfill(c, 3, 7, 8, 4, C_BROWN);               /* body */
        cfill(c, 9, 4, 4, 5, C_BROWN);               /* head */
        cfill(c, 9, 2, 1, 2, C_DARKWOOD);            /* ears */
        cfill(c, 11, 2, 1, 2, C_DARKWOOD);
        cpx(c, 10, 5, C_RED);                        /* mad eye */
        cfill(c, 8, 3, 3, 2, C_DARKWOOD);            /* mane */
        cfill(c, 4, 11, 1, 3, C_DARKWOOD);
        cfill(c, 9, 11, 1, 3, C_DARKWOOD);
        break;
    }
    case ENEMY_SAHAG: { /* fish-man */
        ccirc(c, 8, 6, 3, CL(40, 120, 120));         /* head */
        cpx(c, 6, 5, C_GOLD); cpx(c, 9, 5, C_GOLD);
        cfill(c, 5, 9, 6, 5, CL(40, 120, 120));      /* torso */
        cfill(c, 3, 9, 2, 1, CL(40, 120, 120));      /* fins/arms */
        cfill(c, 11, 9, 2, 1, CL(40, 120, 120));
        cfill(c, 6, 14, 1, 2, CL(30, 90, 90));
        cfill(c, 9, 14, 1, 2, CL(30, 90, 90));
        cfill(c, 7, 8, 2, 1, CL(20, 70, 70));        /* gills */
        break;
    }
    case ENEMY_SHARK: { /* grey shark */
        ccirc(c, 8, 9, 5, C_ROCK);
        cfill(c, 3, 9, 10, 3, C_ROCK);
        cfill(c, 7, 3, 2, 4, C_ROCK_DK);             /* dorsal fin */
        cfill(c, 4, 6, 1, 1, C_WHITE);               /* eye glint */
        cpx(c, 5, 7, C_BLACK);
        cfill(c, 10, 11, 4, 1, C_WHITE);             /* teeth */
        cpx(c, 11, 12, C_WHITE); cpx(c, 13, 12, C_WHITE);
        break;
    }
    case ENEMY_OGRE: { /* big green brute */
        ccirc(c, 8, 5, 3, C_GREEN);                  /* head */
        eyes2(c, 4, 6, 9, C_RED);
        cfill(c, 4, 8, 8, 6, C_GREEN);               /* huge torso */
        cfill(c, 3, 8, 1, 5, C_GREEN);               /* arms */
        cfill(c, 12, 8, 1, 5, C_GREEN);
        cfill(c, 5, 14, 2, 2, C_GRASS_DK);
        cfill(c, 9, 14, 2, 2, C_GRASS_DK);
        cfill(c, 6, 11, 4, 1, C_GRASS_DK);           /* belt */
        break;
    }
    case ENEMY_SHADOW: { /* dark wisp */
        ccirc(c, 8, 8, 5, CL(40, 24, 64));
        ccirc(c, 8, 8, 3, CL(64, 40, 96));
        cpx(c, 6, 7, C_RED); cpx(c, 9, 7, C_RED);    /* eyes */
        cpx(c, 4, 13, CL(40, 24, 64));               /* trailing wisps */
        cpx(c, 8, 14, CL(40, 24, 64));
        cpx(c, 12, 13, CL(40, 24, 64));
        break;
    }
    case ENEMY_GHOUL: { /* grey-green zombie */
        ccirc(c, 8, 5, 3, CL(150, 170, 140));
        eyes2(c, 4, 6, 9, C_RED);
        cfill(c, 5, 8, 6, 5, CL(110, 120, 100));     /* ragged torso */
        cfill(c, 4, 8, 1, 4, CL(150, 170, 140));     /* bony arms */
        cfill(c, 11, 8, 1, 4, CL(150, 170, 140));
        cfill(c, 6, 13, 1, 3, CL(110, 120, 100));
        cfill(c, 9, 13, 1, 3, CL(110, 120, 100));
        cpx(c, 7, 10, CL(80, 90, 70));               /* wound */
        break;
    }
    case ENEMY_WIZARD: { /* hooded enemy caster */
        cfill(c, 4, 1, 8, 3, C_PURPLE);              /* wide hat */
        cfill(c, 6, 0, 4, 1, C_PURPLE);
        cfill(c, 5, 4, 6, 3, C_SKIN);
        eyes2(c, 5, 6, 9, C_BLACK);
        cfill(c, 4, 7, 8, 7, C_PURPLE);              /* robe */
        cfill(c, 3, 8, 1, 4, C_PURPLE);
        cfill(c, 12, 8, 1, 4, C_PURPLE);
        cfill(c, 13, 5, 1, 7, C_BROWN);              /* staff */
        cpx(c, 13, 4, C_GOLD);
        break;
    }
    case ENEMY_EARTH: { /* rocky golem */
        cfill(c, 5, 3, 6, 5, C_ROCK);                /* head */
        eyes2(c, 5, 6, 9, C_GOLD);
        cfill(c, 4, 8, 8, 6, C_ROCK);                /* body */
        cfill(c, 2, 8, 2, 5, C_ROCK_DK);             /* arms */
        cfill(c, 12, 8, 2, 5, C_ROCK_DK);
        cfill(c, 5, 14, 2, 2, C_ROCK_DK);
        cfill(c, 9, 14, 2, 2, C_ROCK_DK);
        cpx(c, 6, 10, C_ROCK_HI); cpx(c, 9, 12, C_ROCK_HI); /* cracks */
        break;
    }
    case ENEMY_FIRE: { /* flame elemental */
        ccirc(c, 8, 10, 4, C_RED);
        cfill(c, 6, 5, 4, 5, C_RED);                 /* flame body */
        cfill(c, 7, 3, 2, 3, C_RED_HI);              /* flame tip */
        cpx(c, 8, 2, C_GOLD);
        eyes2(c, 9, 6, 9, C_GOLD);
        cfill(c, 5, 13, 6, 2, C_RED_HI);
        break;
    }
    case ENEMY_RED_GIANT: { /* big red humanoid */
        ccirc(c, 8, 4, 3, CL(176, 40, 32));
        eyes2(c, 3, 6, 9, C_GOLD);
        cfill(c, 4, 7, 8, 7, CL(176, 40, 32));       /* torso */
        cfill(c, 3, 7, 1, 6, CL(176, 40, 32));
        cfill(c, 12, 7, 1, 6, CL(176, 40, 32));
        cfill(c, 5, 14, 2, 2, CL(120, 24, 24));
        cfill(c, 9, 14, 2, 2, CL(120, 24, 24));
        cfill(c, 6, 6, 4, 1, CL(220, 80, 64));       /* shoulder highlight */
        break;
    }
    case ENEMY_SORCERER: { /* dark sorcerer */
        cfill(c, 5, 1, 6, 4, CL(60, 32, 96));        /* hood */
        cfill(c, 6, 3, 4, 2, C_BLACK);               /* shadow face */
        cpx(c, 6, 4, C_RED); cpx(c, 9, 4, C_RED);
        cfill(c, 4, 5, 8, 9, CL(60, 32, 96));        /* robe */
        cfill(c, 3, 6, 1, 5, CL(60, 32, 96));
        cfill(c, 12, 6, 1, 5, CL(60, 32, 96));
        cfill(c, 2, 3, 1, 9, C_BROWN);               /* staff */
        ccirc(c, 2, 2, 1, C_PURPLE);
        break;
    }
    case ENEMY_FROST_DRAGON: { /* white/blue dragon */
        cfill(c, 3, 8, 8, 4, C_WHITE);               /* body */
        cfill(c, 9, 5, 5, 4, C_WHITE);               /* neck/head */
        cfill(c, 12, 4, 2, 2, C_WHITE);
        cpx(c, 12, 5, CL(60, 120, 240));             /* eye */
        cfill(c, 5, 5, 4, 3, CL(140, 190, 250));     /* wing */
        cfill(c, 4, 12, 1, 3, C_SILVER);             /* legs */
        cfill(c, 9, 12, 1, 3, C_SILVER);
        cline(c, 2, 9, 0, 7, C_SILVER);              /* tail */
        break;
    }
    case ENEMY_BLUE_DRAGON: { /* blue dragon */
        cfill(c, 3, 8, 8, 4, CL(40, 80, 200));
        cfill(c, 9, 5, 5, 4, CL(40, 80, 200));
        cfill(c, 12, 4, 2, 2, CL(40, 80, 200));
        cpx(c, 12, 5, C_GOLD);
        cfill(c, 5, 5, 4, 3, CL(30, 60, 160));       /* wing */
        cfill(c, 4, 12, 1, 3, CL(30, 60, 160));
        cfill(c, 9, 12, 1, 3, CL(30, 60, 160));
        cline(c, 2, 9, 0, 7, CL(30, 60, 160));
        break;
    }
    case ENEMY_GAS_DRAGON: { /* green gas dragon */
        ccirc(c, 8, 9, 5, CL(90, 160, 80));          /* gaseous body */
        ccirc(c, 11, 5, 3, CL(90, 160, 80));         /* head */
        cpx(c, 11, 4, C_BLACK); cpx(c, 13, 4, C_BLACK);
        cfill(c, 4, 5, 3, 3, CL(70, 130, 60));       /* wing */
        cpx(c, 3, 13, CL(120, 190, 110));            /* gas puffs */
        cpx(c, 12, 12, CL(120, 190, 110));
        cpx(c, 7, 3, CL(120, 190, 110));
        break;
    }
    case ENEMY_WAR_MECH: { /* steel war mech */
        cfill(c, 5, 2, 6, 4, C_STEEL);               /* head block */
        cfill(c, 6, 3, 4, 2, C_BLACK);               /* visor */
        cpx(c, 7, 4, C_RED); cpx(c, 9, 4, C_RED);
        cfill(c, 4, 6, 8, 6, C_STEEL);               /* torso */
        cfill(c, 2, 6, 2, 5, C_ROCK_DK);             /* arms */
        cfill(c, 12, 6, 2, 5, C_ROCK_DK);
        cfill(c, 5, 12, 2, 4, C_ROCK_DK);            /* legs */
        cfill(c, 9, 12, 2, 4, C_ROCK_DK);
        cfill(c, 6, 8, 4, 1, C_GOLD);                /* chest light */
        break;
    }
    default:
        ccirc(c, 8, 8, 5, C_ROCK);
        break;
    }
}

/* ---- Vehicles: ship / canoe / airship (16x16, 2 frames) --------------- */

static void gen_vehicle(Cnv c, int v, int frame) {
    if (v == VEHICLE_SHIP) {
        cfill(c, 2, 10, 12, 3, C_BROWN);             /* hull */
        cfill(c, 1, 9, 14, 1, C_DARKWOOD);
        cfill(c, 7, 3, 1, 7, C_DARKWOOD);            /* mast */
        cfill(c, 8, 4, 4, 5, C_WHITE);               /* sail */
        cfill(c, 8, 4, 4, 1, C_SILVER);
        cpx(c, 3, 8, C_GOLD);                        /* lantern */
        /* wake animation */
        int ph = frame ? 1 : 0;
        for (int i = 0; i < 14; i++) {
            if ((i + ph) % 3 == 0) cpx(c, 1 + i, 14, C_RIVER_HI);
            if ((i + ph) % 4 == 1) cpx(c, 1 + i, 15, C_OCEAN_HI);
        }
    } else if (v == VEHICLE_CANOE) {
        cfill(c, 3, 10, 10, 2, C_DARKWOOD);          /* hull */
        cfill(c, 2, 9, 12, 1, C_BROWN);
        cfill(c, 4, 9, 8, 1, CL(60, 40, 20));        /* inner */
        int ph = frame ? 1 : 0;                      /* paddler bob */
        cfill(c, 7, 5 + ph, 2, 3, C_SKIN);           /* paddler */
        cfill(c, 7, 4 + ph, 2, 1, C_HAIR);
        cline(c, 4, 6 + ph, 11, 11, C_BROWN);        /* paddle */
        cpx(c, 11, 11, C_DARKWOOD);
        cpx(c, 2, 13, C_RIVER_HI); cpx(c, 13, 13, C_RIVER_HI); /* splash */
    } else { /* airship */
        ccirc(c, 8, 5, 4, C_RED);                    /* balloon */
        cfill(c, 5, 4, 7, 2, C_RED_HI);
        cfill(c, 4, 9, 8, 3, C_STEEL);               /* gondola */
        cfill(c, 5, 12, 6, 1, C_ROCK_DK);
        cfill(c, 5, 8, 1, 1, C_STEEL);               /* struts */
        cfill(c, 10, 8, 1, 1, C_STEEL);
        cpx(c, 7, 10, C_GOLD);                       /* window */
        /* propeller: flips between frames */
        if (frame) { cfill(c, 12, 4, 1, 4, C_SILVER); }
        else       { cfill(c, 11, 5, 3, 1, C_SILVER); }
        cpx(c, 12, 5, C_BLACK);
    }
}

/* ---- Bosses: 32x32 (12 lesser) + 48x48 Chaos -------------------------- */

static void gen_boss(Cnv c, int id) {
    int sz = (id == BOSS_CHAOS) ? 48 : 32;
    int cx = sz / 2;

    switch (id) {
    case BOSS_GARLAND: { /* winged demon head */
        ccirc(c, cx, cx, sz / 3, CL(150, 32, 32));   /* head */
        ccirc(c, cx, cx - 2, sz / 4, CL(190, 48, 40));
        cfill(c, cx - 6, cx - 4, 4, 3, C_GOLD);      /* eyes */
        cfill(c, cx + 2, cx - 4, 4, 3, C_GOLD);
        cpx(c, cx - 5, cx - 3, C_BLACK); cpx(c, cx + 3, cx - 3, C_BLACK);
        cfill(c, cx - 5, cx + 4, 10, 2, C_BLACK);    /* mouth */
        cpx(c, cx - 4, cx + 3, C_WHITE); cpx(c, cx + 3, cx + 3, C_WHITE); /* fangs */
        /* wings */
        cfill(c, 1, cx - 6, 6, 10, CL(90, 20, 20));
        cfill(c, sz - 7, cx - 6, 6, 10, CL(90, 20, 20));
        cpx(c, 2, cx - 8, CL(90, 20, 20)); cpx(c, sz - 3, cx - 8, CL(90, 20, 20));
        /* horns */
        cfill(c, cx - 7, cx - sz / 3 - 3, 2, 4, CL(220, 200, 160));
        cfill(c, cx + 5, cx - sz / 3 - 3, 2, 4, CL(220, 200, 160));
        break;
    }
    case BOSS_ASTOS: { /* stone idol golem */
        cfill(c, cx - 8, 4, 16, 10, C_ROCK);         /* head */
        cfill(c, cx - 6, 7, 4, 3, C_BLACK);          /* eye sockets */
        cfill(c, cx + 2, 7, 4, 3, C_BLACK);
        cpx(c, cx - 5, 8, C_GOLD); cpx(c, cx + 3, 8, C_GOLD);
        cfill(c, cx - 5, 12, 10, 2, C_ROCK_DK);      /* mouth slit */
        cfill(c, cx - 10, 14, 20, 12, C_ROCK);       /* body */
        cfill(c, cx - 13, 15, 3, 9, C_ROCK_DK);      /* arms */
        cfill(c, cx + 10, 15, 3, 9, C_ROCK_DK);
        cfill(c, cx - 8, 26, 6, 5, C_ROCK_DK);       /* legs */
        cfill(c, cx + 2, 26, 6, 5, C_ROCK_DK);
        cpx(c, cx - 2, 18, C_ROCK_HI); cpx(c, cx + 1, 21, C_ROCK_HI);
        break;
    }
    case BOSS_VAMPIRE: { /* caped noble */
        cfill(c, cx - 10, 6, 20, 20, CL(30, 8, 16)); /* cape */
        cfill(c, cx - 8, 8, 16, 16, CL(120, 16, 24));/* cape lining */
        ccirc(c, cx, 8, 5, CL(220, 200, 190));       /* pale head */
        cfill(c, cx - 4, 3, 8, 3, C_BLACK);          /* hair */
        cpx(c, cx - 3, 7, C_RED); cpx(c, cx + 2, 7, C_RED); /* eyes */
        cpx(c, cx - 2, 10, C_WHITE); cpx(c, cx + 1, 10, C_WHITE); /* fangs */
        cfill(c, cx - 3, 13, 6, 8, C_BLACK);         /* body suit */
        cpx(c, cx, 15, C_RED);                       /* gem */
        break;
    }
    case BOSS_LICH_1:
    case BOSS_LICH_2: { /* skeleton lord, robe color differs */
        unsigned robe = (id == BOSS_LICH_1) ? CL(40, 60, 160) : CL(120, 40, 160);
        ccirc(c, cx, 8, 5, C_WHITE);                 /* skull */
        cfill(c, cx - 4, 6, 3, 3, C_BLACK);
        cfill(c, cx + 1, 6, 3, 3, C_BLACK);
        cpx(c, cx - 3, 7, C_RED); cpx(c, cx + 2, 7, C_RED);
        cfill(c, cx - 2, 11, 4, 2, C_SILVER);        /* jaw */
        cfill(c, cx - 9, 13, 18, 15, robe);          /* robe */
        cfill(c, cx - 12, 14, 3, 10, robe);          /* sleeves */
        cfill(c, cx + 9, 14, 3, 10, robe);
        cfill(c, cx - 1, 13, 2, 15, C_WHITE);        /* bone trim */
        break;
    }
    case BOSS_KARY_1:
    case BOSS_KARY_2: { /* fish demon, color differs */
        unsigned skin = (id == BOSS_KARY_1) ? CL(40, 130, 90) : CL(170, 60, 40);
        ccirc(c, cx, 10, 8, skin);                   /* head */
        cfill(c, cx - 10, 16, 20, 12, skin);         /* body */
        cfill(c, cx - 5, 7, 4, 4, C_GOLD);           /* eyes */
        cfill(c, cx + 1, 7, 4, 4, C_GOLD);
        cpx(c, cx - 4, 8, C_BLACK); cpx(c, cx + 2, 8, C_BLACK);
        cfill(c, cx - 6, 14, 12, 3, CL(20, 60, 40)); /* mouth */
        cpx(c, cx - 5, 13, C_WHITE); cpx(c, cx + 4, 13, C_WHITE); /* fangs */
        cfill(c, cx - 14, 12, 4, 8, skin);           /* fins */
        cfill(c, cx + 10, 12, 4, 8, skin);
        break;
    }
    case BOSS_KRAKEN_1:
    case BOSS_KRAKEN_2: { /* tentacled horror, color differs */
        unsigned body = (id == BOSS_KRAKEN_1) ? CL(120, 80, 50) : CL(60, 90, 160);
        ccirc(c, cx, 9, 7, body);                    /* head */
        cfill(c, cx - 4, 7, 3, 3, C_GOLD);           /* eyes */
        cfill(c, cx + 1, 7, 3, 3, C_GOLD);
        cpx(c, cx - 3, 8, C_BLACK); cpx(c, cx + 2, 8, C_BLACK);
        cfill(c, cx - 3, 12, 6, 2, C_BLACK);         /* maw */
        /* tentacles */
        for (int i = -3; i <= 3; i++) {
            int tx = cx + i * 4;
            cline(c, tx, 16, tx + i, 28, body);
            cpx(c, tx + i, 29, body);
        }
        break;
    }
    case BOSS_TIAMAT_1:
    case BOSS_TIAMAT_2: { /* great serpent, color differs */
        unsigned sc = (id == BOSS_TIAMAT_1) ? CL(40, 140, 60) : CL(180, 60, 40);
        ccirc(c, cx, 7, 6, sc);                      /* head */
        cfill(c, cx - 4, 5, 3, 2, C_GOLD);           /* eyes */
        cfill(c, cx + 1, 5, 3, 2, C_GOLD);
        cpx(c, cx - 3, 6, C_BLACK); cpx(c, cx + 2, 6, C_BLACK);
        cfill(c, cx - 2, 10, 4, 1, C_WHITE);         /* fangs */
        /* coiled body */
        for (int k = 0; k < 3; k++) {
            int yy = 15 + k * 5;
            cfill(c, 4 + k * 2, yy, sz - 8 - k * 4, 4, sc);
            cfill(c, 6 + k * 2, yy, sz - 12 - k * 4, 1, CL(20, 80, 40));
        }
        break;
    }
    case BOSS_CHAOS: { /* 48x48 great demon king */
        /* wings */
        cfill(c, 2, 12, 12, 18, CL(70, 16, 24));
        cfill(c, sz - 14, 12, 12, 18, CL(70, 16, 24));
        cpx(c, 3, 8, CL(70, 16, 24)); cpx(c, sz - 4, 8, CL(70, 16, 24));
        /* body */
        cfill(c, cx - 10, 16, 20, 22, CL(150, 24, 32));
        cfill(c, cx - 8, 18, 16, 4, CL(190, 40, 48));
        /* head */
        ccirc(c, cx, 10, 9, CL(150, 24, 32));
        cfill(c, cx - 12, 0, 3, 8, CL(230, 210, 170));   /* horns */
        cfill(c, cx + 9, 0, 3, 8, CL(230, 210, 170));
        cpx(c, cx - 13, 0, CL(230, 210, 170)); cpx(c, cx + 10, 0, CL(230, 210, 170));
        cfill(c, cx - 6, 7, 5, 4, C_GOLD);           /* eyes */
        cfill(c, cx + 1, 7, 5, 4, C_GOLD);
        cpx(c, cx - 5, 8, C_BLACK); cpx(c, cx + 3, 8, C_BLACK);
        cfill(c, cx - 5, 15, 10, 3, C_BLACK);        /* mouth */
        cpx(c, cx - 4, 14, C_WHITE); cpx(c, cx + 3, 14, C_WHITE);
        /* arms + legs */
        cfill(c, cx - 14, 18, 4, 12, CL(150, 24, 32));
        cfill(c, cx + 10, 18, 4, 12, CL(150, 24, 32));
        cfill(c, cx - 8, 38, 6, 8, CL(110, 16, 24));
        cfill(c, cx + 2, 38, 6, 8, CL(110, 16, 24));
        break;
    }
    case BOSS_EYE: { /* giant eye (Ice Cave) */
        ccirc(c, cx, cx, sz / 2 - 2, CL(200, 60, 60));   /* outer */
        ccirc(c, cx, cx, sz / 2 - 6, CL(240, 230, 220)); /* sclera */
        ccirc(c, cx, cx, sz / 4 - 2, CL(40, 120, 200));  /* iris */
        ccirc(c, cx, cx, sz / 8, C_BLACK);               /* pupil */
        cpx(c, cx - 2, cx - 4, C_WHITE);
        /* veins */
        cline(c, 4, cx - 6, cx - sz / 3, cx - 2, CL(160, 40, 40));
        cline(c, sz - 5, cx + 4, cx + sz / 3, cx + 1, CL(160, 40, 40));
        break;
    }
    default:
        ccirc(c, cx, cx, sz / 3, C_ROCK);
        break;
    }
}

/* ---- Public draw API --------------------------------------------------- */

static void spr_blit(int slot, int x, int y) {
    if (slot < 0 || slot >= g_nspr) return;
    const SprRect *r = &g_rect[slot];
    Rectangle src = { (float)r->x, (float)r->y, (float)r->w, (float)r->h };
    Rectangle dst = { (float)x, (float)y, (float)r->w, (float)r->h };
    DrawTexturePro(g_atlas, src, dst, (Vector2){ 0, 0 }, 0.0f, WHITE);
}

void sprites_draw_tile(TileType t, int x, int y, int frame) {
    if (t < TILE_OCEAN || t > TILE_TOWER) return;
    spr_blit(TILE_SLOT(t, frame & 1), x, y);
}

void sprites_draw_hero(HeroClass cls, int x, int y, int pose) {
    if (cls < 0 || cls >= 12) return;
    if (pose < 0 || pose > 4) pose = 0;
    spr_blit(HERO_SLOT(cls, pose), x, y);
}

void sprites_draw_enemy(EnemyId id, int x, int y, int frame) {
    if (id < 0 || id >= 20) return;
    /* idle bob: shift up 1px on frame 1 */
    spr_blit(ENEMY_SLOT(id), x, y - (frame & 1));
}

void sprites_draw_boss(BossId id, int x, int y, int frame) {
    if (id < 0 || id >= 13) return;
    spr_blit(BOSS_SLOT(id), x, y - (frame & 1));
}

void sprites_draw_vehicle(VehicleType v, int x, int y, int frame) {
    if (v < VEHICLE_SHIP || v > VEHICLE_AIRSHIP) return;
    spr_blit(VEH_SLOT(v, frame & 1), x, y);
}