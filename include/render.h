#ifndef FF1_RENDER_H
#define FF1_RENDER_H

/*
 * NES-style presentation helpers for ff1_reimagine.
 * Raylib is allowed in this file (render.c is presentation layer).
 * All drawing happens onto the active 256x240 canvas texture.
 */

#include "game_types.h"
#include "raylib.h"

/* Draw one 16x16 overworld tile at screen (x, y) with procedural NES art. */
void render_tile(TileType t, int x, int y);

/* Draw an 8x8 party/enemy token (colored sprite with border + eyes). */
void render_token(int x, int y, Color fill);

/* Draw an NES-style UI window: dark fill + white double border. */
void render_ui_box(int x, int y, int w, int h);

/* Draw a horizontal HP/MP bar. value/max scaled into w pixels. */
void render_bar(int x, int y, int w, int h, int value, int max_val);

/* Short display name for a tile (debug overlay). */
const char *render_tile_name(TileType t);

#endif /* FF1_RENDER_H */