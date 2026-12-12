#include "audio.h"
#include "raylib.h"
#include <stdlib.h>
#include <string.h>

/* =====================================================================
 * M10: raylib audio layer (presentation). core_audio.c renders every
 * sound once into PCM; we load them all as Sounds at init, then just
 * play/loop them. No device => every call is a safe no-op.
 * ===================================================================== */

/* Largest possible render: TOWN is 32 steps at 110 bpm => ~8.73 s.
 * 200000 samples (~9.1 s) covers every SFX and track with margin. */
#define AUD_SCRATCH 200000

static Sound g_sfx[SFX_COUNT];
static Sound g_trk[TRK_COUNT];
static int   g_sfx_ok[SFX_COUNT];
static int   g_trk_ok[TRK_COUNT];
static int   g_ready;          /* device opened AND at least one sound loaded */
static int   g_muted;
static int   g_cur_track = -1;

static short g_scratch[AUD_SCRATCH];

static int sound_ok(const Sound *s) {
    return s->frameCount > 0;
}

/* Render one id via `render` and load it as a raylib Sound. */
static Sound load_one(int id, int (*render)(int, short *, int)) {
    Sound s = { 0 };
    int n = render(id, g_scratch, AUD_SCRATCH);
    if (n <= 0) return s;
    Wave w = { 0 };
    w.frameCount = (unsigned int)n;
    w.sampleRate = AUD_SAMPLE_RATE;
    w.sampleSize = 16;
    w.channels   = 1;
    w.data = RL_MALLOC((size_t)n * sizeof(short));
    if (w.data == NULL) return s;
    memcpy(w.data, g_scratch, (size_t)n * sizeof(short));
    s = LoadSoundFromWave(w);
    UnloadWave(w);
    return s;
}

void audio_init(void) {
    if (g_ready) return;
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return;     /* graceful fallback: stay silent */
    g_ready = 1;
    for (int i = 0; i < SFX_COUNT; i++) {
        g_sfx[i]     = load_one(i, aud_render_sfx);
        g_sfx_ok[i]  = sound_ok(&g_sfx[i]);
    }
    for (int i = 0; i < TRK_COUNT; i++) {
        g_trk[i]     = load_one(i, aud_render_track);
        g_trk_ok[i]  = sound_ok(&g_trk[i]);
    }
    SetSoundVolume(g_sfx[0], 0.5f);        /* keep SFX under BGM */
}

void audio_unload(void) {
    for (int i = 0; i < SFX_COUNT; i++) if (g_sfx_ok[i]) UnloadSound(g_sfx[i]);
    for (int i = 0; i < TRK_COUNT; i++) if (g_trk_ok[i]) UnloadSound(g_trk[i]);
    memset(g_sfx_ok, 0, sizeof(g_sfx_ok));
    memset(g_trk_ok, 0, sizeof(g_trk_ok));
    g_ready = 0;
    g_cur_track = -1;
    CloseAudioDevice();
}

int audio_ready(void) { return g_ready; }

void audio_set_music(int track) {
    if (!g_ready) return;
    if (track == g_cur_track) return;
    if (g_cur_track >= 0 && g_cur_track < TRK_COUNT) StopSound(g_trk[g_cur_track]);
    g_cur_track = track;
    if (!g_muted && track >= 0 && track < TRK_COUNT && g_trk_ok[track])
        PlaySound(g_trk[track]);
}

void audio_update(void) {
    if (!g_ready || g_muted) return;
    if (g_cur_track >= 0 && g_cur_track < TRK_COUNT && g_trk_ok[g_cur_track]) {
        if (!IsSoundPlaying(g_trk[g_cur_track]))
            PlaySound(g_trk[g_cur_track]);   /* NES-style loop (1-frame gap) */
    }
}

void audio_play_sfx(int sfx) {
    if (!g_ready || g_muted) return;
    if (sfx < 0 || sfx >= SFX_COUNT || !g_sfx_ok[sfx]) return;
    PlaySound(g_sfx[sfx]);
}

void audio_set_muted(int on) {
    g_muted = on ? 1 : 0;
    if (!g_ready) return;
    if (g_muted) {
        for (int i = 0; i < SFX_COUNT; i++) if (g_sfx_ok[i]) StopSound(g_sfx[i]);
        for (int i = 0; i < TRK_COUNT; i++) if (g_trk_ok[i]) StopSound(g_trk[i]);
    } else if (g_cur_track >= 0 && g_cur_track < TRK_COUNT && g_trk_ok[g_cur_track]) {
        PlaySound(g_trk[g_cur_track]);
    }
}