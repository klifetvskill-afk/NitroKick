/* sfx.c - procedurally synthesised sound effects (rendered once at start-up) */
#include "audio.h"
#include "util.h"

#define R AUDIO_RATE
static uint32_t s_seed = 777;
static float noise(void) { s_seed = s_seed * 1103515245u + 12345u; return ((s_seed >> 16) & 0x7FFF) / 16384.0f - 1.0f; }
static float sq(float ph) { return fmodf(ph, 1.0f) < 0.5f ? 1.0f : -1.0f; }
static float saw(float ph) { return fmodf(ph, 1.0f) * 2 - 1; }

static const float s_len[SFX_COUNT] = {
	0.07f, 0.09f, 0.12f, 0.35f, 0.32f, 0.05f, 0.12f, 0.16f, 0.08f,
	0.20f, 0.45f, 0.40f, 1.20f, 0.40f, 1.00f, 1.30f, 0.80f, 0.45f,
	0.10f, 0.30f, 0.04f, 0.10f, 0.10f, 1.60f, 0.06f, 0.20f,
	0.90f, 0.08f, 0.70f, 0.25f, 0.60f
};

void sfx_generate(SfxId id, int16_t** outBuf, int* outLen) {
	int n = (int)(R * s_len[id]);
	int16_t* b = (int16_t*)malloc(n * sizeof(int16_t));
	float ph = 0, ph2 = 0, lp = 0, hp = 0, prev = 0;
	for (int i = 0; i < n; i++) {
		float t = (float)i / R, k = (float)i / n, e = 1 - k, v = 0;
		switch (id) {
		case SFX_SHOT: { ph += (900 - 600 * k) / R; lp += (noise() - lp) * 0.5f; v = (sq(ph) * 0.3f + lp * 0.4f) * e * e; } break;
		case SFX_SPREAD: { lp += (noise() - lp) * 0.35f; ph += (500 - 300 * k) / R; v = (lp * 0.7f + sq(ph) * 0.2f) * e * e; } break;
		case SFX_NIB: { ph += (300 + 900 * k) / R; v = sinf(ph * TAU_F) * 0.4f * e; } break;
		case SFX_CHARGE: { ph += (200 + 1200 * k * k) / R; v = sq(ph) * 0.25f * (k < 0.9f ? 1 : (1 - k) * 10); } break;
		case SFX_BIGSHOT: { ph += (220 - 160 * k) / R; lp += (noise() - lp) * 0.2f; v = (sinf(ph * TAU_F) * 0.7f + lp * 0.6f) * e; } break;
		case SFX_HIT: { lp += (noise() - lp) * 0.6f; v = lp * 0.5f * e; } break;
		case SFX_JUMP: { ph += (250 + 500 * k) / R; v = sq(ph) * 0.25f * e; } break;
		case SFX_DJUMP: { ph += (400 + 700 * k) / R; ph2 += (600 + 900 * k) / R; v = (sq(ph) + sinf(ph2 * TAU_F)) * 0.18f * e; } break;
		case SFX_LAND: { lp += (noise() - lp) * 0.12f; v = lp * 0.8f * e * e; } break;
		case SFX_DASH: { lp += (noise() - lp) * (0.05f + 0.5f * k); hp = lp - prev; prev = lp; v = (lp + hp * 2) * sinf(k * PI_F) * 0.9f; } break;
		case SFX_PARRY: { ph += 1320.0f / R; ph2 += 1980.0f / R; v = (sinf(ph * TAU_F) + sinf(ph2 * TAU_F) * 0.6f) * 0.35f * e * e + (k < 0.05f ? noise() * 0.5f : 0); } break;
		case SFX_HURT: { ph += (400 - 300 * k) / R; v = saw(ph) * 0.4f * e + noise() * 0.2f * e * e; } break;
		case SFX_DEATH: { ph += (600 * (1 - k) + 80) / R; v = sinf(ph * TAU_F + sinf(t * 40) * 2) * 0.4f * e; } break; /* slide whistle down */
		case SFX_EX: { ph += (150 + 50 * sinf(t * 60)) / R; lp += (noise() - lp) * 0.3f; v = (saw(ph) * 0.4f + lp * 0.5f) * e; } break;
		case SFX_SUPER: { ph += (80 + 300 * k) / R; lp += (noise() - lp) * 0.25f; v = (saw(ph) * 0.4f + lp * 0.7f) * (k < 0.1f ? k * 10 : e); } break;
		case SFX_INTRO: { /* brass fanfare: C E G C */
			static const float notes[4] = { 523, 659, 784, 1047 };
			int idx = (int)(k * 5); if (idx > 3) idx = 3;
			ph += notes[idx] / R; ph2 += notes[idx] * 1.005f / R;
			float env = fmodf(k * 5, 1.0f); env = env < 0.1f ? env * 10 : 1 - env * 0.3f;
			v = (saw(ph) + saw(ph2)) * 0.2f * env * (k > 0.8f ? (1 - k) * 5 : 1);
		} break;
		case SFX_PHASE: { ph += (100 + 40 * sinf(t * 25)) / R; lp += (noise() - lp) * 0.1f; v = (saw(ph) * 0.5f + lp) * e; } break;
		case SFX_EXPLODE: { lp += (noise() - lp) * (0.3f * e + 0.02f); ph += (90 - 60 * k) / R; v = (lp * 1.2f + sinf(ph * TAU_F) * 0.6f) * e; } break;
		case SFX_POP: { ph += (800 - 600 * k) / R; v = sinf(ph * TAU_F) * 0.5f * e * e * e; } break;
		case SFX_COIN: { ph += (k < 0.3f ? 988.0f : 1319.0f) / R; v = sq(ph) * 0.2f * e; } break;
		case SFX_UI_MOVE: { ph += 700.0f / R; v = sinf(ph * TAU_F) * 0.3f * e; } break;
		case SFX_UI_OK: { ph += (k < 0.4f ? 660.0f : 990.0f) / R; v = sq(ph) * 0.2f * e; } break;
		case SFX_UI_BACK: { ph += (k < 0.4f ? 500.0f : 330.0f) / R; v = sq(ph) * 0.2f * e; } break;
		case SFX_KNOCKOUT: { /* big band "ta-daa" */
			float f = k < 0.25f ? 392 : 523;
			ph += f / R; ph2 += f * 1.26f / R;
			lp += (noise() - lp) * 0.2f;
			v = (saw(ph) + saw(ph2) * 0.7f) * 0.22f * (k < 0.25f ? 1 : e * 1.3f) + (k < 0.05f ? lp : 0);
		} break;
		case SFX_TICK: { lp += (noise() - lp) * 0.8f; v = lp * 0.6f * e * e * e; } break;
		case SFX_WHOOSH: { lp += (noise() - lp) * (0.02f + 0.2f * sinf(k * PI_F)); v = lp * 2.0f * sinf(k * PI_F); } break;
		case SFX_BELL: { ph += 880.0f / R; ph2 += 2213.0f / R; v = (sinf(ph * TAU_F) + sinf(ph2 * TAU_F) * 0.4f) * 0.35f * expf(-k * 5); } break;
		case SFX_SWITCH: { ph += 1200.0f / R; v = sq(ph) * 0.15f * (k < 0.5f ? 1 : 0); } break;
		case SFX_ROAR: { ph += (110 + 20 * sinf(t * 30)) / R; lp += (noise() - lp) * 0.15f; v = (saw(ph) * 0.5f + lp * 0.6f) * sinf(k * PI_F); } break;
		case SFX_SPRING: { ph += (300 + 200 * sinf(t * 70)) / R; v = sinf(ph * TAU_F) * 0.4f * e; } break;
		case SFX_MAGIC: { ph += (800 + 600 * sinf(t * 18)) / R; ph2 += 1500.0f / R; v = (sinf(ph * TAU_F) * 0.3f + sinf(ph2 * TAU_F) * 0.1f) * e; } break;
		default: break;
		}
		v = clampf(v, -1, 1);
		b[i] = (int16_t)(v * 24000);
	}
	*outBuf = b; *outLen = n;
}
