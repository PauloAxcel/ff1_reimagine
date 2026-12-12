#ifndef FF1_AUDIO_H
#define FF1_AUDIO_H

/*
 * M10: raylib audio presentation layer.
 * All synthesis lives in core_audio.c (pure C99, headlessly tested).
 * This module renders every SFX/BGM track once into PCM Waves at init,
 * loads them as raylib Sounds, then manages looping BGM, one-shot SFX
 * and mute. If no audio device is available every call is a safe no-op.
 */

#include "core_audio.h"   /* SFX_*, TRK_*, AUD_SAMPLE_RATE */

void audio_init(void);      /* InitAudioDevice + render/load all sounds */
void audio_unload(void);    /* unload all sounds + close device */
int  audio_ready(void);     /* 1 if audio is live (device ok + sounds loaded) */

/* BGM control. Call audio_set_music(track) each frame with the track the
 * current context wants (-1 = silence); it switches only on change and
 * audio_update() loops the track while it plays (call once per frame). */
void audio_set_music(int track);
void audio_update(void);

/* One-shot SFX. No-op when muted or audio unavailable. */
void audio_play_sfx(int sfx);

/* Master mute (mirrors GameState.muted). Stops/restarts music accordingly. */
void audio_set_muted(int on);

#endif /* FF1_AUDIO_H */