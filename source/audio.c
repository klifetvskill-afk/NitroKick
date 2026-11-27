// Synthetisierte Soundeffekte ueber NDSP (braucht dspfirm.cdc auf der SD-Karte)
#include <3ds.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "audio.h"

#define RATE 22050
static int s_ok = 0, s_enabled = 1;
static s16* s_buf[SFX_COUNT];
static int s_len[SFX_COUNT];
static ndspWaveBuf s_wave[8];
static int s_next = 0;
static s16* s_boostBuf;
static ndspWaveBuf s_boostWave;
static int s_boostOn = 0;

static unsigned s_seed = 12345;
static float noise(void) { s_seed = s_seed * 1103515245u + 12345u; return ((s_seed >> 16) & 0x7FFF) / 16384.0f - 1.0f; }

static void gen(int id, float dur) {
	int n = (int)(RATE * dur);
	s16* b = (s16*)linearAlloc(n * sizeof(s16));
	s_buf[id] = b; s_len[id] = n;
	float ph = 0, ph2 = 0, lp = 0;
	for (int i = 0; i < n; i++) {
		float t = (float)i / RATE, k = (float)i / n, v = 0;
		switch (id) {
		case SFX_HIT: { float f = 180 - 100 * k; ph += f / RATE; v = sinf(ph * 6.2832f) * (1 - k) * (1 - k) + noise() * 0.3f * (1 - k) * (1 - k) * (1 - k); } break;
		case SFX_BIGHIT: { float f = 120 - 60 * k; ph += f / RATE; lp += (noise() - lp) * 0.3f; v = sinf(ph * 6.2832f) * (1 - k) * 1.0f + lp * (1 - k) * 0.9f; } break;
		case SFX_WALL: { lp += (noise() - lp) * 0.15f; v = lp * (1 - k) * (1 - k) * 1.2f; } break;
		case SFX_JUMP: { float f = 260 + 500 * k; ph += f / RATE; v = (fmodf(ph, 1.0f) < 0.5f ? 0.35f : -0.35f) * (1 - k); } break;
		case SFX_DODGE: { lp += (noise() - lp) * (0.05f + 0.4f * k); v = lp * sinf(k * 3.1416f) * 1.3f; } break;
		case SFX_BEEP: { ph += 660.0f / RATE; v = sinf(ph * 6.2832f) * 0.5f * (k < 0.9f ? 1 : (1 - k) * 10); } break;
		case SFX_GO: { ph += 1320.0f / RATE; v = sinf(ph * 6.2832f) * 0.5f * (1 - k); } break;
		case SFX_CLICK: { ph += 900.0f / RATE; v = sinf(ph * 6.2832f) * 0.4f * (1 - k) * (1 - k); } break;
		case SFX_PAD: { float f = 500 + 700 * k; ph += f / RATE; v = sinf(ph * 6.2832f) * 0.35f * (1 - k); } break;
		case SFX_GOAL: {
			// Torhupe: zwei Saegezaehne + Jubel-Rauschen
			ph += 220.0f / RATE; ph2 += 277.0f / RATE;
			float env = k < 0.05f ? k / 0.05f : (k > 0.6f ? (1 - k) / 0.4f : 1);
			lp += (noise() - lp) * 0.08f;
			v = ((fmodf(ph, 1.0f) - 0.5f) + (fmodf(ph2, 1.0f) - 0.5f)) * 0.45f * (t < 1.2f ? env : 0) + lp * 1.2f * (1 - k);
		} break;
		case SFX_END: { float f = k < 0.33f ? 523 : (k < 0.66f ? 659 : 784); ph += f / RATE; v = sinf(ph * 6.2832f) * 0.45f * (1 - fmodf(k * 3, 1.0f) * 0.5f); } break;
		}
		v = v > 1 ? 1 : (v < -1 ? -1 : v);
		b[i] = (s16)(v * 26000);
	}
	DSP_FlushDataCache(b, n * sizeof(s16));
}

void audio_init(void) {
	if (R_FAILED(ndspInit())) { s_ok = 0; return; }
	s_ok = 1;
	ndspSetOutputMode(NDSP_OUTPUT_STEREO);
	for (int c = 0; c < 9; c++) {
		ndspChnReset(c);
		ndspChnSetInterp(c, NDSP_INTERP_LINEAR);
		ndspChnSetRate(c, RATE);
		ndspChnSetFormat(c, NDSP_FORMAT_MONO_PCM16);
	}
	gen(SFX_HIT, 0.18f); gen(SFX_BIGHIT, 0.35f); gen(SFX_JUMP, 0.12f); gen(SFX_GOAL, 2.2f);
	gen(SFX_BEEP, 0.18f); gen(SFX_GO, 0.45f); gen(SFX_CLICK, 0.05f); gen(SFX_PAD, 0.15f);
	gen(SFX_WALL, 0.12f); gen(SFX_DODGE, 0.25f); gen(SFX_END, 0.9f);
	// Boost-Schleife
	int n = RATE / 4;
	s_boostBuf = (s16*)linearAlloc(n * sizeof(s16));
	float lp = 0;
	for (int i = 0; i < n; i++) { lp += (noise() - lp) * 0.12f; s_boostBuf[i] = (s16)(lp * 14000); }
	DSP_FlushDataCache(s_boostBuf, n * sizeof(s16));
	memset(&s_boostWave, 0, sizeof(s_boostWave));
	s_boostWave.data_vaddr = s_boostBuf;
	s_boostWave.nsamples = n;
	s_boostWave.looping = true;
}

void audio_exit(void) {
	if (!s_ok) return;
	ndspExit();
	for (int i = 0; i < SFX_COUNT; i++) if (s_buf[i]) linearFree(s_buf[i]);
	if (s_boostBuf) linearFree(s_boostBuf);
	s_ok = 0;
}

void audio_set_enabled(int on) { s_enabled = on; if (!on) audio_boost(0); }

void audio_play(int id, float vol) {
	if (!s_ok || !s_enabled || id < 0 || id >= SFX_COUNT) return;
	int ch = s_next; s_next = (s_next + 1) % 8;
	ndspChnWaveBufClear(ch);
	float mix[12] = { 0 };
	mix[0] = mix[1] = vol;
	ndspChnSetMix(ch, mix);
	memset(&s_wave[ch], 0, sizeof(ndspWaveBuf));
	s_wave[ch].data_vaddr = s_buf[id];
	s_wave[ch].nsamples = s_len[id];
	ndspChnWaveBufAdd(ch, &s_wave[ch]);
}

void audio_boost(float level) {
	if (!s_ok) return;
	if (!s_enabled) level = 0;
	if (level > 0.01f) {
		float mix[12] = { 0 };
		mix[0] = mix[1] = level * 0.5f;
		ndspChnSetMix(8, mix);
		if (!s_boostOn) { ndspChnWaveBufClear(8); s_boostWave.status = NDSP_WBUF_FREE; ndspChnWaveBufAdd(8, &s_boostWave); s_boostOn = 1; }
	} else if (s_boostOn) {
		ndspChnWaveBufClear(8);
		s_boostOn = 0;
	}
}
