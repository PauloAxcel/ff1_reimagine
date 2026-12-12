#ifndef FF1_CORE_SAVE_H
#define FF1_CORE_SAVE_H

/*
 * Save/load system for ff1_reimagine (M8, C99, no raylib).
 *
 * Three slots: saves/slot0.sav .. saves/slot2.sav. Each file carries a
 * 16-byte header (magic "FF1S", version, payload length, CRC32) followed
 * by a fixed-width serialized PartyState payload. Loads validate the magic,
 * version, length and CRC32 before restoring the party. Static memory only.
 */

#include "game_types.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SAVE_MAGIC   0x46463153u /* 'F','F','1','S' */
#define SAVE_VERSION 1u
#define SAVE_SLOTS   3

/* Build the path "saves/slotN.sav" into buf. False if slot out of range. */
bool save_slot_path(int slot, char *buf, int buflen);

/* True if slot N holds a readable, validated save file. */
bool save_slot_exists(int slot);

/* Write the party to slot N (creating saves/ if needed). False on IO error. */
bool save_write_slot(int slot, const PartyState *ps);

/* Read slot N into ps. Validates magic/version/length/CRC32. */
bool save_read_slot(int slot, PartyState *ps);

/* CRC32 (IEEE 84.4, reflected polynomial 0xEDB88320) over len bytes. */
uint32_t save_crc32(const unsigned char *data, size_t len);

#endif /* FF1_CORE_SAVE_H */