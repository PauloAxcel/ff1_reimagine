#include "render.h"
#include "sprites.h"

/* =====================================================================
 * NES-style procedural tile/token/UI drawing (render.c — raylib allowed).
 * Deterministic per-coordinate noise keeps textures stable frame-to-frame.
 * ===================================================================== */

static unsigned tile_noise(int x, int y, unsigned salt) {
    unsigned h = (unsigned)x * 374467 + (unsigned)y * 668265263 + salt * 2246822519u;
    h ^= h >> 13; h *= 1274126177u; h ^= h >> 16;
    return h;
}

static void px(int x, int y, Color c) { DrawRectangle(x, y, 1, 1, c); }

void render_tile(TileType t, int x, int y) {
    /* M9: prefer the real NES sprite atlas when it is loaded. */
    if (sprites_ready()) {
        sprites_draw_tile(t, x, y, sprites_anim_frame());
        return;
    }
    Color base, spec;
    switch (t) {
    case TILE_OCEAN:        base = (Color){ 0, 0, 168, 255 };   spec = (Color){ 64, 64, 232, 255 }; break;
    case TILE_RIVER:        base = (Color){ 48, 120, 240, 255 }; spec = (Color){ 128, 184, 255, 255 }; break;
    case TILE_GRASS:        base = (Color){ 0, 144, 0, 255 };   spec = (Color){ 0, 104, 0, 255 }; break;
    case TILE_FOREST:       base = (Color){ 0, 112, 0, 255 };   spec = (Color){ 0, 72, 0, 255 }; break;
    case TILE_DESERT:       base = (Color){ 236, 200, 116, 255 }; spec = (Color){ 196, 156, 76, 255 }; break;
    case TILE_MARSH:        base = (Color){ 88, 116, 56, 255 }; spec = (Color){ 56, 80, 32, 255 }; break;
    case TILE_MOUNTAIN:     base = (Color){ 124, 124, 124, 255 }; spec = (Color){ 188, 188, 188, 255 }; break;
    case TILE_BRIDGE:       base = (Color){ 164, 100, 48, 255 }; spec = (Color){ 116, 68, 28, 255 }; break;
    case TILE_CANAL_BLOCKED: base = (Color){ 96, 108, 148, 255 }; spec = (Color){ 60, 68, 100, 255 }; break;
    case TILE_TOWN:         base = (Color){ 224, 180, 120, 255 }; spec = (Color){ 160, 40, 40, 255 }; break;
    case TILE_CASTLE:       base = (Color){ 156, 156, 172, 255 }; spec = (Color){ 96, 96, 116, 255 }; break;
    case TILE_CAVE:         base = (Color){ 108, 76, 40, 255 }; spec = (Color){ 24, 12, 4, 255 }; break;
    case TILE_VOLCANO:      base = (Color){ 132, 60, 44, 255 }; spec = (Color){ 236, 96, 24, 255 }; break;
    case TILE_TOWER:        base = (Color){ 108, 44, 156, 255 }; spec = (Color){ 232, 216, 64, 255 }; break;
    default:                base = (Color){ 0, 0, 0, 255 };     spec = base; break;
    }
    DrawRectangle(x, y, TILE_SIZE, TILE_SIZE, base);

    unsigned n0 = tile_noise(x, y, (unsigned)t);
    switch (t) {
    case TILE_OCEAN:
        if ((n0 & 7) == 0) { px(x + 3, y + 6, spec); px(x + 4, y + 6, spec); px(x + 10, y + 11, spec); }
        break;
    case TILE_RIVER:
        px(x + (int)(n0 % 12) + 2, y + 4, spec);
        px(x + (int)((n0 >> 8) % 12) + 2, y + 11, spec);
        break;
    case TILE_GRASS:
        if ((n0 & 3) == 0) { px(x + (int)((n0 >> 4) % 14) + 1, y + (int)((n0 >> 12) % 14) + 1, spec); }
        break;
    case TILE_FOREST: {
        /* two canopy blobs */
        DrawCircle(x + 5, y + 6, 4, spec);
        DrawCircle(x + 11, y + 11, 4, spec);
        break;
    }
    case TILE_DESERT:
        if ((n0 & 7) == 0) px(x + (int)((n0 >> 4) % 14) + 1, y + (int)((n0 >> 12) % 14) + 1, spec);
        break;
    case TILE_MARSH:
        if ((n0 & 3) == 1) { DrawRectangle(x + 2, y + 8, 5, 3, spec); DrawRectangle(x + 9, y + 3, 4, 3, spec); }
        break;
    case TILE_MOUNTAIN:
        DrawTriangle((Vector2){ (float)x + 8, (float)y + 2 },
                     (Vector2){ (float)x + 1, (float)y + 13 },
                     (Vector2){ (float)x + 15, (float)y + 13 }, spec);
        break;
    case TILE_BRIDGE:
        DrawRectangle(x, y + 3, TILE_SIZE, 2, spec);
        DrawRectangle(x, y + 11, TILE_SIZE, 2, spec);
        break;
    case TILE_CANAL_BLOCKED:
        DrawRectangle(x + 6, y, 4, TILE_SIZE, spec);
        break;
    case TILE_TOWN:
        DrawRectangle(x + 2, y + 2, 12, 5, spec);           /* roof */
        DrawRectangle(x + 6, y + 9, 4, 5, (Color){ 80, 48, 16, 255 }); /* door */
        break;
    case TILE_CASTLE:
        DrawRectangle(x + 1, y + 1, 3, 3, spec);
        DrawRectangle(x + 7, y + 1, 3, 3, spec);
        DrawRectangle(x + 12, y + 1, 3, 3, spec);
        DrawRectangle(x + 5, y + 8, 6, 8, (Color){ 40, 40, 56, 255 }); /* gate */
        break;
    case TILE_CAVE:
        DrawCircle(x + 8, y + 10, 6, spec);
        break;
    case TILE_VOLCANO:
        DrawCircle(x + 8, y + 5, 4, spec);
        break;
    case TILE_TOWER:
        DrawRectangle(x + 6, y + 4, 4, 4, spec);
        DrawRectangle(x + 7, y + 10, 2, 4, (Color){ 24, 8, 40, 255 });
        break;
    default:
        break;
    }
}

void render_token(int x, int y, Color fill) {
    DrawRectangle(x, y, 8, 8, fill);
    DrawRectangleLines(x, y, 8, 8, BLACK);
    px(x + 2, y + 3, WHITE);
    px(x + 5, y + 3, WHITE);
}

void render_ui_box(int x, int y, int w, int h) {
    DrawRectangle(x, y, w, h, (Color){ 0, 0, 40, 255 });
    DrawRectangleLinesEx((Rectangle){ (float)x, (float)y, (float)w, (float)h }, 2.0f, WHITE);
    DrawRectangleLinesEx((Rectangle){ (float)x + 3, (float)y + 3, (float)w - 6, (float)h - 6 }, 1.0f,
                         (Color){ 120, 120, 200, 255 });
}

void render_bar(int x, int y, int w, int h, int value, int max_val) {
    if (max_val <= 0) max_val = 1;
    int frac = value * w / max_val;
    if (frac < 0) frac = 0;
    if (frac > w) frac = w;
    DrawRectangle(x, y, w, h, (Color){ 64, 0, 0, 255 });
    Color c = (value * 4 > max_val) ? (Color){ 0, 200, 0, 255 }
              : (value * 2 > max_val) ? YELLOW : RED;
    DrawRectangle(x, y, frac, h, c);
}

const char *render_tile_name(TileType t) {
    switch (t) {
    case TILE_OCEAN: return "OCEAN";
    case TILE_RIVER: return "RIVER";
    case TILE_GRASS: return "GRASS";
    case TILE_FOREST: return "FOREST";
    case TILE_DESERT: return "DESERT";
    case TILE_MARSH: return "MARSH";
    case TILE_MOUNTAIN: return "MOUNTAIN";
    case TILE_BRIDGE: return "BRIDGE";
    case TILE_CANAL_BLOCKED: return "CANAL";
    case TILE_TOWN: return "TOWN";
    case TILE_CASTLE: return "CASTLE";
    case TILE_CAVE: return "CAVE";
    case TILE_VOLCANO: return "VOLCANO";
    case TILE_TOWER: return "TOWER";
    default: return "???";
    }
}