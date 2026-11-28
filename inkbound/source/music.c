/*
 * music.c - real-time big band synthesiser and sequencer.
 * Every song is composed procedurally from a seed + style parameters:
 *   - chord progression (16 bars, jazz harmony: ii-V-I, minor blues ...)
 *   - walking bass (or two-beat bass), chord-tone aware
 *   - piano comping (Charleston rhythm stabs)
 *   - swing drums (ride, hi-hat, kick, snare comping, fills)
 *   - lead melody (trumpet / clarinet / trombone wavetables, vibrato)
 *     built from motifs in an AABA form
 *   - a sustained counter line (guide tones)
 * Output: mono 16-bit at AUDIO_RATE. All original material.
 */
#include "audio.h"
#include "util.h"

#define R AUDIO_RATE
#define WT 256
enum { W_SINE, W_TRUMPET, W_CLARINET, W_TROMBONE, W_PIANO, W_BASS, W_COUNT };
static float s_wt[W_COUNT][WT];

enum { Q_MAJ6, Q_MAJ7, Q_MIN7, Q_DOM7, Q_MIN6, Q_DIM7 };
static const int s_chordIv[6][4] = { {0,4,7,9}, {0,4,7,11}, {0,3,7,10}, {0,4,7,10}, {0,3,7,9}, {0,3,6,9} };
static const int s_scale[6][7] = { {0,2,4,5,7,9,11}, {0,2,4,5,7,9,11}, {0,2,3,5,7,9,10}, {0,2,4,5,7,9,10}, {0,2,3,5,7,9,11}, {0,2,3,5,6,8,9} };

typedef struct { int root, q; } Chord;
typedef struct {
	int bpm, key, lead, counterInst;
	float swing;       /* 0.5 straight, 0.66 hard swing */
	int style;         /* 0 swing walk, 1 two-beat/march, 2 hot (busy drums) */
	int prog;
	uint32_t seed;
	int loop;
	float density;     /* melody note density */
} SongDef;

/* 16-bar progressions (degree root offset in semitones, quality) */
static const Chord s_progs[5][16] = {
	/* 0: major "rhythm" I vi ii V */
	{ {0,Q_MAJ6},{9,Q_MIN7},{2,Q_MIN7},{7,Q_DOM7},{0,Q_MAJ6},{9,Q_MIN7},{2,Q_MIN7},{7,Q_DOM7},
	  {4,Q_DOM7},{4,Q_DOM7},{9,Q_DOM7},{9,Q_DOM7},{2,Q_DOM7},{2,Q_DOM7},{7,Q_DOM7},{7,Q_DOM7} },
	/* 1: minor blues */
	{ {0,Q_MIN6},{0,Q_MIN6},{0,Q_MIN6},{0,Q_DOM7},{5,Q_MIN7},{5,Q_MIN7},{0,Q_MIN6},{0,Q_MIN6},
	  {8,Q_DOM7},{7,Q_DOM7},{0,Q_MIN6},{7,Q_DOM7},{0,Q_MIN6},{5,Q_MIN7},{2,Q_DIM7},{7,Q_DOM7} },
	/* 2: major ii-V-I cycle */
	{ {2,Q_MIN7},{7,Q_DOM7},{0,Q_MAJ7},{0,Q_MAJ6},{4,Q_MIN7},{9,Q_DOM7},{2,Q_MIN7},{7,Q_DOM7},
	  {5,Q_MAJ7},{5,Q_MIN6},{0,Q_MAJ6},{9,Q_DOM7},{2,Q_MIN7},{7,Q_DOM7},{0,Q_MAJ6},{7,Q_DOM7} },
	/* 3: minor drama i - VI - ii° - V */
	{ {0,Q_MIN6},{8,Q_MAJ7},{2,Q_DIM7},{7,Q_DOM7},{0,Q_MIN6},{8,Q_MAJ7},{2,Q_DIM7},{7,Q_DOM7},
	  {5,Q_MIN7},{10,Q_DOM7},{3,Q_MAJ7},{8,Q_MAJ7},{2,Q_DIM7},{7,Q_DOM7},{0,Q_MIN6},{7,Q_DOM7} },
	/* 4: major blues */
	{ {0,Q_DOM7},{5,Q_DOM7},{0,Q_DOM7},{0,Q_DOM7},{5,Q_DOM7},{6,Q_DIM7},{0,Q_DOM7},{9,Q_DOM7},
	  {2,Q_MIN7},{7,Q_DOM7},{0,Q_DOM7},{7,Q_DOM7},{0,Q_DOM7},{5,Q_DOM7},{0,Q_DOM7},{7,Q_DOM7} },
};

static const SongDef s_songs[SONG_COUNT] = {
	/* TITLE  */ { 168, 53, W_TRUMPET, W_CLARINET, 0.64f, 0, 0, 101, 1, 0.65f },
	/* MAP    */ { 124, 58, W_CLARINET, W_TROMBONE, 0.62f, 1, 2, 202, 1, 0.5f },
	/* LEVEL1 */ { 178, 55, W_TRUMPET, W_TROMBONE, 0.64f, 2, 4, 303, 1, 0.7f },
	/* LEVEL2 */ { 140, 48, W_CLARINET, W_TROMBONE, 0.66f, 0, 1, 404, 1, 0.55f },
	/* LEVEL3 */ { 190, 50, W_TROMBONE, W_TRUMPET, 0.56f, 1, 3, 505, 1, 0.65f },
	/* BOSS1  */ { 204, 51, W_TRUMPET, W_CLARINET, 0.64f, 2, 0, 606, 1, 0.8f },
	/* BOSS2  */ { 170, 57, W_CLARINET, W_TRUMPET, 0.62f, 0, 3, 707, 1, 0.75f },
	/* BOSS3  */ { 212, 48, W_TRUMPET, W_TROMBONE, 0.52f, 1, 1, 808, 1, 0.8f },
	/* BOSS4  */ { 152, 52, W_TROMBONE, W_CLARINET, 0.66f, 0, 1, 909, 1, 0.6f },
	/* BOSS5  */ { 226, 55, W_TRUMPET, W_CLARINET, 0.6f, 2, 3, 1010, 1, 0.85f },
	/* SHOP   */ { 112, 53, W_PIANO, W_CLARINET, 0.64f, 1, 2, 1111, 1, 0.45f },
	/* WIN    */ { 150, 60, W_TRUMPET, W_TROMBONE, 0.6f, 2, 0, 1212, 0, 0 },
	/* LOSE   */ { 90, 48, W_TROMBONE, W_CLARINET, 0.5f, 1, 1, 1313, 0, 0 },
};

#define BARS 16
#define STEPS (BARS * 8)  /* 8th notes */
typedef struct {
	int8_t lead[STEPS];     /* MIDI note, 0 rest, -1 hold */
	int8_t counter[BARS * 2];
	int8_t bass[BARS * 4];
	uint8_t comp[STEPS];    /* piano stab on this step */
	uint8_t drum[STEPS];    /* bit0 kick, bit1 snare, bit2 ride, bit3 hat, bit4 crash */
	int steps;
} Pattern;

typedef struct { float ph, inc, amp, env, dec, att, vib; int wave, on, stage; } Voice; /* stage 0 attack, 1 decay, 2 release */
enum { V_LEAD, V_COUNTER, V_BASS, V_P0, V_P1, V_P2, V_P3, V_NUM };

static Pattern s_pat;
static Voice s_v[V_NUM];
static volatile int s_req = SONG_NONE;
static int s_song = SONG_NONE;
static int s_step, s_stepSamples, s_stepPos;
static float s_beatSamples;
static float s_kickPh, s_kickEnv, s_snEnv, s_rideEnv, s_hatEnv, s_crashEnv, s_lp1, s_lp2, s_lp3;
static uint32_t s_ns = 1;
static uint32_t s_r;
static float s_fade = 1;

static float nz(void) { s_ns = s_ns * 1664525u + 1013904223u; return ((int32_t)s_ns >> 8) / 8388608.0f; }
static uint32_t rr(void) { s_r ^= s_r << 13; s_r ^= s_r >> 17; s_r ^= s_r << 5; return s_r; }
static int ri(int n) { return (int)(rr() % (uint32_t)n); }
static float mtof(int m) { return 440.0f * powf(2.0f, (m - 69) / 12.0f); }

void music_init(void) {
	static const float harm[W_COUNT][9] = {
		{ 1, 0, 0, 0, 0, 0, 0, 0, 0 },
		{ 1, 0.85f, 0.7f, 0.55f, 0.42f, 0.3f, 0.2f, 0.14f, 0.08f },
		{ 1, 0.05f, 0.65f, 0.04f, 0.4f, 0.03f, 0.22f, 0.02f, 0.1f },
		{ 1, 0.7f, 0.42f, 0.25f, 0.14f, 0.08f, 0.04f, 0, 0 },
		{ 1, 0.45f, 0.25f, 0.14f, 0.08f, 0.04f, 0.02f, 0, 0 },
		{ 1, 0.4f, 0.12f, 0.05f, 0, 0, 0, 0, 0 },
	};
	for (int w = 0; w < W_COUNT; w++) {
		float mx = 0;
		for (int i = 0; i < WT; i++) {
			float v = 0;
			for (int h = 0; h < 9; h++) v += harm[w][h] * sinf(TAU_F * (h + 1) * i / WT);
			s_wt[w][i] = v;
			if (fabsf(v) > mx) mx = fabsf(v);
		}
		for (int i = 0; i < WT; i++) s_wt[w][i] /= mx;
	}
}

static int chord_tone(const Chord* c, int key, int idx, int lo, int hi, int near) {
	/* the chord tone 'idx' closest to 'near' within [lo,hi] */
	int pc = (key + c->root + s_chordIv[c->q][idx & 3]) % 12;
	int best = lo, bd = 999;
	for (int m = lo; m <= hi; m++) if (m % 12 == pc && abs(m - near) < bd) { bd = abs(m - near); best = m; }
	return best;
}
static int scale_tone(const Chord* c, int key, int near, int dir) {
	for (int m = near + dir; m != near + dir * 13; m += dir) {
		int rel = ((m - key - c->root) % 12 + 12) % 12;
		for (int k = 0; k < 7; k++) if (s_scale[c->q][k] == rel) return m;
	}
	return near;
}

static void compose(int song) {
	const SongDef* d = &s_songs[song];
	memset(&s_pat, 0, sizeof(s_pat));
	s_r = d->seed * 2654435761u + 1;
	s_pat.steps = STEPS;
	int key = d->key;
	if (song == SONG_WIN || song == SONG_LOSE) {
		/* short jingles: 2 bars, written out */
		static const int8_t win[16] = { 72, -1, 76, 79, -1, 84, -1, -1, 83, 84, -1, -1, -1, -1, 0, 0 };
		static const int8_t lose[16] = { 67, -1, -1, 66, -1, -1, 65, -1, -1, 64, -1, -1, -1, -1, -1, 0 };
		s_pat.steps = 16;
		for (int i = 0; i < 16; i++) s_pat.lead[i] = song == SONG_WIN ? win[i] : (int8_t)(lose[i] > 0 ? lose[i] - 12 : lose[i]);
		s_pat.bass[0] = (int8_t)(song == SONG_WIN ? 48 : 43); s_pat.bass[4] = (int8_t)(song == SONG_WIN ? 43 : 40);
		s_pat.comp[0] = s_pat.comp[8] = 1;
		s_pat.drum[0] = 17; s_pat.drum[8] = song == SONG_WIN ? 17 : 1;
		s_pat.counter[0] = (int8_t)(song == SONG_WIN ? 64 : 55); s_pat.counter[2] = (int8_t)(song == SONG_WIN ? 67 : 52);
		return;
	}
	const Chord* prog = s_progs[d->prog];
	/* --- bass --- */
	int prevB = 40;
	for (int bar = 0; bar < BARS; bar++) {
		const Chord* c = &prog[bar];
		const Chord* nx = &prog[(bar + 1) % BARS];
		for (int b = 0; b < 4; b++) {
			int note;
			if (d->style == 1) { /* two-beat */
				if (b == 0) note = chord_tone(c, key, 0, 33, 52, prevB);
				else if (b == 2) note = chord_tone(c, key, 2, 33, 52, prevB);
				else note = -1;
			} else {
				if (b == 0) note = chord_tone(c, key, 0, 33, 52, prevB);
				else if (b == 3) { int tgt = chord_tone(nx, key, 0, 33, 52, prevB); note = tgt + (ri(2) ? 1 : -1); }
				else note = ri(3) ? chord_tone(c, key, 1 + ri(3), 33, 52, prevB) : scale_tone(c, key, prevB, ri(2) ? 1 : -1);
			}
			s_pat.bass[bar * 4 + b] = (int8_t)note;
			if (note > 0) prevB = note;
		}
	}
	/* --- counter line: guide tones (3rd / 7th) two per bar --- */
	int prevC = 60;
	for (int bar = 0; bar < BARS; bar++) for (int h = 0; h < 2; h++) {
		int n = chord_tone(&prog[bar], key, h ? 3 : 1, 52, 67, prevC);
		s_pat.counter[bar * 2 + h] = (int8_t)(h == 1 && n == prevC ? -1 : n);
		prevC = n;
	}
	/* --- piano comp: Charleston (1, and-of-2) with variations --- */
	for (int bar = 0; bar < BARS; bar++) {
		int v = ri(4);
		int base = bar * 8;
		if (v == 0) { s_pat.comp[base] = 1; s_pat.comp[base + 3] = 1; }
		else if (v == 1) { s_pat.comp[base + 2] = 1; s_pat.comp[base + 6] = 1; }
		else if (v == 2) { s_pat.comp[base + 1] = 1; s_pat.comp[base + 5] = 1; }
		else { s_pat.comp[base] = 1; s_pat.comp[base + 7] = 1; }
	}
	/* --- drums --- */
	for (int s = 0; s < STEPS; s++) {
		int beat = (s % 8) / 2, off = s & 1;
		uint8_t m = 0;
		if (d->style == 1) { /* march: kick 1&3, snare 2&4, straight hats */
			if (!off && (beat == 0 || beat == 2)) m |= 1;
			if (!off && (beat == 1 || beat == 3)) m |= 2;
			m |= 8;
		} else {
			/* ride: ding (1) ding-da (2, &2) ding (3) ding-da (4, &4) */
			if (!off || beat == 1 || beat == 3) m |= 4;
			if (!off && (beat == 1 || beat == 3)) m |= 8;
			if (!off) m |= (d->style == 2 || ri(3) == 0) ? 1 : 0; /* feathered kick */
			if (ri(d->style == 2 ? 4 : 7) == 0) m |= 2;              /* snare comping */
		}
		if ((s / 8) % 4 == 3 && s % 8 >= 4 && ri(2)) m |= 2;        /* fill */
		if (s % 64 == 0) m |= 16;                                     /* crash at phrase start */
		s_pat.drum[s] = m;
	}
	/* --- lead melody: motifs in AABA --- */
	int rhythmA[16], rhythmB[16];
	for (int i = 0; i < 16; i++) {
		rhythmA[i] = ri(100) < (int)(d->density * 100) ? 1 : 0;
		rhythmB[i] = ri(100) < (int)(d->density * 85) ? 1 : 0;
	}
	rhythmA[0] = 1; rhythmA[15] = 0; rhythmA[14] = 0; rhythmB[0] = 1; rhythmB[15] = 0;
	int contour[16];
	for (int i = 0; i < 16; i++) contour[i] = ri(5) - 2;
	int prev = 72;
	for (int bar = 0; bar < BARS; bar += 2) {
		int section = (bar / 4); /* 0 A, 1 A, 2 B, 3 A */
		int* rh = section == 2 ? rhythmB : rhythmA;
		for (int s = 0; s < 16; s++) {
			int step = bar * 8 + s;
			const Chord* c = &prog[bar + s / 8];
			if (!rh[s]) { s_pat.lead[step] = (int8_t)(s > 0 && s_pat.lead[step - 1] != 0 && ri(3) ? -1 : 0); continue; }
			int strong = (s % 2) == 0;
			int target = prev + contour[s] * 2 + (section == 2 ? 2 : 0);
			int note = strong ? chord_tone(c, key + 12, ri(4), 62, 86, target) : scale_tone(c, key + 12, prev, contour[s] >= 0 ? 1 : -1);
			if (section == 3 && bar == 14 && s >= 8) note = chord_tone(c, key + 12, 0, 62, 86, 72); /* cadence */
			s_pat.lead[step] = (int8_t)note;
			prev = note;
		}
	}
}

void music_select(SongId song) { s_req = song; }
float music_bpm(void) { return s_song >= 0 ? (float)s_songs[s_song].bpm : 120.0f; }
SongId music_current(void) { return (SongId)s_song; }

static void note_on(Voice* v, int midi, int wave, float amp, float att, float dec) {
	v->inc = mtof(midi) * WT / R;
	v->wave = wave; v->amp = amp; v->att = att; v->dec = dec;
	if (!v->on || wave == W_PIANO || wave == W_BASS) v->env = 0; /* legato for horns */
	v->on = 1; v->stage = 0;
	v->vib = 0;
}

static void start_song(int song) {
	s_song = song;
	memset(s_v, 0, sizeof(s_v));
	if (song < 0) return;
	compose(song);
	s_beatSamples = R * 60.0f / s_songs[song].bpm;
	s_step = -1; s_stepPos = 0; s_stepSamples = 0;
}

static void do_step(void) {
	const SongDef* d = &s_songs[s_song];
	s_step++;
	if (s_step >= s_pat.steps) {
		if (!d->loop) { s_song = SONG_NONE; return; }
		s_step = 0;
	}
	int off = s_step & 1;
	s_stepSamples = (int)(s_beatSamples * (off ? 1 - d->swing : d->swing));
	s_stepPos = 0;
	int bar = s_step / 8;
	/* lead */
	int8_t l = s_pat.lead[s_step];
	if (l > 0) note_on(&s_v[V_LEAD], l, d->lead, d->lead == W_PIANO ? 0.32f : 0.26f, d->lead == W_TRUMPET ? 0.004f : 0.002f, d->lead == W_PIANO ? 0.99985f : 0.99996f);
	else if (l == 0) s_v[V_LEAD].stage = 2;
	/* counter line (half notes) */
	if (s_step % 4 == 0) {
		int8_t c = s_pat.counter[s_step / 4];
		if (c > 0) note_on(&s_v[V_COUNTER], c, d->counterInst, 0.10f, 0.0008f, 0.99998f);
	}
	/* bass on quarters */
	if (!off) {
		int8_t b = s_pat.bass[s_step / 2];
		if (b > 0) note_on(&s_v[V_BASS], b, W_BASS, 0.42f, 0.05f, 0.99975f);
	}
	/* piano stab: 4 note voicing (3, 5, 7/6, 9) */
	if (s_pat.comp[s_step] && s_song != SONG_LOSE) {
		const Chord* c = (s_song == SONG_WIN) ? &s_progs[0][0] : &s_progs[d->prog][bar % BARS];
		int key = d->key;
		for (int k = 0; k < 4; k++) {
			int iv = k == 3 ? 14 : s_chordIv[c->q][k + 1 > 3 ? 3 : k + 1];
			int m = 55 + ((key + c->root + iv) % 12);
			note_on(&s_v[V_P0 + k], m, W_PIANO, 0.07f, 0.02f, 0.99965f);
		}
	}
	/* drums */
	uint8_t dm = s_pat.drum[s_step];
	if (dm & 1) { s_kickEnv = 1; s_kickPh = 0; }
	if (dm & 2) s_snEnv = 0.6f + (nz() * 0.5f + 0.5f) * 0.4f;
	if (dm & 4) s_rideEnv = off ? 0.5f : 0.8f;
	if (dm & 8) s_hatEnv = 0.6f;
	if (dm & 16) s_crashEnv = 1;
}

void music_render(int16_t* out, int n, float volume) {
	if (s_req != s_song && s_req != -2) {
		/* quick fade out, then switch */
		s_fade -= 0.08f;
		if (s_fade <= 0 || s_song < 0) { start_song(s_req); s_fade = 1; }
	}
	if (s_song < 0) { memset(out, 0, n * sizeof(int16_t)); return; }
	float vol = volume * 0.9f * clampf(s_fade, 0, 1);
	for (int i = 0; i < n; i++) {
		if (s_song < 0) { out[i] = 0; continue; }
		if (s_stepPos >= s_stepSamples) do_step();
		if (s_song < 0) { out[i] = 0; continue; }
		s_stepPos++;
		float mix = 0;
		for (int k = 0; k < V_NUM; k++) {
			Voice* v = &s_v[k];
			if (!v->on) continue;
			if (v->stage == 2) { v->env *= 0.997f; if (v->env < 0.001f) { v->on = 0; continue; } }
			else if (v->stage == 0) { v->env += v->att; if (v->env >= 1) { v->env = 1; v->stage = 1; } }
			else { v->env *= v->dec; if (v->env < 0.0005f) { v->on = 0; continue; } }
			float inc = v->inc;
			if (k == V_LEAD && v->wave != W_PIANO) { v->vib += 1.0f / R; inc *= 1 + sinf(v->vib * 33) * 0.006f * clampf(v->vib * 4, 0, 1); }
			v->ph += inc;
			if (v->ph >= WT) v->ph -= WT;
			int idx = (int)v->ph;
			float fr = v->ph - idx;
			float s = s_wt[v->wave][idx] * (1 - fr) + s_wt[v->wave][(idx + 1) & (WT - 1)] * fr;
			mix += s * v->amp * v->env;
		}
		/* drums */
		if (s_kickEnv > 0.001f) { s_kickPh += (50 + 90 * s_kickEnv) / R; mix += sinf(s_kickPh * TAU_F) * s_kickEnv * 0.45f; s_kickEnv *= 0.9988f; }
		float w = nz();
		if (s_snEnv > 0.001f) { s_lp1 += (w - s_lp1) * 0.5f; mix += s_lp1 * s_snEnv * 0.22f; s_snEnv *= 0.9975f; }
		float hp = w - s_lp2; s_lp2 += (w - s_lp2) * 0.6f;
		if (s_rideEnv > 0.001f) { mix += hp * s_rideEnv * 0.07f; s_rideEnv *= 0.99965f; }
		if (s_hatEnv > 0.001f) { mix += hp * s_hatEnv * 0.09f; s_hatEnv *= 0.997f; }
		if (s_crashEnv > 0.001f) { s_lp3 += (hp - s_lp3) * 0.7f; mix += s_lp3 * s_crashEnv * 0.10f; s_crashEnv *= 0.99985f; }
		/* soft clip */
		mix *= vol;
		mix = mix / (1 + fabsf(mix) * 0.6f);
		out[i] = (int16_t)(clampf(mix, -1, 1) * 30000);
	}
}
