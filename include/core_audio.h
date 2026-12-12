#ifndef FF1_CORE_AUDIO_H
#define FF1_CORE_AUDIO_H

/*
 * M10: pure-C NES synthesizer core (no raylib — unit-tested headlessly).
 * Renders 22050 Hz 16-bit mono PCM: pulse (25%/50% duty), triangle bass
 * and Galois-LFSR noise percussion, plus note-sequence track data for
 * SFX and looping BGM themes.
 */

#define AUD_SAMPLE_RATE 22050

/* ---- SFX ids ---- */
enum {
    SFX_BLIP = 0,   /* menu cursor move        */
    SFX_CONFIRM,    /* menu confirm chime      */
    SFX_ERROR,      /* error buzz              */
    SFX_SLASH,      /* sword slash             */
    SFX_CRIT,       /* critical hit            */
    SFX_CAST,       /* magic cast arpeggio     */
    SFX_HEAL,       /* heal sparkle            */
    SFX_CHEST,      /* chest fanfare           */
    SFX_LEVELUP,    /* level-up jingle         */
    SFX_ORB,        /* orb lit chord           */
    SFX_RUN,        /* run whoosh              */
    SFX_COUNT
};

/* ---- BGM track ids ---- */
enum {
    TRK_TITLE = 0,     /* title prelude arpeggio   */
    TRK_OVERWORLD,     /* adventure theme          */
    TRK_TOWN,          /* peaceful town theme      */
    TRK_DUNGEON,       /* tense dungeon theme      */
    TRK_BATTLE,        /* upbeat battle theme      */
    TRK_BOSS,          /* intense boss/Chaos theme */
    TRK_VICTORY,       /* victory fanfare (once)   */
    TRK_COUNT
};

/* Expected render lengths in samples (exact — tests compare against these). */
int aud_sfx_length(int sfx);      /* > 0 */
int aud_track_length(int track);  /* > 0 */

/* Render one SFX / track into `out` (capacity `cap` samples); returns the
 * number of samples written (never exceeds cap). Deterministic. */
int aud_render_sfx(int sfx, short *out, int cap);
int aud_render_track(int track, short *out, int cap);

/* Note helpers for track data: semitone offsets relative to A4 (440 Hz).
 * NOTE(n, o): n = 0..11 (C..B), o = octave (C4 = middle C). */
#define NOTE(n, o) ((12) * ((o) - 4) + (n) - 9)
#define REST (-1)        /* one step of silence   */
#define TIE  (-2)        /* extend previous note  */

#endif /* FF1_CORE_AUDIO_H */
