// Synthetisierte Soundeffekte + Musikschleife ueber NDSP (braucht dspfirm.cdc auf der SD-Karte)
#include <3ds.h>
#include <math.h>
#include <string.h>
#include "audio.h"

#define RATE 22050
#define MUSIC_CH 8
static int s_ok = 0, s_enabled = 1, s_musicOn = 0;
static s16* s_buf[SFX_COUNT];
static int s_len[SFX_COUNT];
static ndspWaveBuf s_wave[8];
static int s_next = 0;
static s16* s_music;
static int s_musicLen;
static ndspWaveBuf s_musicWave;

static unsigned s_seed = 12345;
static float noise(void) { s_seed = s_seed * 1103515245u + 12345u; return ((s_seed >> 16) & 0x7FFF) / 16384.0f - 1.0f; }
static float sq(float ph) { return fmodf(ph, 1.0f) < 0.5f ? 1.0f : -1.0f; }
static float midi(float n) { return 440.0f * powf(2.0f, (n - 69) / 12.0f); }

static void gen(int id, float dur) {
	int n = (int)(RATE * dur);
	s16* b = (s16*)linearAlloc(n * sizeof(s16));
	if (!b) return;
	s_buf[id] = b; s_len[id] = n;
	float ph = 0, lp = 0;
	for (int i = 0; i < n; i++) {
		float k = (float)i / n, v = 0;
		switch (id) {
		case SFX_COIN: { float f = k < 0.3f ? 1568 : 2093; ph += f / RATE; v = sq(ph) * 0.22f * (1 - k); } break;
		case SFX_JUMP: { float f = 300 + 600 * k; ph += f / RATE; v = sq(ph) * 0.25f * (1 - k); } break;
		case SFX_SLIDE: { lp += (noise() - lp) * (0.25f - 0.2f * k); v = lp * sinf(k * 3.1416f) * 1.4f; } break;
		case SFX_LANE: { lp += (noise() - lp) * 0.1f; v = lp * sinf(k * 3.1416f) * 1.1f; } break;
		case SFX_STUMBLE: { float f = 140 - 60 * k; ph += f / RATE; v = sinf(ph * 6.2832f) * (1 - k) * 0.8f + noise() * 0.2f * (1 - k); } break;
		case SFX_CRASH: { float f = 90 - 50 * k; ph += f / RATE; lp += (noise() - lp) * 0.2f; v = sinf(ph * 6.2832f) * (1 - k) + lp * (1 - k) * 1.3f; } break;
		case SFX_POWER: { int st = (int)(k * 6); const float notes[6] = { 72, 76, 79, 84, 88, 91 }; ph += midi(notes[st]) / RATE; v = sq(ph) * 0.22f * (1 - fmodf(k * 6, 1.0f) * 0.6f); } break;
		case SFX_CLICK: { ph += 900.0f / RATE; v = sinf(ph * 6.2832f) * 0.4f * (1 - k) * (1 - k); } break;
		case SFX_ZONE: { float f = k < 0.5f ? midi(79) : midi(84); ph += f / RATE; v = sinf(ph * 6.2832f) * 0.4f * (1 - fmodf(k * 2, 1.0f)); } break;
		case SFX_SHIELD: { ph += (1200 - 800 * k) / RATE; v = sinf(ph * 6.2832f) * 0.4f * (1 - k) + noise() * 0.1f * (1 - k); } break;
		case SFX_BUY: { float f = k < 0.25f ? midi(76) : (k < 0.5f ? midi(79) : midi(88)); ph += f / RATE; v = sq(ph) * 0.2f * (1 - k * 0.7f); } break;
		}
		v = v > 1 ? 1 : (v < -1 ? -1 : v);
		b[i] = (s16)(v * 26000);
	}
	DSP_FlushDataCache(b, n * sizeof(s16));
}

// Eigene kleine Musikschleife: 8 Takte, 128 BPM
static void genMusic(void) {
	const float bpm = 128;
	const int bars = 8;
	float spb = 60.0f / bpm;
	int n = (int)(RATE * spb * 4 * bars);
	s_music = (s16*)linearAlloc(n * sizeof(s16));
	if (!s_music) return;
	s_musicLen = n;
	// Akkorde (Grundton, Terz, Quinte) je Takt
	const int chords[8][3] = { { 57, 60, 64 }, { 53, 57, 60 }, { 48, 52, 55 }, { 55, 59, 62 },
	                           { 57, 60, 64 }, { 53, 57, 60 }, { 50, 53, 57 }, { 52, 56, 59 } };
	const int lead[32] = { 76, 0, 79, 76, 74, 0, 72, 74, 76, 0, 72, 0, 69, 0, 0, 0,
	                       76, 0, 79, 81, 79, 0, 76, 74, 72, 0, 74, 76, 71, 0, 0, 0 };
	float phB = 0, phA = 0, phL = 0, lp = 0, hp = 0;
	for (int i = 0; i < n; i++) {
		float t = (float)i / RATE;
		float beat = t / spb;
		int bar = (int)(beat / 4) % bars;
		float inBeat = fmodf(beat, 1.0f);
		float in8 = fmodf(beat * 2, 1.0f), in16 = fmodf(beat * 4, 1.0f);
		const int* c = chords[bar];
		// Bass: Achtel, Grundton / Oktave
		int b8 = (int)(beat * 2) & 1;
		phB += midi(c[0] - 12 + (b8 ? 12 : 0)) / RATE;
		float bass = (fmodf(phB, 1.0f) * 2 - 1) * 0.22f * (1 - in8 * 0.6f);
		// Arpeggio: Sechzehntel
		int a16 = (int)(beat * 4) % 4;
		int an = c[a16 == 3 ? 1 : a16] + 12;
		phA += midi(an) / RATE;
		float arp = sq(phA) * 0.07f * (1 - in16);
		// Melodie: Achtel aus 32er-Muster (2 Takte), in Takt 5-8 eine Oktave hoeher variiert
		int li = ((int)(beat * 2)) % 32;
		int ln = lead[li];
		float mel = 0;
		if (ln) { phL += midi(ln + (bar >= 4 ? 0 : 0)) / RATE; float tri = fabsf(fmodf(phL, 1.0f) * 4 - 2) - 1; mel = tri * 0.16f * (1 - in8 * 0.5f); }
		// Kick auf jedem Schlag, Hi-Hat auf Offbeats, Snare auf 2 und 4
		float kick = 0, hat = 0, snare = 0;
		if (inBeat < 0.25f) { float kt = inBeat * spb; kick = sinf(6.2832f * (55 + 120 * expf(-kt * 30)) * kt) * expf(-kt * 14) * 0.5f; }
		float nz = noise();
		hp = nz - lp; lp += (nz - lp) * 0.5f;
		if (in8 > 0.0f && ((int)(beat * 2) & 1)) hat = hp * expf(-in8 * spb * 0.5f * 40) * 0.12f;
		int beatNo = (int)beat % 4;
		if ((beatNo == 1 || beatNo == 3) && inBeat < 0.5f) snare = nz * expf(-inBeat * spb * 18) * 0.25f;
		float v = bass + arp + mel + kick + hat + snare;
		v = v > 1 ? 1 : (v < -1 ? -1 : v);
		s_music[i] = (s16)(v * 22000);
	}
	DSP_FlushDataCache(s_music, n * sizeof(s16));
	memset(&s_musicWave, 0, sizeof(s_musicWave));
	s_musicWave.data_vaddr = s_music;
	s_musicWave.nsamples = n;
	s_musicWave.looping = true;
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
	gen(SFX_COIN, 0.12f); gen(SFX_JUMP, 0.14f); gen(SFX_SLIDE, 0.3f); gen(SFX_LANE, 0.12f);
	gen(SFX_STUMBLE, 0.25f); gen(SFX_CRASH, 0.6f); gen(SFX_POWER, 0.5f); gen(SFX_CLICK, 0.05f);
	gen(SFX_ZONE, 0.6f); gen(SFX_SHIELD, 0.4f); gen(SFX_BUY, 0.4f);
	genMusic();
}

void audio_exit(void) {
	if (!s_ok) return;
	ndspExit();
	for (int i = 0; i < SFX_COUNT; i++) if (s_buf[i]) linearFree(s_buf[i]);
	if (s_music) linearFree(s_music);
	s_ok = 0;
}

void audio_set_enabled(int on) {
	s_enabled = on;
	if (!on && s_ok && s_musicOn) { ndspChnWaveBufClear(MUSIC_CH); s_musicOn = 0; }
}

void audio_play(int id, float vol) {
	if (!s_ok || !s_enabled || id < 0 || id >= SFX_COUNT || !s_buf[id]) return;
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

void audio_music(int on) {
	if (!s_ok || !s_music) return;
	if (!s_enabled) on = 0;
	if (on && !s_musicOn) {
		float mix[12] = { 0 };
		mix[0] = mix[1] = 0.55f;
		ndspChnSetMix(MUSIC_CH, mix);
		ndspChnWaveBufClear(MUSIC_CH);
		s_musicWave.status = NDSP_WBUF_FREE;
		ndspChnWaveBufAdd(MUSIC_CH, &s_musicWave);
		s_musicOn = 1;
	} else if (!on && s_musicOn) {
		ndspChnWaveBufClear(MUSIC_CH);
		s_musicOn = 0;
	}
}
