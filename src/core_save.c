#include "core_save.h"
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define SAVE_MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define SAVE_MKDIR(p) mkdir((p), 0775)
#endif

/* =====================================================================
 * Save system: 3 slots, magic header + CRC32 validation. Static memory
 * only (no malloc); all core logic is pure C99 + stdio.
 * ===================================================================== */

#define SAVE_BLOB_MAX 4096 /* serialized PartyState never approaches this */

static unsigned char g_blob[SAVE_BLOB_MAX];

/* ---- CRC32 (IEEE 84.4, reflected 0xEDB88320) ---- */
uint32_t save_crc32(const unsigned char *data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++)
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)(-(int)(crc & 1u)));
    }
    return ~crc;
}

/* ---- little-endian byte writer over a static buffer ---- */
typedef struct { unsigned char *p; size_t n, cap; bool err; } Sw;

static void sw_raw(Sw *w, const void *src, size_t n) {
    if (w->err || w->n + n > w->cap) { w->err = true; return; }
    memcpy(w->p + w->n, src, n);
    w->n += n;
}
static void sw_u8 (Sw *w, unsigned v) { unsigned char b = (unsigned char)v; sw_raw(w, &b, 1); }
static void sw_u32(Sw *w, uint32_t v) {
    unsigned char b[4] = { (unsigned char)(v), (unsigned char)(v >> 8),
                           (unsigned char)(v >> 16), (unsigned char)(v >> 24) };
    sw_raw(w, b, 4);
}
static void sw_i32(Sw *w, int v) { sw_u32(w, (uint32_t)v); }
static void sw_u32_raw(unsigned char *dst, uint32_t v) {
    dst[0] = (unsigned char)(v);
    dst[1] = (unsigned char)(v >> 8);
    dst[2] = (unsigned char)(v >> 16);
    dst[3] = (unsigned char)(v >> 24);
}
static void sw_f64(Sw *w, double v) { uint64_t u; memcpy(&u, &v, 8);
    unsigned char b[8];
    for (int i = 0; i < 8; i++) b[i] = (unsigned char)(u >> (8 * i));
    sw_raw(w, b, 8);
}

/* ---- little-endian byte reader ---- */
typedef struct { const unsigned char *p; size_t n, pos; bool err; } Sr;

static unsigned rd_u8(Sr *r) {
    if (r->err || r->pos + 1 > r->n) { r->err = true; return 0; }
    return r->p[r->pos++];
}
static uint32_t rd_u32(Sr *r) {
    if (r->err || r->pos + 4 > r->n) { r->err = true; return 0; }
    uint32_t v = (uint32_t)r->p[r->pos] | ((uint32_t)r->p[r->pos+1] << 8)
               | ((uint32_t)r->p[r->pos+2] << 16) | ((uint32_t)r->p[r->pos+3] << 24);
    r->pos += 4;
    return v;
}
static int rd_i32(Sr *r) { return (int)rd_u32(r); }
static double rd_f64(Sr *r) {
    uint64_t u = 0;
    if (r->err || r->pos + 8 > r->n) { r->err = true; return 0; }
    for (int i = 0; i < 8; i++) u |= (uint64_t)r->p[r->pos + i] << (8 * i);
    r->pos += 8;
    double v; memcpy(&v, &u, 8);
    return v;
}
static void rd_mem(Sr *r, void *dst, size_t n) {
    if (r->err || r->pos + n > r->n) { r->err = true; return; }
    memcpy(dst, r->p + r->pos, n);
    r->pos += n;
}

/* ---- payload serialization (fixed-width fields, LE) ---- */

static void write_hero(Sw *w, const Hero *h) {
    sw_raw(w, h->name, sizeof h->name);
    sw_i32(w, (int)h->hero_class);
    sw_i32(w, h->level);      sw_i32(w, h->exp);
    sw_i32(w, h->hp);         sw_i32(w, h->max_hp);
    sw_i32(w, h->str);        sw_i32(w, h->agi);
    sw_i32(w, h->intel);      sw_i32(w, h->vit);
    sw_i32(w, h->luck);
    sw_i32(w, h->base_hit);   sw_i32(w, h->base_mdef);
    sw_u32(w, h->status);
    sw_i32(w, h->weapon_id);  sw_i32(w, h->armor_id);
    sw_i32(w, h->shield_id);  sw_i32(w, h->helm_id);
    sw_i32(w, h->gloves_id);
    for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++) sw_i32(w, h->spell_slots[lv]);
    for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++) sw_i32(w, h->spell_slots_max[lv]);
    for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++)
        for (int s = 0; s < MAX_SPELLS_PER_LV; s++) sw_i32(w, h->spells_known[lv][s]);
    sw_i32(w, h->buffs.dmg_bonus); sw_i32(w, h->buffs.hit_bonus);
    sw_i32(w, h->buffs.eva_bonus); sw_i32(w, h->buffs.abs_bonus);
    sw_u32(w, h->buffs.resist);
}

static void read_hero(Sr *r, Hero *h) {
    rd_mem(r, h->name, sizeof h->name);
    h->hero_class   = (HeroClass)rd_i32(r);
    h->level        = rd_i32(r);  h->exp        = rd_i32(r);
    h->hp           = rd_i32(r);  h->max_hp     = rd_i32(r);
    h->str          = rd_i32(r);  h->agi        = rd_i32(r);
    h->intel        = rd_i32(r);  h->vit        = rd_i32(r);
    h->luck         = rd_i32(r);
    h->base_hit     = rd_i32(r);  h->base_mdef  = rd_i32(r);
    h->status       = rd_u32(r);
    h->weapon_id    = rd_i32(r);  h->armor_id   = rd_i32(r);
    h->shield_id    = rd_i32(r);  h->helm_id    = rd_i32(r);
    h->gloves_id    = rd_i32(r);
    for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++) h->spell_slots[lv]     = rd_i32(r);
    for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++) h->spell_slots_max[lv] = rd_i32(r);
    for (int lv = 0; lv < MAX_SPELL_LEVELS; lv++)
        for (int s = 0; s < MAX_SPELLS_PER_LV; s++) h->spells_known[lv][s] = rd_i32(r);
    h->buffs.dmg_bonus = rd_i32(r); h->buffs.hit_bonus = rd_i32(r);
    h->buffs.eva_bonus = rd_i32(r); h->buffs.abs_bonus = rd_i32(r);
    h->buffs.resist    = (uint16_t)rd_u32(r);
}

static void write_payload(Sw *w, const PartyState *ps) {
    for (int i = 0; i < PARTY_SIZE; i++) write_hero(w, &ps->heroes[i]);
    sw_i32(w, ps->gil);
    for (int i = 0; i < 8; i++) sw_i32(w, ps->consumables[i]);
    sw_u32(w, ps->quest_flags);
    for (int i = 0; i < MAX_CHESTS; i++) sw_u8(w, ps->chests_opened[i] ? 1 : 0);
    sw_i32(w, ps->world_x); sw_i32(w, ps->world_y);
    sw_i32(w, (int)ps->vehicle);
    sw_i32(w, ps->ship_x);    sw_i32(w, ps->ship_y);
    sw_i32(w, ps->airship_x); sw_i32(w, ps->airship_y);
    sw_f64(w, ps->playtime_sec);
}

static void read_payload(Sr *r, PartyState *ps) {
    for (int i = 0; i < PARTY_SIZE; i++) read_hero(r, &ps->heroes[i]);
    ps->gil = rd_i32(r);
    for (int i = 0; i < 8; i++) ps->consumables[i] = rd_i32(r);
    ps->quest_flags = rd_u32(r);
    for (int i = 0; i < MAX_CHESTS; i++) ps->chests_opened[i] = (rd_u8(r) != 0);
    ps->world_x = rd_i32(r); ps->world_y = rd_i32(r);
    ps->vehicle = (VehicleType)rd_i32(r);
    ps->ship_x    = rd_i32(r); ps->ship_y    = rd_i32(r);
    ps->airship_x = rd_i32(r); ps->airship_y = rd_i32(r);
    ps->playtime_sec = rd_f64(r);
}

/* ---- public API ---- */

bool save_slot_path(int slot, char *buf, int buflen) {
    if (slot < 0 || slot >= SAVE_SLOTS || buf == NULL || buflen < 32)
        return false;
    snprintf(buf, (size_t)buflen, "saves/slot%d.sav", slot);
    return true;
}

static void ensure_dir(void) { SAVE_MKDIR("saves"); } /* EEXIST ignored */

bool save_write_slot(int slot, const PartyState *ps) {
    if (slot < 0 || slot >= SAVE_SLOTS || ps == NULL) return false;
    char path[64];
    if (!save_slot_path(slot, path, sizeof path)) return false;

    Sw w = { g_blob, 0, sizeof g_blob, false };
    write_payload(&w, ps);
    if (w.err) return false;

    ensure_dir();
    FILE *f = fopen(path, "wb");
    if (f == NULL) return false;

    unsigned char hdr[16];
    sw_u32_raw(hdr + 0,  SAVE_MAGIC);
    sw_u32_raw(hdr + 4,  SAVE_VERSION);
    sw_u32_raw(hdr + 8,  (uint32_t)w.n);
    sw_u32_raw(hdr + 12, save_crc32(g_blob, w.n));

    bool ok = fwrite(hdr, 1, 16, f) == 16 &&
              fwrite(g_blob, 1, w.n, f) == w.n;
    fclose(f);
    return ok;
}

bool save_slot_exists(int slot) {
    PartyState tmp;
    return save_read_slot(slot, &tmp);
}

bool save_read_slot(int slot, PartyState *ps) {
    if (slot < 0 || slot >= SAVE_SLOTS || ps == NULL) return false;
    char path[64];
    if (!save_slot_path(slot, path, sizeof path)) return false;

    FILE *f = fopen(path, "rb");
    if (f == NULL) return false;

    unsigned char hdr[16];
    if (fread(hdr, 1, 16, f) != 16) { fclose(f); return false; }

    uint32_t magic   = (uint32_t)hdr[0] | ((uint32_t)hdr[1] << 8)
                     | ((uint32_t)hdr[2] << 16) | ((uint32_t)hdr[3] << 24);
    uint32_t version = (uint32_t)hdr[4] | ((uint32_t)hdr[5] << 8)
                     | ((uint32_t)hdr[6] << 16) | ((uint32_t)hdr[7] << 24);
    uint32_t plen    = (uint32_t)hdr[8] | ((uint32_t)hdr[9] << 8)
                     | ((uint32_t)hdr[10] << 16) | ((uint32_t)hdr[11] << 24);
    uint32_t crc     = (uint32_t)hdr[12] | ((uint32_t)hdr[13] << 8)
                     | ((uint32_t)hdr[14] << 16) | ((uint32_t)hdr[15] << 24);

    if (magic != SAVE_MAGIC || version != SAVE_VERSION) { fclose(f); return false; }
    if (plen == 0 || plen > SAVE_BLOB_MAX)               { fclose(f); return false; }
    if (fread(g_blob, 1, plen, f) != plen)               { fclose(f); return false; }
    fclose(f);

    if (save_crc32(g_blob, plen) != crc) return false;

    Sr r = { g_blob, plen, 0, false };
    read_payload(&r, ps);
    return !r.err;
}