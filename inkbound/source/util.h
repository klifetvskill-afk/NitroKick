/*
 * util.h - small math / random helpers shared by every module.
 * Platform independent (no libctru), so the game logic also builds on a PC
 * for automated tests and screenshots.
 */
#ifndef INK_UTIL_H
#define INK_UTIL_H

#include <stdint.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#define PI_F 3.14159265f
#define TAU_F 6.28318531f

/* Colour format identical to citro2d's C2D_Color32: 0xAABBGGRR */
#define RGBA(r, g, b, a) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | ((uint32_t)(a) << 24))
#define RGB(r, g, b) RGBA(r, g, b, 255)
#define HEXC(h) RGB(((h) >> 16) & 255, ((h) >> 8) & 255, (h) & 255)

static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static inline float signf(float v) { return v < 0 ? -1.0f : (v > 0 ? 1.0f : 0.0f); }
static inline float approachf(float v, float target, float step) {
	if (v < target) { v += step; if (v > target) v = target; }
	else if (v > target) { v -= step; if (v < target) v = target; }
	return v;
}
static inline float smoothf(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
static inline float dist2f(float ax, float ay, float bx, float by) { float dx = ax - bx, dy = ay - by; return dx * dx + dy * dy; }

/* Colour helpers */
static inline uint32_t col_alpha(uint32_t c, float a) {
	int ia = (int)(((c >> 24) & 255) * clampf(a, 0, 1));
	return (c & 0x00FFFFFFu) | ((uint32_t)ia << 24);
}
static inline uint32_t col_mix(uint32_t a, uint32_t b, float t) {
	t = clampf(t, 0, 1);
	int r = (int)lerpf((float)(a & 255), (float)(b & 255), t);
	int g = (int)lerpf((float)((a >> 8) & 255), (float)((b >> 8) & 255), t);
	int bl = (int)lerpf((float)((a >> 16) & 255), (float)((b >> 16) & 255), t);
	int al = (int)lerpf((float)((a >> 24) & 255), (float)((b >> 24) & 255), t);
	return RGBA(r, g, bl, al);
}

/* Deterministic integer hash -> used for "boiling" line jitter and grain */
static inline uint32_t hash32(uint32_t x) {
	x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
	return x;
}
static inline float hashf(uint32_t x) { return (hash32(x) & 0xFFFF) / 65535.0f; } /* 0..1 */

/* Game RNG (xorshift) - gameplay randomness, seeded per fight */
extern uint32_t g_rng;
static inline uint32_t rng_u32(void) { uint32_t x = g_rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; g_rng = x ? x : 0x1234567u; return g_rng; }
static inline float frand(void) { return (rng_u32() & 0xFFFFFF) / 16777215.0f; }
static inline float frange(float a, float b) { return a + (b - a) * frand(); }
static inline int irand(int n) { return n > 0 ? (int)(rng_u32() % (uint32_t)n) : 0; }

#endif
