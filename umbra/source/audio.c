// Synthetisierte Soundeffekte und Musik ueber NDSP (braucht dspfirm.cdc auf der SD-Karte)
#include <3ds.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "audio.h"

#define RATE 22050
#define MUSIC_CH 8
static int s_ok = 0, s_enabled = 1, s_track = MUS_NONE, s_playing = 0;
static s16* s_buf[SFX_COUNT];
static int s_len[SFX_COUNT];
static ndspWaveBuf s_wave[8];
static int s_next = 0;
static s16* s_music;
static int s_musicCap;
static ndspWaveBuf s_musicWave;

static unsigned s_seed = 12345;
static float noise(void) { s_seed = s_seed * 1103515245u + 12345u; return ((s_seed >> 16) & 0x7FFF) / 16384.0f - 1.0f; }
static float s_midiTab[128], s_sinTab[1024];
static float midi(float n) { return s_midiTab[(int)n & 127]; }
static float tri(float ph) { float f = ph - floorf(ph); return fabsf(f * 4 - 2) - 1; }
static float saw(float ph) { float f = ph - floorf(ph); return f * 2 - 1; }

static void gen(int id, float dur) {
	int n = (int)(RATE * dur);
	s16* b = (s16*)linearAlloc(n * sizeof(s16));
	if (!b) return;
	s_buf[id] = b; s_len[id] = n;
	float ph = 0, ph2 = 0, lp = 0, lp2 = 0;
	for (int i = 0; i < n; i++) {
		float k = (float)i / n, t = (float)i / RATE, v = 0;
		float nz = noise();
		switch (id) {
		case SFX_SWING: { lp += (nz - lp) * (0.08f + 0.25f * sinf(k * 3.14f)); v = lp * sinf(k * 3.14f) * 1.6f; } break;
		case SFX_HEAVY: { lp += (nz - lp) * (0.05f + 0.15f * sinf(k * 3.14f)); ph += (80 - 40 * k) / RATE; v = lp * sinf(k * 3.14f) * 1.8f + sinf(ph * 6.283f) * (1 - k) * 0.4f; } break;
		case SFX_HIT: { ph += (180 - 120 * k) / RATE; lp += (nz - lp) * 0.3f; v = (sinf(ph * 6.283f) * 0.7f + lp * 0.8f) * expf(-k * 6); } break;
		case SFX_BLOCK: case SFX_PARRY: {
			float f = id == SFX_PARRY ? 1320 : 760;
			ph += f / RATE; ph2 += f * 2.41f / RATE;
			v = (sinf(ph * 6.283f) * 0.5f + sinf(ph2 * 6.283f) * 0.35f) * expf(-k * (id == SFX_PARRY ? 3.5f : 7)) + nz * 0.4f * expf(-k * 30);
		} break;
		case SFX_ROLL: { lp += (nz - lp) * 0.06f; v = lp * sinf(k * 3.14f) * 1.5f; } break;
		case SFX_HURT: { ph += (220 - 120 * k) / RATE; v = saw(ph) * 0.4f * (1 - k) + nz * 0.2f * expf(-k * 10); } break;
		case SFX_DIE: { ph += (110 - 70 * k) / RATE; ph2 += (55 - 30 * k) / RATE; v = (saw(ph) * 0.3f + sinf(ph2 * 6.283f) * 0.5f) * (1 - k); } break;
		case SFX_EDIE: { lp += (nz - lp) * (0.3f - 0.25f * k); ph += (140 - 90 * k) / RATE; v = (lp * 0.8f + sinf(ph * 6.283f) * 0.4f) * (1 - k); } break;
		case SFX_CHEST: { ph += (60 + 30 * sinf(k * 30)) / RATE; v = saw(ph) * 0.25f * sinf(k * 3.14f) + nz * 0.05f; } break;
		case SFX_ITEM: {
			// kleine Fanfare in Moll -> Dur
			const float notes[6] = { 62, 65, 69, 74, 78, 81 };
			int st = (int)(k * 6); if (st > 5) st = 5;
			float lk = fmodf(k * 6, 1.0f);
			ph += midi(notes[st]) / RATE; ph2 += midi(notes[st] - 12) / RATE;
			v = (tri(ph) * 0.4f + tri(ph2) * 0.2f) * (1 - lk * 0.5f) * (st == 5 ? (1 - lk) : 1);
		} break;
		case SFX_DOOR: { lp += (nz - lp) * 0.04f; ph += 45 / RATE; v = lp * 1.4f * sinf(k * 3.14f) + sinf(ph * 6.283f) * 0.2f * sinf(k * 3.14f); } break;
		case SFX_SWITCH: { ph += (k < 0.3f ? 880 : 1320) / RATE; v = sinf(ph * 6.283f) * 0.4f * expf(-fmodf(k, 0.3f) * 8); } break;
		case SFX_BOW: { ph += (300 + 900 * k) / RATE; lp += (nz - lp) * 0.2f; v = (sinf(ph * 6.283f) * 0.15f + lp * 0.5f) * expf(-k * 5); } break;
		case SFX_ARROWHIT: { lp += (nz - lp) * 0.5f; v = lp * expf(-k * 12); } break;
		case SFX_FUSE: { lp += (nz - lp) * 0.7f; v = lp * 0.3f * (0.5f + 0.5f * sinf(t * 90)); } break;
		case SFX_EXPLODE: { lp += (nz - lp) * (0.25f - 0.2f * k); ph += (60 - 30 * k) / RATE; v = (lp * 1.6f + sinf(ph * 6.283f) * 0.6f) * expf(-k * 3); } break;
		case SFX_HOOK: { ph += (1800 - 1400 * k) / RATE; v = (ph - floorf(ph) < 0.5f ? 0.15f : -0.15f) * (1 - k) + nz * 0.08f; } break;
		case SFX_HEAL: { ph += midi(76 + (int)(k * 4) * 3) / RATE; v = sinf(ph * 6.283f) * 0.3f * (1 - k); } break;
		case SFX_REST: {
			const float notes[4] = { 62, 69, 74, 77 };
			for (int j = 0; j < 4; j++) { float tt = t - j * 0.18f; if (tt > 0) v += sinf(6.283f * midi(notes[j]) * tt) * 0.18f * expf(-tt * 1.6f); }
		} break;
		case SFX_GLUT: { ph += (900 + 600 * k) / RATE; v = sinf(ph * 6.283f) * 0.25f * (1 - k); } break;
		case SFX_CLICK: { ph += 1400.0f / RATE; v = sinf(ph * 6.283f) * 0.3f * (1 - k); } break;
		case SFX_ROAR: { lp += (nz - lp) * 0.08f; ph += (70 + 25 * sinf(k * 9)) / RATE; v = (saw(ph) * 0.4f + lp * 0.9f) * sinf(k * 3.14f); } break;
		case SFX_MAGIC: { ph += (500 + 300 * sinf(k * 25)) / RATE; ph2 += 760.0f / RATE; v = (sinf(ph * 6.283f) * 0.25f + sinf(ph2 * 6.283f) * 0.12f) * sinf(k * 3.14f); } break;
		case SFX_SECRET: {
			const float notes[8] = { 67, 66, 63, 57, 56, 64, 68, 72 };
			int st = (int)(k * 8); if (st > 7) st = 7;
			ph += midi(notes[st]) / RATE;
			v = tri(ph) * 0.3f * (1 - fmodf(k * 8, 1.0f) * 0.4f);
		} break;
		case SFX_STEP: { lp += (nz - lp) * 0.3f; v = lp * expf(-k * 20) * 0.5f; } break;
		}
		lp2 += (v - lp2) * 0.6f;
		v = lp2;
		v = v > 1 ? 1 : (v < -1 ? -1 : v);
		b[i] = (s16)(v * 26000);
	}
	DSP_FlushDataCache(b, n * sizeof(s16));
}


// ------------------------------------------------------------ Stimme (Formant-Synthese)
// Kaels Schreie: Stimmbandimpulse durch drei Resonatoren (Vokal-Formanten), dazu Hauch ('h')
typedef struct { float y1, y2, a1, a2, b0; } Reso;
static void resoSet(Reso* r, float f, float bw) {
	float rr = expf(-3.14159f * bw / RATE);
	r->a1 = -2 * rr * cosf(2 * 3.14159f * f / RATE); r->a2 = rr * rr; r->b0 = (1 - rr * rr) * 0.6f;
}
static float resoRun(Reso* r, float x) { float y = r->b0 * x - r->a1 * r->y1 - r->a2 * r->y2; r->y2 = r->y1; r->y1 = y; return y; }

typedef struct { float dur, f0a, f0b, f0c; float F1a, F2a, F1b, F2b; float hT, breath, creak, endCut; } VoiceDef;

static void genVoice(int id, const VoiceDef* d) {
	int n = (int)(RATE * d->dur);
	s16* b = (s16*)linearAlloc(n * sizeof(s16));
	if (!b) return;
	s_buf[id] = b; s_len[id] = n;
	Reso r1 = { 0 }, r2 = { 0 }, r3 = { 0 };
	float ph = 0, lp = 0, peak = 1e-6f, gPrev = 0;
	float* tmp = (float*)malloc(n * sizeof(float));
	if (!tmp) return;
	for (int i = 0; i < n; i++) {
		float k = (float)i / n, t = (float)i / RATE;
		// Tonhoehenverlauf (drei Punkte) mit leichtem Vibrato
		float f0 = k < 0.4f ? d->f0a + (d->f0b - d->f0a) * (k / 0.4f) : d->f0b + (d->f0c - d->f0b) * ((k - 0.4f) / 0.6f);
		f0 *= 1 + 0.015f * sinf(t * 38) + d->creak * 0.05f * noise();
		float F1 = d->F1a + (d->F1b - d->F1a) * k, F2 = d->F2a + (d->F2b - d->F2a) * k;
		if ((i & 15) == 0) { resoSet(&r1, F1, 90); resoSet(&r2, F2, 120); resoSet(&r3, 2700, 180); }
		ph += f0 / RATE;
		float fr = ph - floorf(ph);
		// Rosenberg-Impuls (Luftstrom), Anregung = Ableitung -> obertonreich wie eine echte Stimme
		float flow = fr < 0.45f ? 0.5f * (1 - cosf(3.14159f * fr / 0.45f)) : (fr < 0.62f ? cosf(3.14159f * (fr - 0.45f) / 0.34f) : 0);
		float glott = (flow - gPrev) * 18; gPrev = flow;
		float nz = noise();
		lp += (nz - lp) * 0.6f;
		// 'h'-Anlaut: nur Hauch, dann Stimme
		float hv = t < d->hT ? 1 - t / d->hT : 0;
		float src = glott * (1 - hv) + lp * (hv * 1.2f + d->breath);
		float v = resoRun(&r1, src) * 1.0f + resoRun(&r2, src) * 0.8f + resoRun(&r3, src) * 0.35f;
		// Huellkurve: schneller Einsatz, Halten, Abklingen (endCut: hartes Ende)
		float env = fminf(1, t / 0.015f) * (k < d->endCut ? 1 : expf(-(k - d->endCut) * 14));
		v *= env;
		tmp[i] = v;
		if (fabsf(v) > peak) peak = fabsf(v);
	}
	// auf feste Lautstaerke normieren (ohne Uebersteuern)
	for (int i = 0; i < n; i++) b[i] = (s16)(tmp[i] / peak * 22000);
	free(tmp);
	DSP_FlushDataCache(b, n * sizeof(s16));
}

// Lumi: helles Glitzern (Glocken + Schimmer) statt Worten
static void genLumi(int id, float dur, int talk) {
	int n = (int)(RATE * dur);
	s16* b = (s16*)linearAlloc(n * sizeof(s16));
	if (!b) return;
	s_buf[id] = b; s_len[id] = n;
	const float notesA[4] = { 88, 93, 96, 100 }, notesB[3] = { 91, 95, 98 };
	for (int i = 0; i < n; i++) {
		float t = (float)i / RATE, v = 0;
		int cnt = talk ? 3 : 4;
		for (int j = 0; j < cnt; j++) {
			float st = j * (talk ? 0.05f : 0.07f), tt = t - st;
			if (tt < 0) continue;
			float f = 440.0f * powf(2.0f, ((talk ? notesB[j] : notesA[j]) - 69) / 12.0f);
			v += (sinf(6.2832f * f * tt) + 0.3f * sinf(6.2832f * f * 2.76f * tt)) * expf(-tt * (talk ? 14 : 7)) * 0.22f;
		}
		v += noise() * 0.03f * expf(-t * 8) * (0.5f + 0.5f * sinf(t * 300));
		v = v > 1 ? 1 : (v < -1 ? -1 : v);
		b[i] = (s16)(v * 24000);
	}
	DSP_FlushDataCache(b, n * sizeof(s16));
}

// ------------------------------------------------------------ Musik
typedef struct { float bpm; int bars; const int (*ch)[3]; const int* mel; int melLen; int drums; float pad, bell; int root; } Song;

static const int chMinor[8][3] = { { 50, 53, 57 }, { 46, 50, 53 }, { 48, 52, 55 }, { 45, 49, 52 }, { 50, 53, 57 }, { 43, 46, 50 }, { 45, 48, 52 }, { 45, 49, 52 } };
static const int chDark[8][3] = { { 45, 48, 52 }, { 45, 48, 51 }, { 44, 48, 51 }, { 45, 48, 52 }, { 41, 45, 48 }, { 40, 44, 47 }, { 45, 48, 52 }, { 46, 50, 53 } };
static const int chBoss[8][3] = { { 45, 48, 52 }, { 45, 48, 52 }, { 41, 45, 48 }, { 43, 47, 50 }, { 45, 48, 52 }, { 45, 48, 52 }, { 46, 50, 53 }, { 44, 47, 52 } };
static const int melOver[32] = { 74, 0, 72, 69, 70, 0, 69, 65, 67, 0, 0, 0, 69, 0, 0, 0, 74, 0, 76, 77, 76, 0, 74, 72, 73, 0, 0, 0, 0, 0, 0, 0 };
static const int melTitle[32] = { 62, 0, 65, 0, 69, 0, 74, 0, 72, 0, 70, 0, 69, 0, 0, 0, 62, 0, 65, 0, 69, 0, 73, 0, 74, 0, 0, 0, 0, 0, 0, 0 };
static const int melDungeon[32] = { 81, 0, 0, 0, 0, 0, 80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 77, 0, 0, 0, 76, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
static const int melBoss[32] = { 69, 72, 76, 72, 69, 72, 76, 77, 76, 72, 69, 72, 68, 71, 76, 71, 69, 72, 76, 79, 77, 76, 74, 72, 70, 74, 77, 74, 68, 71, 74, 76 };
static const int melFinal[32] = { 76, 0, 72, 0, 69, 0, 68, 0, 69, 72, 76, 81, 80, 0, 0, 0, 77, 0, 74, 0, 70, 0, 69, 0, 68, 71, 74, 77, 76, 0, 0, 0 };

// Musik wird stueckweise erzeugt (audio_update pro Bild), damit nichts haengt
typedef struct {
	int active, track, i, n, dpos, dlen, lastNote;
	Song s;
	float spb, phB, phP[3], phP2[3], phL, lp, hp, padLp, noteT;
} MusGen;
static MusGen G;
static float s_delay[RATE / 2];
static inline float fsin(float ph) { float f = ph - floorf(ph); return s_sinTab[(int)(f * 1024) & 1023]; }
static inline float mfreq(int n) { return s_midiTab[n & 127]; }

static void genMusicStart(int track) {
	Song s;
	switch (track) {
	case MUS_TITLE: s = (Song){ 64, 8, chMinor, melTitle, 32, 0, 0.12f, 0.10f, 0 }; break;
	case MUS_OVER: s = (Song){ 70, 8, chMinor, melOver, 32, 0, 0.10f, 0.11f, 0 }; break;
	case MUS_DUNGEON: s = (Song){ 56, 8, chDark, melDungeon, 32, 0, 0.12f, 0.08f, 0 }; break;
	case MUS_BOSS: s = (Song){ 138, 8, chBoss, melBoss, 32, 2, 0.06f, 0.09f, 0 }; break;
	default: s = (Song){ 120, 8, chBoss, melFinal, 32, 1, 0.08f, 0.10f, 0 }; break;
	}
	memset(&G, 0, sizeof(G));
	G.s = s; G.track = track;
	G.spb = 60.0f / s.bpm;
	G.n = (int)(RATE * G.spb * 4 * s.bars);
	if (G.n > s_musicCap) {
		if (s_music) linearFree(s_music);
		s_music = (s16*)linearAlloc(G.n * sizeof(s16));
		s_musicCap = s_music ? G.n : 0;
		if (!s_music) return;
	}
	memset(s_delay, 0, sizeof(s_delay));
	G.dlen = (int)(RATE * G.spb * 0.75f > RATE / 2 - 1 ? RATE / 2 - 1 : RATE * G.spb * 0.75f);
	G.lastNote = -1;
	G.active = 1;
}

static void genMusicStep(int count) {
	Song* s = &G.s;
	int end = G.i + count; if (end > G.n) end = G.n;
	float spb = G.spb, invR = 1.0f / RATE;
	for (int i = G.i; i < end; i++) {
		float t = (float)i * invR;
		float beat = t / spb;
		int bar = (int)(beat * 0.25f) % s->bars;
		float inBeat = beat - floorf(beat), b2 = beat * 2, in8 = b2 - floorf(b2);
		const int* c = s->ch[bar];
		float v = 0;
		// Flaechenklang (zwei verstimmte Saegezaehne, gefiltert)
		float pad = 0;
		for (int k = 0; k < 3; k++) {
			float f = mfreq(c[k]) * invR;
			G.phP[k] += f; G.phP2[k] += f * 1.006f;
			pad += saw(G.phP[k]) + saw(G.phP2[k]);
		}
		G.padLp += (pad - G.padLp) * 0.04f;
		float barPos = beat * 0.25f - floorf(beat * 0.25f);
		v += G.padLp * s->pad * (0.7f + 0.3f * fsin(barPos * 0.5f));
		// Bass
		if (s->drums) {
			int b8 = (int)b2 & 1;
			G.phB += mfreq(c[0] - 12 + (b8 && s->drums == 2 ? 12 : 0)) * invR;
			v += saw(G.phB) * 0.18f * (1 - in8 * 0.7f);
		} else {
			G.phB += mfreq(c[0] - 12) * invR;
			v += fsin(G.phB) * 0.16f;
		}
		// Melodie: Glocke mit Abklingen
		int li = ((int)b2) % s->melLen;
		int ln = s->mel[li];
		if (ln && li != G.lastNote) { G.lastNote = li; G.noteT = 0; G.phL = 0; }
		if (!ln && li != G.lastNote) G.lastNote = li;
		G.noteT += invR;
		if (s->mel[G.lastNote >= 0 ? G.lastNote : 0]) {
			int nn = s->mel[G.lastNote];
			G.phL += mfreq(nn) * invR;
			float env = expf(-G.noteT * (s->drums ? 6 : 2.2f));
			v += (fsin(G.phL) + 0.35f * fsin(G.phL * 2.01f) + 0.12f * fsin(G.phL * 3.98f)) * s->bell * env;
		}
		// Schlagzeug
		if (s->drums) {
			float nz = noise();
			G.hp = nz - G.lp; G.lp += (nz - G.lp) * 0.5f;
			if (inBeat < 0.3f) { float kt = inBeat * spb; v += fsin((50 + 110 * expf(-kt * 30)) * kt) * expf(-kt * 12) * 0.45f; }
			int bn = (int)beat % 4;
			if ((bn == 1 || bn == 3) && inBeat < 0.4f) v += nz * expf(-inBeat * spb * 16) * 0.2f;
			if ((int)b2 & 1) v += G.hp * expf(-in8 * spb * 0.5f * 50) * 0.08f;
		}
		// Hall (einfaches Echo)
		float d = s_delay[G.dpos];
		s_delay[G.dpos] = v + d * 0.35f;
		G.dpos = (G.dpos + 1) % G.dlen;
		v = v + d * 0.3f;
		v = v > 1 ? 1 : (v < -1 ? -1 : v);
		s_music[i] = (s16)(v * 21000);
	}
	G.i = end;
}

void audio_init(void) {
	for (int i = 0; i < 128; i++) s_midiTab[i] = 440.0f * powf(2.0f, (i - 69) / 12.0f);
	for (int i = 0; i < 1024; i++) s_sinTab[i] = sinf(i * 6.2831853f / 1024);
	if (R_FAILED(ndspInit())) { s_ok = 0; return; }
	s_ok = 1;
	ndspSetOutputMode(NDSP_OUTPUT_STEREO);
	for (int c = 0; c < 9; c++) {
		ndspChnReset(c);
		ndspChnSetInterp(c, NDSP_INTERP_LINEAR);
		ndspChnSetRate(c, RATE);
		ndspChnSetFormat(c, NDSP_FORMAT_MONO_PCM16);
	}
	static const float dur[SFX_COUNT] = { 0.18f, 0.18f, 0.25f, 0.6f, 0.3f, 0.35f, 1.2f, 0.5f, 0.6f, 1.3f, 0.8f,
		0.45f, 0.3f, 0.12f, 0.6f, 0.9f, 0.35f, 0.5f, 1.4f, 0.2f, 0.05f, 1.2f, 0.6f, 1.2f, 0.35f, 0.08f };
	for (int i = 0; i < SFX_V_ATK1; i++) gen(i, dur[i]);
	//                         dur   f0a  f0b  f0c   F1a  F2a  F1b  F2b   hT    breath creak endCut
	static const VoiceDef V[8] = {
		{ 0.24f, 300, 285, 230, 780, 1250, 700, 1150, 0.035f, 0.08f, 0.1f, 0.55f },  // "Hah!"
		{ 0.22f, 320, 330, 260, 520, 1900, 760, 1300, 0.03f, 0.08f, 0.1f, 0.6f },   // "Hyeh!"
		{ 0.3f, 290, 340, 250, 650, 1150, 800, 1250, 0.04f, 0.1f, 0.15f, 0.5f },    // "Haa-ah!"
		{ 0.62f, 320, 400, 290, 380, 2250, 820, 1250, 0.04f, 0.08f, 0.1f, 0.65f },  // "Hyaaah!" (Wirbel)
		{ 0.45f, 260, 330, 230, 700, 1200, 820, 1300, 0.06f, 0.1f, 0.2f, 0.6f },    // "Hhaaa!" (schwer)
		{ 0.13f, 290, 280, 250, 450, 950, 400, 900, 0.03f, 0.1f, 0.05f, 0.5f },     // "Hup"
		{ 0.32f, 250, 210, 165, 760, 1200, 600, 1000, 0.01f, 0.2f, 0.5f, 0.4f },    // "Agh!"
		{ 1.0f, 270, 230, 140, 760, 1250, 600, 950, 0.02f, 0.18f, 0.4f, 0.35f },    // Fall
	};
	for (int i = 0; i < 8; i++) genVoice(SFX_V_ATK1 + i, &V[i]);
	genLumi(SFX_LUMI, 0.55f, 0);
	genLumi(SFX_LUMI_TALK, 0.3f, 1);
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
	if (!s_ok) return;
	if (!on && s_playing) { ndspChnWaveBufClear(MUSIC_CH); s_playing = 0; }
	if (on && !s_playing && s_track != MUS_NONE) { int t = s_track; s_track = MUS_NONE; audio_music(t); }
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

void audio_music(int track) {
	if (!s_ok) { s_track = track; return; }
	if (track == s_track && (s_playing || G.active || !s_enabled)) return;
	if (s_playing) { ndspChnWaveBufClear(MUSIC_CH); s_playing = 0; }
	G.active = 0;
	s_track = track;
	if (track == MUS_NONE || !s_enabled) return;
	// warten, bis der Kanal den alten Puffer freigegeben hat, dann stueckweise neu erzeugen
	while (ndspChnIsPlaying(MUSIC_CH)) svcSleepThread(1000000);
	genMusicStart(track);
}

// pro Bild aufrufen: erzeugt ein Stueck Musik und startet sie, sobald sie fertig ist
void audio_update(void) {
	if (!s_ok || !G.active || !s_music) return;
	genMusicStep(4000);
	if (G.i < G.n) return;
	G.active = 0;
	DSP_FlushDataCache(s_music, G.n * sizeof(s16));
	memset(&s_musicWave, 0, sizeof(s_musicWave));
	s_musicWave.data_vaddr = s_music;
	s_musicWave.nsamples = G.n;
	s_musicWave.looping = true;
	float mix[12] = { 0 };
	mix[0] = mix[1] = 0.5f;
	ndspChnSetMix(MUSIC_CH, mix);
	ndspChnWaveBufAdd(MUSIC_CH, &s_musicWave);
	s_playing = 1;
}
