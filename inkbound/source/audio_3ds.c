/*
 * audio_3ds.c - Audio Manager backend on NDSP.
 * Channel 0 streams the synthesised music: a high priority thread is woken by
 * the NDSP frame callback and refills free wave buffers. Channels 1..7 play the
 * pre-rendered sound effects (round robin). Without dspfirm.cdc the game runs
 * silently.
 */
#include <3ds.h>
#include <string.h>
#include <stdlib.h>
#include "audio.h"

#define MUSIC_CH 0
#define SFX_FIRST 1
#define SFX_CHANNELS 7
#define STREAM_BUFS 4
#define STREAM_LEN 1024

static int s_ok;
static float s_musicVol = 0.7f, s_sfxVol = 0.8f;
static int16_t* s_sfx[SFX_COUNT];
static int s_sfxLen[SFX_COUNT];
static ndspWaveBuf s_sfxWave[SFX_CHANNELS];
static int s_nextCh;

static int16_t* s_stream;
static ndspWaveBuf s_streamWave[STREAM_BUFS];
static Thread s_thread;
static LightEvent s_event;
static volatile int s_run;
static LightLock s_lock;

static void fill_buffers(void) {
	for (int i = 0; i < STREAM_BUFS; i++) {
		ndspWaveBuf* w = &s_streamWave[i];
		if (w->status != NDSP_WBUF_DONE && w->status != NDSP_WBUF_FREE) continue;
		music_render((int16_t*)w->data_pcm16, STREAM_LEN, s_musicVol);
		DSP_FlushDataCache(w->data_pcm16, STREAM_LEN * sizeof(int16_t));
		LightLock_Lock(&s_lock);
		ndspChnWaveBufAdd(MUSIC_CH, w);
		LightLock_Unlock(&s_lock);
	}
}

static void ndsp_cb(void* arg) { (void)arg; LightEvent_Signal(&s_event); }

static void audio_thread(void* arg) {
	(void)arg;
	while (s_run) {
		fill_buffers();
		LightEvent_Wait(&s_event);
	}
}

void audio_init(void) {
	music_init();
	LightLock_Init(&s_lock);
	if (R_FAILED(ndspInit())) { s_ok = 0; return; }
	s_ok = 1;
	ndspSetOutputMode(NDSP_OUTPUT_STEREO);
	for (int c = 0; c <= SFX_CHANNELS; c++) {
		ndspChnReset(c);
		ndspChnSetInterp(c, NDSP_INTERP_LINEAR);
		ndspChnSetRate(c, AUDIO_RATE);
		ndspChnSetFormat(c, NDSP_FORMAT_MONO_PCM16);
	}
	/* render sound effects into linear memory */
	for (int i = 0; i < SFX_COUNT; i++) {
		int16_t* tmp; int n;
		sfx_generate((SfxId)i, &tmp, &n);
		s_sfx[i] = (int16_t*)linearAlloc(n * sizeof(int16_t));
		if (s_sfx[i]) { memcpy(s_sfx[i], tmp, n * sizeof(int16_t)); DSP_FlushDataCache(s_sfx[i], n * sizeof(int16_t)); s_sfxLen[i] = n; }
		free(tmp);
	}
	/* music stream */
	s_stream = (int16_t*)linearAlloc(STREAM_BUFS * STREAM_LEN * sizeof(int16_t));
	memset(s_stream, 0, STREAM_BUFS * STREAM_LEN * sizeof(int16_t));
	memset(s_streamWave, 0, sizeof(s_streamWave));
	for (int i = 0; i < STREAM_BUFS; i++) {
		s_streamWave[i].data_vaddr = s_stream + i * STREAM_LEN;
		s_streamWave[i].nsamples = STREAM_LEN;
		s_streamWave[i].status = NDSP_WBUF_FREE;
	}
	float mix[12] = { 0 }; mix[0] = mix[1] = 1.0f;
	ndspChnSetMix(MUSIC_CH, mix);
	LightEvent_Init(&s_event, RESET_ONESHOT);
	ndspSetCallback(ndsp_cb, NULL);
	s32 prio = 0x30;
	svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
	s_run = 1;
	s_thread = threadCreate(audio_thread, NULL, 32 * 1024, prio - 1, -2, false);
}

void audio_exit(void) {
	if (!s_ok) return;
	s_run = 0;
	LightEvent_Signal(&s_event);
	if (s_thread) { threadJoin(s_thread, U64_MAX); threadFree(s_thread); }
	ndspSetCallback(NULL, NULL);
	ndspExit();
	for (int i = 0; i < SFX_COUNT; i++) if (s_sfx[i]) linearFree(s_sfx[i]);
	if (s_stream) linearFree(s_stream);
	s_ok = 0;
}

void audio_set_volume(float music, float sfx) { s_musicVol = music; s_sfxVol = sfx; }
void audio_music(SongId song) { music_select(song); }

void audio_sfx(SfxId id, float vol) {
	if (!s_ok || id < 0 || id >= SFX_COUNT || !s_sfx[id] || s_sfxVol <= 0) return;
	int slot = s_nextCh; s_nextCh = (s_nextCh + 1) % SFX_CHANNELS;
	int ch = SFX_FIRST + slot;
	LightLock_Lock(&s_lock);
	ndspChnWaveBufClear(ch);
	float mix[12] = { 0 };
	mix[0] = mix[1] = vol * s_sfxVol;
	ndspChnSetMix(ch, mix);
	memset(&s_sfxWave[slot], 0, sizeof(ndspWaveBuf));
	s_sfxWave[slot].data_vaddr = s_sfx[id];
	s_sfxWave[slot].nsamples = s_sfxLen[id];
	ndspChnWaveBufAdd(ch, &s_sfxWave[slot]);
	LightLock_Unlock(&s_lock);
}
