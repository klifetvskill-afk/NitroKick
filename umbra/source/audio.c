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
// Kaels Schreie: Kaskaden-Formantsynthese nach Klatt. Quelle ist der abgeleitete Luftstrom der
// Stimmlippen (KLGLOTT-Impuls mit hartem Schluss) mit Jitter, Shimmer und Knarren, dazu ein
// pulssynchroner Hauch. Jeder Schrei ist eine Folge von Stuetzpunkten (Tonhoehe, Formanten,
// Stimme, Hauch), danach etwas Pressung und ein kleiner Raum.
typedef struct { float a, b, c, y1, y2; } Rz;
static void rzSet(Rz* r, float f, float bw) {
	float e = expf(-3.14159f * bw / RATE);
	r->c = -e * e; r->b = 2 * e * cosf(6.28318f * f / RATE); r->a = 1 - r->b - r->c;
}
static inline float rzRun(Rz* r, float x) { float y = r->a * x + r->b * r->y1 + r->c * r->y2; r->y2 = r->y1; r->y1 = y; return y; }

// Stuetzpunkt: Zeit (s), Grundton (Hz), Formanten F1-F3 (Hz), Stimme, Hauch, Knarren (0..1)
typedef struct { float t, f0, F1, F2, F3, av, ah, cr; } VKey;
// oq: Oeffnungsanteil (klein = gepresst, hell), tilt: Daempfung der Obertoene, jit/shim: Unruhe
typedef struct { const VKey* k; int nk; float oq, tilt, jit, shim, drive; } VoiceDef;

#define VOICE_TAIL 0.14f
static float s_comb[1400];

static void genVoice(int id, const VoiceDef* d) {
	int nv = (int)(RATE * d->k[d->nk - 1].t), n = nv + (int)(RATE * VOICE_TAIL);
	s16* b = (s16*)linearAlloc(n * sizeof(s16));
	if (!b) return;
	float* tmp = (float*)malloc(n * sizeof(float));
	if (!tmp) { linearFree(b); return; }
	s_buf[id] = b; s_len[id] = n;
	Rz r[5]; memset(r, 0, sizeof(r));
	rzSet(&r[3], 3550, 250); rzSet(&r[4], 4400, 320);
	float ph = 0, fm = 1, amp = 1, drift = 0, tl = 0, nPrev = 0, hx = 0, he = 0, hy = 0, peak = 1e-6f;
	int odd = 0, ki = 0;
	for (int i = 0; i < n; i++) {
		float v = 0;
		if (i < nv) {
			float t = (float)i / RATE;
			while (ki < d->nk - 2 && t >= d->k[ki + 1].t) ki++;
			const VKey* A = &d->k[ki]; const VKey* B = &d->k[ki + 1];
			float u = (t - A->t) / (B->t - A->t); u = u < 0 ? 0 : (u > 1 ? 1 : u);
			u = u * u * (3 - 2 * u);
#define VL(f) (A->f + (B->f - A->f) * u)
			float f0 = VL(f0), av = VL(av), ah = VL(ah), cr = VL(cr);
			if ((i & 7) == 0) { rzSet(&r[0], VL(F1), 95 + ah * 80); rzSet(&r[1], VL(F2), 100); rzSet(&r[2], VL(F3), 160); }
#undef VL
			// neue Periode: Jitter und Drift der Tonhoehe, Shimmer, beim Knarren jede zweite Periode laenger und leiser
			ph += f0 * fm / RATE;
			if (ph >= 1) {
				ph -= 1; odd ^= 1;
				drift += noise() * 0.006f - drift * 0.15f;
				fm = 1 + d->jit * noise() + drift - (odd ? cr * 0.4f : 0);
				amp = 1 + d->shim * noise() - (odd ? cr * 0.55f : 0);
			}
			// laut = gepresst: kuerzere Oeffnung, hellerer Klang
			float oq = d->oq + (1 - av) * 0.18f;
			float p = ph / oq, g = p < 1 ? 2 * p - 3 * p * p : 0;
			float tc = d->tilt * (1.3f - 0.55f * av); if (tc > 0.93f) tc = 0.93f;
			tl += (g - tl) * (1 - tc);
			// Hauch: leicht aufgehelltes Rauschen, waehrend der Stimme im Takt der Oeffnung
			float nz = noise(), asp = nz - nPrev * 0.7f; nPrev = nz;
			float gate = av > 0.05f ? (p < 1 ? 1.0f : 0.3f) : 1.0f;
			v = av * amp * tl + ah * asp * gate * 1.2f;
			for (int j = 0; j < 5; j++) v = rzRun(&r[j], v);
		}
		// Hoehen leicht anheben (ein Schrei ist hell), Gleichanteil und Rumpeln unter 70 Hz entfernen
		float e = v - 0.5f * hx;
		hy = e - he + 0.98f * hy; hx = v; he = e;
		tmp[i] = hy;
		if (fabsf(hy) > peak) peak = fabsf(hy);
	}
	// Pressung (weiche Saettigung), dann kleiner Raum: fruehe Reflexionen und kurzer Nachhall
	float dn = tanhf(d->drive);
	for (int i = 0; i < n; i++) tmp[i] = tanhf(tmp[i] / peak * d->drive) / dn;
	static const int tapD[4] = { 287, 509, 773, 1103 };
	static const float tapG[4] = { 0.15f, 0.10f, 0.07f, 0.05f };
	for (int i = n - 1; i >= 0; i--) {
		float w = 0;
		for (int j = 0; j < 4; j++) if (i >= tapD[j]) w += tmp[i - tapD[j]] * tapG[j];
		tmp[i] += w;
	}
	memset(s_comb, 0, sizeof(s_comb));
	float clp = 0; peak = 1e-6f;
	for (int i = 0, cp = 0; i < n; i++) {
		float o = s_comb[cp];
		clp += (o - clp) * 0.45f;
		s_comb[cp] = tmp[i] + clp * 0.42f;
		cp = (cp + 1) % 1301;
		tmp[i] += clp * 0.14f;
		if (fabsf(tmp[i]) > peak) peak = fabsf(tmp[i]);
	}
	// sanft ausblenden und auf feste Lautstaerke bringen
	for (int i = 0; i < n; i++) {
		float f = i > n - 400 ? (n - i) / 400.0f : 1;
		b[i] = (s16)(tmp[i] / peak * f * 23000);
	}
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
	// Kaels Schreie (Stimme eines Jugendlichen im Stimmbruch, kraftvoll statt hoch)
	//                 t      f0   F1   F2    F3    av    ah    cr
	static const VKey kAtk1[] = { // "Hah!"
		{ 0.000f, 205, 760, 1280, 2600, 0.00f, 0.00f, 0 }, { 0.018f, 208, 760, 1280, 2600, 0.00f, 0.60f, 0 },
		{ 0.050f, 222, 800, 1300, 2600, 0.90f, 0.25f, 0 }, { 0.085f, 248, 840, 1320, 2620, 1.00f, 0.15f, 0 },
		{ 0.150f, 236, 820, 1300, 2600, 0.90f, 0.15f, 0 }, { 0.205f, 196, 720, 1270, 2580, 0.30f, 0.28f, 0.3f },
		{ 0.250f, 172, 660, 1250, 2550, 0.00f, 0.00f, 0.5f } };
	static const VKey kAtk2[] = { // "Heh!"
		{ 0.000f, 220, 480, 1950, 2700, 0.00f, 0.00f, 0 }, { 0.015f, 222, 480, 1950, 2700, 0.00f, 0.55f, 0 },
		{ 0.042f, 236, 560, 1900, 2680, 0.90f, 0.22f, 0 }, { 0.072f, 262, 640, 1820, 2650, 1.00f, 0.14f, 0 },
		{ 0.130f, 248, 620, 1780, 2640, 0.85f, 0.15f, 0 }, { 0.170f, 208, 560, 1720, 2600, 0.28f, 0.25f, 0.3f },
		{ 0.210f, 182, 520, 1680, 2600, 0.00f, 0.00f, 0.5f } };
	static const VKey kAtk3[] = { // "Hyaah!" (Kombo-Ende)
		{ 0.000f, 225, 320, 2250, 2950, 0.00f, 0.00f, 0 }, { 0.018f, 228, 320, 2250, 2950, 0.00f, 0.55f, 0 },
		{ 0.045f, 245, 340, 2200, 2900, 0.75f, 0.20f, 0 }, { 0.095f, 282, 820, 1420, 2650, 1.00f, 0.15f, 0 },
		{ 0.190f, 290, 850, 1350, 2620, 1.00f, 0.15f, 0 }, { 0.265f, 236, 760, 1300, 2600, 0.45f, 0.25f, 0.2f },
		{ 0.330f, 182, 660, 1260, 2560, 0.00f, 0.00f, 0.5f } };
	static const VKey kSpin[] = { // "Hyaaaah!" (Wirbelschlag)
		{ 0.000f, 215, 320, 2250, 2950, 0.00f, 0.00f, 0 }, { 0.022f, 218, 320, 2250, 2950, 0.00f, 0.55f, 0 },
		{ 0.055f, 236, 340, 2200, 2900, 0.75f, 0.20f, 0 }, { 0.120f, 272, 800, 1450, 2650, 1.00f, 0.15f, 0 },
		{ 0.320f, 312, 860, 1350, 2620, 1.00f, 0.16f, 0 }, { 0.460f, 300, 850, 1330, 2620, 0.95f, 0.16f, 0 },
		{ 0.570f, 244, 770, 1300, 2600, 0.42f, 0.26f, 0.2f }, { 0.660f, 186, 660, 1250, 2560, 0.00f, 0.00f, 0.5f } };
	static const VKey kHeavy[] = { // "Hhn-RAAH!" (schwerer Schlag: gepresster Anlauf, dann Ausbruch)
		{ 0.000f, 150, 600, 1250, 2600, 0.00f, 0.00f, 0 }, { 0.022f, 152, 600, 1250, 2600, 0.00f, 0.65f, 0 },
		{ 0.065f, 165, 640, 1250, 2600, 0.55f, 0.30f, 0.65f }, { 0.130f, 238, 830, 1300, 2600, 1.00f, 0.20f, 0.1f },
		{ 0.300f, 266, 860, 1320, 2600, 1.00f, 0.18f, 0 }, { 0.400f, 220, 770, 1280, 2580, 0.45f, 0.26f, 0.25f },
		{ 0.480f, 170, 660, 1250, 2550, 0.00f, 0.00f, 0.55f } };
	static const VKey kRoll[] = { // "Hup!" (kurzer Atemstoss mit Lippenschluss)
		{ 0.000f, 190, 600, 1250, 2600, 0.00f, 0.00f, 0 }, { 0.012f, 192, 600, 1250, 2600, 0.00f, 0.50f, 0 },
		{ 0.034f, 205, 650, 1250, 2600, 0.85f, 0.20f, 0 }, { 0.078f, 212, 630, 1200, 2550, 0.90f, 0.15f, 0 },
		{ 0.106f, 196, 340, 900, 2400, 0.35f, 0.05f, 0 }, { 0.122f, 190, 280, 850, 2400, 0.00f, 0.00f, 0 },
		{ 0.132f, 190, 600, 1200, 2500, 0.00f, 0.30f, 0 }, { 0.160f, 190, 600, 1200, 2500, 0.00f, 0.00f, 0 } };
	static const VKey kHurt[] = { // "Agh!" (harter Einsatz ohne h, fallend, knarrendes Ende)
		{ 0.000f, 285, 650, 1250, 2600, 0.00f, 0.00f, 0 }, { 0.008f, 292, 700, 1250, 2600, 1.00f, 0.28f, 0 },
		{ 0.060f, 280, 730, 1250, 2600, 1.00f, 0.22f, 0 }, { 0.160f, 218, 680, 1200, 2550, 0.70f, 0.28f, 0.3f },
		{ 0.255f, 160, 600, 1150, 2500, 0.30f, 0.22f, 0.7f }, { 0.340f, 132, 550, 1100, 2500, 0.00f, 0.00f, 0.8f } };
	static const VKey kDie[] = { // langgezogener, brechender Schrei
		{ 0.000f, 270, 700, 1250, 2600, 0.00f, 0.00f, 0 }, { 0.015f, 280, 720, 1250, 2600, 0.90f, 0.30f, 0 },
		{ 0.120f, 300, 800, 1300, 2600, 1.00f, 0.25f, 0 }, { 0.400f, 245, 760, 1250, 2600, 0.80f, 0.30f, 0.1f },
		{ 0.700f, 180, 650, 1150, 2550, 0.45f, 0.35f, 0.4f }, { 0.950f, 132, 560, 1100, 2500, 0.15f, 0.25f, 0.8f },
		{ 1.100f, 115, 500, 1050, 2500, 0.00f, 0.00f, 0.9f } };
#define VK(a) a, (int)(sizeof(a) / sizeof(a[0]))
	static const VoiceDef V[8] = {
		{ VK(kAtk1), 0.46f, 0.20f, 0.014f, 0.07f, 1.6f },
		{ VK(kAtk2), 0.46f, 0.20f, 0.014f, 0.07f, 1.6f },
		{ VK(kAtk3), 0.44f, 0.16f, 0.016f, 0.08f, 1.9f },
		{ VK(kSpin), 0.44f, 0.16f, 0.016f, 0.08f, 1.9f },
		{ VK(kHeavy), 0.43f, 0.14f, 0.018f, 0.09f, 2.2f },
		{ VK(kRoll), 0.52f, 0.35f, 0.012f, 0.06f, 1.3f },
		{ VK(kHurt), 0.50f, 0.20f, 0.022f, 0.11f, 1.8f },
		{ VK(kDie), 0.58f, 0.30f, 0.022f, 0.11f, 1.5f },
	};
#undef VK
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
	// Kaels Schreie klingen nie zweimal gleich: Tonhoehe um ein paar Prozent streuen
	static unsigned vr = 777;
	float rate = RATE;
	if (id >= SFX_V_ATK1 && id <= SFX_V_DIE) { vr = vr * 1664525u + 1013904223u; rate *= 0.955f + 0.09f * ((vr >> 16) & 1023) / 1023.0f; }
	ndspChnSetRate(ch, rate);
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
