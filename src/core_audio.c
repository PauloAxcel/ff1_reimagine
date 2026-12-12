#include "core_audio.h"
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

/* =====================================================================
 * M10: pure-C NES synthesizer (core module — no raylib, unit-tested).
 * 22050 Hz 16-bit mono PCM. Voices: 25%/50% pulse, triangle, Galois
 * LFSR noise. Fully deterministic (fixed LFSR seed, no rand()).
 * ===================================================================== */

/* ---- Frequency table (A4 = 440 Hz, built without libm) ------------- */
static float g_freq[256];      /* index 128 = A4 */
static bool  g_freq_ready;

static void freq_table(void) {
    if (g_freq_ready) return;
    double f = 440.0;
    for (int i = 128; i < 256; i++) { g_freq[i] = (float)f; f *= 1.0594630943592953; }
    f = 440.0 / 1.0594630943592953;
    for (int i = 127; i >= 0; i--) { g_freq[i] = (float)f; f /= 1.0594630943592953; }
    g_freq_ready = true;
}

/* ---- Voice model ---------------------------------------------------- */
/* Each entry lasts one step (an eighth note at `bpm`). NOTE() semitones
 * relative to A4; REST = silence; TIE = extend previous note. Noise
 * voices treat any non-REST entry as a percussion hit. */
typedef struct {
    const short *notes;
    int    n;
    float  bpm;        /* steps per minute */
    int    wave;       /* 0 = pulse 25%, 1 = pulse 50%, 2 = triangle, 3 = noise */
    float  amp;        /* 0..1 */
    int    noise_div;  /* noise: LFSR tick divider in samples */
} Voice;

static double step_seconds(const Voice *v) { return 30.0 / v->bpm; }

static int voice_length(const Voice *v) {
    return (int)(step_seconds(v) * AUD_SAMPLE_RATE * v->n);
}

/* Per-step envelope: 2% attack, 15% release, flat sustain. */
static float env_at(double t) {
    if (t < 0.02)  return (float)(t / 0.02);
    if (t > 0.85)  return (float)((1.0 - t) / 0.15);
    return 1.0f;
}

/* Render one voice additively (clamped) into out[0..cap). */
static void mix_voice(short *out, int cap, const Voice *v) {
    freq_table();
    double ss    = step_seconds(v);
    long   stepN = (long)(ss * AUD_SAMPLE_RATE);
    if (stepN < 1) stepN = 1;
    long total = (long)(ss * AUD_SAMPLE_RATE * v->n);
    if (total > cap) total = cap;

    uint32_t lfsr   = 0xACE1u;
    long     lfsr_ctr = 0;
    double   phase  = 0.0;
    int      semi   = 0;
    bool     have   = false;
    long     last   = -1;

    for (long s = 0; s < total; s++) {
        long step = s / stepN;
        if (step >= v->n) break;
        double t_in = (double)(s % stepN) / (double)stepN;
        float  e    = env_at(t_in) * v->amp;

        if (step != last) {
            last = step;
            short code = v->notes[step];
            if (code == TIE && have) {
                /* legato: keep phase and pitch */
            } else if (code == REST) {
                have = false;
            } else {
                semi  = code;
                have  = true;
                phase = 0.0;             /* deterministic per-note reset */
            }
        }

        float sample = 0.0f;
        if (have) {
            if (v->wave == 3) {
                /* Galois 16-bit LFSR, taps x^16+x^14+x^13+x^11+1 (0xB400) */
                if (++lfsr_ctr >= v->noise_div) {
                    lfsr_ctr = 0;
                    uint32_t bit = lfsr & 1u;
                    lfsr >>= 1;
                    if (bit) lfsr ^= 0xB400u;
                }
                sample = (lfsr & 1u) ? 18000.0f : -18000.0f;
            } else {
                double f = g_freq[128 + semi];
                phase += f / AUD_SAMPLE_RATE;
                if (phase >= 1.0) phase -= 1.0;
                if (v->wave == 0)      sample = (phase < 0.25) ? 20000.0f : -20000.0f;
                else if (v->wave == 1) sample = (phase < 0.50) ? 20000.0f : -20000.0f;
                else sample = (phase < 0.5) ? (4.0 * phase - 1.0) * 16000.0f
                                            : (3.0 - 4.0 * phase) * 16000.0f;
            }
            int acc = out[s] + (int)(sample * e);
            if (acc >  32767) acc =  32767;
            if (acc < -32768) acc = -32768;
            out[s] = (short)acc;
        }
        /* Silent steps leave out[s] untouched: earlier voices keep their
         * mix (the per-step release envelope already ramps to zero). */
    }
}

/* Render a set of voices mixed into one buffer; returns max length. */
static int render_mix(short *out, int cap, const Voice *vs, int nvo) {
    memset(out, 0, (size_t)cap * sizeof(short));
    int max = 0;
    for (int i = 0; i < nvo; i++) {
        mix_voice(out, cap, &vs[i]);
        int L = voice_length(&vs[i]);
        if (L > max) max = L;
    }
    if (max > cap) max = cap;
    return max;
}

/* =====================================================================
 * SFX definitions — each is 1-3 short voices.
 * ===================================================================== */

static const short N_BLIP[]  = { 7 };                          /* E5      */
static const short N_OK[]    = { 3, 10 };                      /* C5 G5   */
static const short N_ERR[]   = { -24, -28 };                   /* A2 F2   */
static const short N_HN[]    = { 1, 1 };                       /* noise x2 */
static const short N_ARP[]   = { 3, 7, 10, 15 };               /* C5 E5 G5 C6 */
static const short N_SPK[]   = { 10, 15, 19 };                 /* G5 C6 E6 */
static const short N_BASS1[] = { -21, -21, -14, -14 };         /* C3 G3   */
static const short N_LV[]    = { -2, 3, 7, 10, 15 };           /* G4 C6 arp */
static const short N_CH1[]   = { 3 };                          /* C5      */
static const short N_CH2[]   = { 7 };                          /* E5      */
static const short N_CH3[]   = { 10 };                         /* G5      */

static const Voice SFX_TABLE[SFX_COUNT][3] = {
    /* SFX_BLIP    */ { { N_BLIP, 1, 600.0f, 1, 0.50f, 0 }, { 0 } },
    /* SFX_CONFIRM */ { { N_OK,   2, 480.0f, 0, 0.45f, 0 }, { 0 } },
    /* SFX_ERROR   */ { { N_ERR,  2, 300.0f, 1, 0.50f, 0 }, { 0 } },
    /* SFX_SLASH   */ { { N_HN,   2, 1200.0f, 3, 0.55f, 6 }, { 0 } },
    /* SFX_CRIT    */ { { N_HN,   2,  900.0f, 3, 0.50f, 4 },
                        { N_CH1,  1,  900.0f, 1, 0.35f, 0 } },
    /* SFX_CAST    */ { { N_ARP,  4,  480.0f, 0, 0.40f, 0 }, { 0 } },
    /* SFX_HEAL    */ { { N_SPK,  3,  480.0f, 2, 0.45f, 0 }, { 0 } },
    /* SFX_CHEST   */ { { N_ARP,  4,  360.0f, 0, 0.45f, 0 },
                        { N_BASS1, 4, 360.0f, 2, 0.30f, 0 } },
    /* SFX_LEVELUP */ { { N_LV,   5,  420.0f, 0, 0.45f, 0 }, { 0 } },
    /* SFX_ORB     */ { { N_CH1,  1,  120.0f, 0, 0.28f, 0 },
                        { N_CH2,  1,  120.0f, 1, 0.28f, 0 },
                        { N_CH3,  1,  120.0f, 0, 0.28f, 0 } },
    /* SFX_RUN     */ { { N_HN,   6,  600.0f, 3, 0.45f, 10 }, { 0 } },
};

int aud_sfx_length(int sfx) {
    if (sfx < 0 || sfx >= SFX_COUNT) return 0;
    int max = 0;
    for (int i = 0; i < 3; i++) {
        const Voice *v = &SFX_TABLE[sfx][i];
        if (v->notes == NULL) continue;
        int L = voice_length(v);
        if (L > max) max = L;
    }
    return max;
}

int aud_render_sfx(int sfx, short *out, int cap) {
    if (sfx < 0 || sfx >= SFX_COUNT || cap <= 0) return 0;
    int nvo = 0;
    for (int i = 0; i < 3; i++)
        if (SFX_TABLE[sfx][i].notes != NULL) nvo++;
    return render_mix(out, cap, SFX_TABLE[sfx], nvo);
}

/* =====================================================================
 * BGM tracks. Each track is a fixed-length loop: melody (pulse), bass
 * (triangle/pulse50) and, for battle/boss, a noise drum. All voices of
 * a track share the same step count so the loop is seamless.
 * ===================================================================== */

/* -- TITLE: FF1-prelude-style C-major arpeggio (32 steps, bpm 132) -- */
static const short T_TITLE_M[] = {
    -9, -5, -2,  3,   2, -2, -5, -9,
    -9, -5, -2,  3,   2, -2, -5, -9,
    -9, -5, -2,  3,   2, -2, -5, -9,
    -9, -5, -2,  3,   2, -2, -5, -9
};
static const short T_TITLE_B[] = {
    -21, -21, -21, -21, -21, -21, -21, -21,
    -14, -14, -14, -14, -14, -14, -14, -14,
    -17, -17, -17, -17, -17, -17, -17, -17,
    -25, -25, -25, -25, -25, -25, -25, -25
};

/* -- OVERWORLD: adventure theme in C (32 steps, bpm 140) -- */
static const short T_OVER_M[] = {
    -5, -2,  0, -2,  -5, -7, -9, -7,
    -5, -2,  0,  3,   5,  3,  0, -2,
    -5, -2,  0, -2,  -5, -7, -9, -7,
    -5, -2,  0,  3,   2,  0, -2, -9
};
static const short T_OVER_B[] = {
    -21, -21, -21, -21, -21, -21, -21, -21,
    -28, -28, -28, -28, -28, -28, -28, -28,
    -25, -25, -25, -25, -25, -25, -25, -25,
    -14, -14, -14, -14, -14, -14, -14, -14
};

/* -- TOWN: peaceful theme (32 steps, bpm 110) -- */
static const short T_TOWN_M[] = {
    -2, -5, -9, -5,   0, -2,  0, -5,
    -2, -5, -9, -5,   0,  2,  4,  2,
    -2, -5, -9, -5,   0, -2,  0, -5,
    -2, -5, -9, -5,   0, -2,  0, -2
};
static const short T_TOWN_B[] = {
    -21, -21, -21, -21, -21, -21, -21, -21,
    -25, -25, -25, -25, -25, -25, -25, -25,
    -14, -14, -14, -14, -14, -14, -14, -14,
    -21, -21, -21, -21, -21, -21, -21, -21
};

/* -- DUNGEON: tense D-minor chromatic (32 steps, bpm 120) -- */
static const short T_DUN_M[] = {
    -7, -4,  0, -4,  -7, -4,  0,  1,
    -7, -4,  0, -4,  -7, -4,  0,  1,
    -7, -4,  0, -4,  -7, -4,  0, -4,
    -7, -4,  0, -4,  -7, -5, -7, -9
};
static const short T_DUN_B[] = {
    -31, -31, -31, -31, -31, -31, -31, -31,
    -33, -33, -33, -33, -33, -33, -33, -33,
    -31, -31, -31, -31, -31, -31, -31, -31,
    -23, -23, -23, -23, -23, -23, -23, -23
};

/* -- BATTLE: upbeat C major with drums (32 steps, bpm 160) -- */
static const short T_BAT_M[] = {
     3,  7, 10,  7,   5,  9, 12,  9,
     3,  7, 10,  7,   5,  9, 12,  9,
     3,  7, 10,  7,   5,  9, 12,  9,
     3,  7, 10, 15,  12, 10,  7,  3
};
static const short T_BAT_B[] = {
    -21, -21, -21, -21, -21, -21, -21, -21,
    -19, -19, -19, -19, -19, -19, -19, -19,
    -21, -21, -21, -21, -19, -19, -19, -19,
    -21, -21, -21, -21, -21, -21, -21, -21
};
static const short T_BAT_D[] = {
     1,  0,  1,  0,   1,  0,  1,  0,
     1,  0,  1,  0,   1,  0,  1,  0,
     1,  0,  1,  0,   1,  0,  1,  0,
     1,  0,  1,  1,   1,  1,  1,  1
};

/* -- BOSS: intense A-minor driving eighths (32 steps, bpm 170) -- */
static const short T_BOS_M[] = {
     0,  0,  3,  0,   0,  0,  3,  0,
     0,  0,  3,  0,   0,  0,  3,  0,
     1,  1,  4,  1,   1,  1,  4,  1,
     0,  0,  3,  0,   5,  3,  0, -2
};
static const short T_BOS_B[] = {
    -24, -24, -24, -24, -24, -24, -24, -24,
    -24, -24, -24, -24, -24, -24, -24, -24,
    -25, -25, -25, -25, -25, -25, -25, -25,
    -24, -24, -24, -24, -24, -24, -24, -24
};
static const short T_BOS_D[] = {
     1,  1,  0,  1,   1,  1,  0,  1,
     1,  1,  0,  1,   1,  1,  0,  1,
     1,  1,  0,  1,   1,  1,  0,  1,
     1,  1,  0,  1,   1,  1,  1,  1
};

/* -- VICTORY: short fanfare (6 steps, bpm 150, plays once) -- */
static const short T_VIC_M[] = {  3,  7, 10, 15,  15, -1 };
static const short T_VIC_B[] = { -21, -21, -14, -14, -14, -14 };

static const Voice TRK_TABLE[TRK_COUNT][3] = {
    /* TRK_TITLE    */ { { T_TITLE_M, 32, 132.0f, 0, 0.42f, 0 },
                        { T_TITLE_B, 32, 132.0f, 2, 0.30f, 0 }, { 0 } },
    /* TRK_OVERWORLD*/ { { T_OVER_M,  32, 140.0f, 0, 0.42f, 0 },
                        { T_OVER_B,  32, 140.0f, 2, 0.30f, 0 }, { 0 } },
    /* TRK_TOWN     */ { { T_TOWN_M,  32, 110.0f, 0, 0.40f, 0 },
                        { T_TOWN_B,  32, 110.0f, 2, 0.28f, 0 }, { 0 } },
    /* TRK_DUNGEON  */ { { T_DUN_M,   32, 120.0f, 0, 0.42f, 0 },
                        { T_DUN_B,   32, 120.0f, 1, 0.26f, 0 }, { 0 } },
    /* TRK_BATTLE   */ { { T_BAT_M,   32, 160.0f, 0, 0.44f, 0 },
                        { T_BAT_B,   32, 160.0f, 2, 0.30f, 0 },
                        { T_BAT_D,   32, 160.0f, 3, 0.34f, 3 } },
    /* TRK_BOSS     */ { { T_BOS_M,   32, 170.0f, 0, 0.46f, 0 },
                        { T_BOS_B,   32, 170.0f, 1, 0.30f, 0 },
                        { T_BOS_D,   32, 170.0f, 3, 0.36f, 3 } },
    /* TRK_VICTORY  */ { { T_VIC_M,    6, 150.0f, 0, 0.46f, 0 },
                        { T_VIC_B,    6, 150.0f, 2, 0.32f, 0 }, { 0 } },
};

int aud_track_length(int track) {
    if (track < 0 || track >= TRK_COUNT) return 0;
    int max = 0;
    for (int i = 0; i < 3; i++) {
        const Voice *v = &TRK_TABLE[track][i];
        if (v->notes == NULL) continue;
        int L = voice_length(v);
        if (L > max) max = L;
    }
    return max;
}

int aud_render_track(int track, short *out, int cap) {
    if (track < 0 || track >= TRK_COUNT || cap <= 0) return 0;
    int nvo = 0;
    for (int i = 0; i < 3; i++)
        if (TRK_TABLE[track][i].notes != NULL) nvo++;
    return render_mix(out, cap, TRK_TABLE[track], nvo);
}

