/*
 * audio.h - Audio Manager.
 * Everything is synthesised at start-up / in real time (no sample files):
 *   sfx.c   : sound effects rendered into PCM buffers once
 *   music.c : a small big-band sequencer (walking bass, piano comping, swing
 *             drums, brass/clarinet melodies) - one composition per boss/level
 * The platform backend (audio_3ds.c: NDSP + streaming thread, pc: WAV dump)
 * pulls samples from these generators.
 */
#ifndef INK_AUDIO_H
#define INK_AUDIO_H
#include <stdint.h>

#define AUDIO_RATE 22050

typedef enum {
	SFX_SHOT, SFX_SPREAD, SFX_NIB, SFX_CHARGE, SFX_BIGSHOT, SFX_HIT, SFX_JUMP, SFX_DJUMP, SFX_LAND,
	SFX_DASH, SFX_PARRY, SFX_HURT, SFX_DEATH, SFX_EX, SFX_SUPER, SFX_INTRO, SFX_PHASE, SFX_EXPLODE,
	SFX_POP, SFX_COIN, SFX_UI_MOVE, SFX_UI_OK, SFX_UI_BACK, SFX_KNOCKOUT, SFX_TICK, SFX_WHOOSH,
	SFX_BELL, SFX_SWITCH, SFX_ROAR, SFX_SPRING, SFX_MAGIC,
	SFX_COUNT
} SfxId;

typedef enum {
	SONG_NONE = -1,
	SONG_TITLE, SONG_MAP, SONG_LEVEL1, SONG_LEVEL2, SONG_LEVEL3,
	SONG_BOSS1, SONG_BOSS2, SONG_BOSS3, SONG_BOSS4, SONG_BOSS5,
	SONG_SHOP, SONG_WIN, SONG_LOSE,
	SONG_COUNT
} SongId;

/* backend (audio_3ds.c / pc) */
void audio_init(void);
void audio_exit(void);
void audio_sfx(SfxId id, float vol);
void audio_music(SongId song);
void audio_set_volume(float music, float sfx);

/* generators (platform independent) */
void sfx_generate(SfxId id, int16_t** outBuf, int* outLen);
void music_init(void);
void music_select(SongId song);   /* thread safe request */
SongId music_current(void);
float music_bpm(void);
void music_render(int16_t* out, int n, float volume); /* mono */

#endif
