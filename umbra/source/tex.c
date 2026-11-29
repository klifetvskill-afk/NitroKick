#include "tex.h"
#include "mesh.h"
#include <math.h>

static unsigned* s_img;
static int s_ox, s_oy, s_stride = TEX_SIZE, s_extra = 0;

static float hsh(int x, int y, int s) {
	unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)s * 2246822519u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
}
static int pmod(int a, int p) { a %= p; return a < 0 ? a + p : a; }
// kachelbares Value-Noise mit Periode p (Zellen pro Kachel)
static float vn(float x, float y, int p, int s) {
	int xi = (int)floorf(x), yi = (int)floorf(y);
	float fx = x - xi, fy = y - yi;
	fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
	float a = hsh(pmod(xi, p), pmod(yi, p), s), b = hsh(pmod(xi + 1, p), pmod(yi, p), s);
	float c = hsh(pmod(xi, p), pmod(yi + 1, p), s), d = hsh(pmod(xi + 1, p), pmod(yi + 1, p), s);
	return lerpf(lerpf(a, b, fx), lerpf(c, d, fx), fy);
}
// fbm ueber Pixelkoordinaten (0..64), Grundfrequenz f Zellen pro Kachel
static float fbm(float px, float py, int f, int oct, int s) {
	float v = 0, amp = 0.5f, tot = 0;
	for (int o = 0; o < oct; o++) {
		v += vn(px / 64.0f * f, py / 64.0f * f, f, s + o * 31) * amp;
		tot += amp; amp *= 0.5f; f *= 2;
	}
	return v / tot;
}
static void put(int x, int y, float r, float g, float b, float a) {
	int R = (int)(clampf(r, 0, 1) * 255), G = (int)(clampf(g, 0, 1) * 255), B = (int)(clampf(b, 0, 1) * 255), A = (int)(clampf(a, 0, 1) * 255);
	s_img[(s_oy + y) * s_stride + s_ox + x] = ((unsigned)R << 24) | (G << 16) | (B << 8) | A;
}
static void putc3(int x, int y, unsigned c, float k) { put(x, y, colR(c) * k, colG(c) * k, colB(c) * k, 1); }

// Mauerwerk: liefert Fugenfaktor (0 = Fuge) und Stein-ID
static float bricks(int x, int y, int bw, int bh, int* id) {
	int row = y / bh;
	int off = (row & 1) ? bw / 2 : 0;
	int col = ((x + off) % 64) / bw;
	*id = row * 16 + col;
	int lx = (x + off) % bw, ly = y % bh;
	float ex = fminf(lx, bw - 1 - lx), ey = fminf(ly, bh - 1 - ly);
	float e = fminf(ex, ey);
	return clampf(e / 1.6f, 0, 1);
}

static void gen_tile(int t) {
	for (int y = 0; y < 64; y++)
		for (int x = 0; x < 64; x++) {
			float n = fbm(x, y, 4, 4, t * 7 + 1), n2 = fbm(x, y, 16, 2, t * 7 + 3);
			int id;
			switch (t) {
			case TX_BRICK: {
				float e = bricks(x, y, 32, 16, &id);
				float k = 0.55f + 0.25f * hsh(id, 3, 9) + 0.25f * n + 0.12f * n2;
				k *= 0.45f + 0.55f * e;
				put(x, y, k * 0.80f, k * 0.78f, k * 0.74f, 1);
			} break;
			case TX_FLAG: {
				// grosse, leicht versetzte Platten
				float e = bricks(x, y, 32, 32, &id);
				float k = 0.5f + 0.2f * hsh(id, 5, 2) + 0.3f * n + 0.15f * n2;
				float crack = fabsf(fbm(x, y, 3, 3, 77) - 0.5f) < 0.012f ? 0.6f : 1;
				k *= (0.4f + 0.6f * e) * crack;
				put(x, y, k * 0.72f, k * 0.70f, k * 0.66f, 1);
			} break;
			case TX_GRASS: {
				float bl = fbm(x * 0.5f, y * 3.0f, 16, 2, 41);
				float k = 0.55f + 0.35f * n + 0.25f * bl;
				float dry = fbm(x, y, 2, 2, 99);
				put(x, y, k * (0.30f + 0.25f * dry), k * (0.52f + 0.08f * dry), k * 0.22f, 1);
			} break;
			case TX_DIRT: {
				float k = 0.55f + 0.35f * n + 0.15f * n2;
				float peb = hsh(x / 3, y / 3, 12) > 0.93f ? 1.25f : 1;
				put(x, y, k * 0.50f * peb, k * 0.38f * peb, k * 0.26f * peb, 1);
			} break;
			case TX_WOOD: {
				int plank = x / 16; int lx = x % 16;
				float grain = fbm(x * 4.0f, y * 0.25f, 8, 3, 50 + plank);
				float k = 0.55f + 0.3f * grain + 0.1f * hsh(plank, 1, 4);
				if (lx == 0 || lx == 15) k *= 0.45f;
				if ((y + plank * 21) % 64 == 0) k *= 0.5f;
				put(x, y, k * 0.55f, k * 0.38f, k * 0.24f, 1);
			} break;
			case TX_ROCK: {
				float strata = fbm(x * 0.5f, y * 2.0f, 4, 4, 61);
				float k = 0.45f + 0.35f * strata + 0.2f * n2;
				float crack = fabsf(fbm(x, y, 4, 3, 88) - 0.5f) < 0.02f ? 0.55f : 1;
				k *= crack;
				put(x, y, k * 0.62f, k * 0.58f, k * 0.54f, 1);
			} break;
			case TX_MOSS: {
				float e = bricks(x, y, 32, 16, &id);
				float k = 0.5f + 0.25f * hsh(id, 3, 9) + 0.2f * n;
				k *= 0.45f + 0.55f * e;
				float moss = smooth01((fbm(x, y, 4, 4, 13) - 0.45f) * 5 + (1 - e) * 0.6f);
				float r = k * 0.62f, g = k * 0.64f, b = k * 0.58f;
				r = lerpf(r, 0.20f * (0.6f + n2), moss); g = lerpf(g, 0.38f * (0.6f + n2), moss); b = lerpf(b, 0.14f, moss);
				put(x, y, r, g, b, 1);
			} break;
			case TX_CRYSTAL: {
				// Facetten ueber Voronoi
				float best = 1e9f, second = 1e9f; int bid = 0;
				for (int k = 0; k < 9; k++) {
					float cx = (k % 3) * 22 + 11 + (hsh(k, 1, 3) - 0.5f) * 16, cy = (k / 3) * 22 + 11 + (hsh(k, 2, 3) - 0.5f) * 16;
					for (int ox = -64; ox <= 64; ox += 64) for (int oy = -64; oy <= 64; oy += 64) {
						float d = hypotf(x - cx - ox, y - cy - oy);
						if (d < best) { second = best; best = d; bid = k; } else if (d < second) second = d;
					}
				}
				float edge = clampf((second - best) / 3.0f, 0, 1);
				float k = 0.55f + 0.35f * hsh(bid, 7, 7) + 0.1f * n2;
				put(x, y, k * 0.45f + (1 - edge) * 0.5f, k * 0.70f + (1 - edge) * 0.3f, k * 1.0f, 1);
			} break;
			case TX_LAVA: {
				float f = fbm(x, y, 4, 4, 21);
				float crust = smooth01((f - 0.55f) * 8);
				float r = 1.0f, g = 0.35f + 0.5f * (1 - f), b = 0.05f;
				r = lerpf(r, 0.18f, crust); g = lerpf(g, 0.08f, crust); b = lerpf(b, 0.06f, crust);
				put(x, y, r, g, b, 1);
			} break;
			case TX_WATER: {
				float w = fbm(x + 2 * sinf(y * 0.2f), y, 4, 3, 33);
				float k = 0.6f + 0.5f * w;
				float caust = s_extra ? powf(1 - fabsf(fbm(x, y, 4, 3, 71) - 0.5f) * 2, 12) : 0;
				put(x, y, 0.10f * k + caust * 0.55f, 0.25f * k + caust * 0.6f, 0.32f * k + caust * 0.6f, 1);
			} break;
			case TX_OBSID: {
				float e = bricks(x, y, 32, 32, &id);
				float k = 0.22f + 0.1f * hsh(id, 3, 4) + 0.12f * n;
				k *= 0.5f + 0.5f * e;
				float vd = fabsf(fbm(x, y, 4, 3, 66) - 0.5f);
				float vein = vd < 0.012f ? 0.55f : (vd < 0.022f ? 0.18f : 0);
				put(x, y, k * 0.85f + vein * 0.5f, k * 0.75f + vein * 0.12f, k * 1.0f + vein * 0.8f, 1);
			} break;
			case TX_ASH: {
				float k = 0.25f + 0.3f * n + 0.15f * n2;
				float ember = hsh(x / 2, y / 2, 44) > 0.985f ? 1 : 0;
				put(x, y, k * 0.85f + ember * 0.8f, k * 0.78f + ember * 0.3f, k * 0.74f, 1);
			} break;
			case TX_BARK: {
				float g = fbm(x * 3.0f, y * 0.3f, 8, 3, 15);
				float k = 0.4f + 0.45f * g;
				if (g < 0.35f) k *= 0.6f;
				put(x, y, k * 0.42f, k * 0.32f, k * 0.24f, 1);
			} break;
			case TX_LEAVES: {
				// Blaetterbuschel mit Alpha-Ausschnitt
				float l = fbm(x, y, 8, 3, 91);
				float a = l > 0.45f ? 1 : 0;
				if (x < 1 || x > 62 || y < 1 || y > 62) a = 0;
				float k = 0.55f + 0.6f * n2;
				put(x, y, k * 0.28f, k * 0.45f, k * 0.20f, a);
			} break;
			case TX_METAL: {
				float k = 0.38f + 0.18f * n + 0.08f * n2;
				int lx = x % 32, ly = y % 32;
				if (lx == 0 || ly == 0) k *= 0.5f;
				if ((lx == 4 || lx == 27) && (ly == 4 || ly == 27)) k = 0.8f;
				put(x, y, k * 0.86f, k * 0.86f, k * 0.92f, 1);
			} break;
			default: put(x, y, 1, 1, 1, 1); break;
			}
		}
}

void tex_generate_extra(int which, unsigned* rgba64) {
	s_img = rgba64; s_stride = 64; s_ox = s_oy = 0; s_extra = 1;
	gen_tile(which == 1 ? TX_LAVA : TX_WATER);
	s_stride = TEX_SIZE; s_extra = 0;
}

void tex_generate(unsigned* rgba) {
	s_img = rgba; s_stride = TEX_SIZE;
	for (int t = 0; t < TX_COUNT; t++) {
		s_ox = (t & 3) * 64; s_oy = (t >> 2) * 64;
		gen_tile(t);
	}
	(void)putc3;
}
