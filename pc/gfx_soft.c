// Software-Rasterizer fuer Tests am PC: gleiche Mathe wie der 3DS-Shader
#include "../source/gfx.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define SW 400
#define SH 240
static float s_col[SH][SW][3];
static float s_z[SH][SW];
static M4 s_view, s_proj;
static V3 s_light;
static int s_blend;
static V3 s_up, s_sky = { 0.6f, 0.65f, 0.75f }, s_gnd = { 0.35f, 0.34f, 0.31f }, s_fogc;
static float s_fa = 0, s_fb = 0, s_fmax = 0;
void gfx_set_env(unsigned sky, unsigned gnd, unsigned fog, float st, float de, float mx) {
	s_sky = v3(colR(sky), colG(sky), colB(sky)); s_gnd = v3(colR(gnd), colG(gnd), colB(gnd)); s_fogc = v3(colR(fog), colG(fog), colB(fog));
	s_fa = -de; s_fb = -st * de; s_fmax = mx;
}

void gfx_upload(Mesh* m) { (void)m; }
void gfx_release(Mesh* m) { (void)m; }

void soft_clear(unsigned rgb) {
	for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) {
		s_col[y][x][0] = colR(rgb); s_col[y][x][1] = colG(rgb); s_col[y][x][2] = colB(rgb); s_z[y][x] = 1e9f;
	}
}

void gfx_begin3d(const M4* view, float fovy, V3 light) {
	s_view = *view;
	float f = 1.0f / tanf(fovy * PI / 360.0f), a = (float)SW / SH, n = 0.5f, fa = 300.0f;
	M4 p = { { f / a, 0, 0, 0, 0, f, 0, 0, 0, 0, (fa + n) / (n - fa), 2 * fa * n / (n - fa), 0, 0, -1, 0 } };
	s_proj = p;
	s_light = v3norm(m4dir(view, light));
	s_up = v3norm(m4dir(view, v3(0, 1, 0)));
	gfx_set_env(0x9AA6BF, 0x5A5650, 0, 1000, 0, 0);
}
void gfx_blend(int on) { s_blend = on; }

typedef struct { float x, y, z, r, g, b, a; } SV;

static void raster(SV* v0, SV* v1, SV* v2) {
	float minx = fminf(v0->x, fminf(v1->x, v2->x)), maxx = fmaxf(v0->x, fmaxf(v1->x, v2->x));
	float miny = fminf(v0->y, fminf(v1->y, v2->y)), maxy = fmaxf(v0->y, fmaxf(v1->y, v2->y));
	int x0 = (int)fmaxf(0, floorf(minx)), x1 = (int)fminf(SW - 1, ceilf(maxx));
	int y0 = (int)fmaxf(0, floorf(miny)), y1 = (int)fminf(SH - 1, ceilf(maxy));
	float area = (v1->x - v0->x) * (v2->y - v0->y) - (v1->y - v0->y) * (v2->x - v0->x);
	if (fabsf(area) < 1e-6f) return;
	for (int y = y0; y <= y1; y++)
		for (int x = x0; x <= x1; x++) {
			float px = x + 0.5f, py = y + 0.5f;
			float w0 = ((v1->x - px) * (v2->y - py) - (v1->y - py) * (v2->x - px)) / area;
			float w1 = ((v2->x - px) * (v0->y - py) - (v2->y - py) * (v0->x - px)) / area;
			float w2 = 1 - w0 - w1;
			if (w0 < 0 || w1 < 0 || w2 < 0) continue;
			float z = w0 * v0->z + w1 * v1->z + w2 * v2->z;
			if (z >= s_z[y][x]) continue;
			float r = w0 * v0->r + w1 * v1->r + w2 * v2->r;
			float g = w0 * v0->g + w1 * v1->g + w2 * v2->g;
			float b = w0 * v0->b + w1 * v1->b + w2 * v2->b;
			float a = w0 * v0->a + w1 * v1->a + w2 * v2->a;
			if (s_blend) {
				s_col[y][x][0] = s_col[y][x][0] * (1 - a) + r * a;
				s_col[y][x][1] = s_col[y][x][1] * (1 - a) + g * a;
				s_col[y][x][2] = s_col[y][x][2] * (1 - a) + b * a;
			} else {
				s_col[y][x][0] = r; s_col[y][x][1] = g; s_col[y][x][2] = b; s_z[y][x] = z;
			}
		}
}

void gfx_draw(const Mesh* m, const M4* model, unsigned tint, float alpha, int lit) {
	M4 mv = model ? m4mul(&s_view, model) : s_view;
	float tr = colR(tint), tg = colG(tint), tb = colB(tint);
	for (int i = 0; i + 2 < m->n; i += 3) {
		SV sv[3]; int ok = 1;
		for (int k = 0; k < 3; k++) {
			const Vtx* v = &m->v[i + k];
			V3 p = m4point(&mv, v3(v->x, v->y, v->z));
			if (p.z > -0.5f) { ok = 0; break; }
			float cx = s_proj.m[0] * p.x, cy = s_proj.m[5] * p.y, cw = -p.z;
			float cz = s_proj.m[10] * p.z + s_proj.m[11];
			sv[k].x = (cx / cw * 0.5f + 0.5f) * SW;
			sv[k].y = (1 - (cy / cw * 0.5f + 0.5f)) * SH;
			sv[k].z = cz / cw;
			V3 L = v3(1, 1, 1);
			float fmax = lit == GFX_LIT ? s_fmax : (lit == GFX_NOFOG ? 0 : s_fmax * 0.8f);
			if (lit == GFX_LIT) {
				V3 n = v3norm(m4dir(&mv, v3(v->nx, v->ny, v->nz)));
				float t = v3dot(n, s_up) * 0.5f + 0.5f, d = 0.55f * fmaxf(0, v3dot(n, s_light));
				L = v3(fminf(1, s_gnd.x + (s_sky.x - s_gnd.x) * t + d), fminf(1, s_gnd.y + (s_sky.y - s_gnd.y) * t + d), fminf(1, s_gnd.z + (s_sky.z - s_gnd.z) * t + d));
			}
			float f = clampf(s_fa * p.z + s_fb, 0, fmax);
			float r = v->r * tr * L.x, gg = v->g * tg * L.y, bb = v->b * tb * L.z;
			sv[k].r = r + (s_fogc.x - r) * f; sv[k].g = gg + (s_fogc.y - gg) * f; sv[k].b = bb + (s_fogc.z - bb) * f; sv[k].a = v->a * alpha;
		}
		if (ok) raster(&sv[0], &sv[1], &sv[2]);
	}
}

void soft_save(const char* path) {
	FILE* f = fopen(path, "wb");
	fprintf(f, "P6 %d %d 255\n", SW, SH);
	for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++)
		for (int c = 0; c < 3; c++) { int v = (int)(s_col[y][x][c] * 255); fputc(v < 0 ? 0 : v > 255 ? 255 : v, f); }
	fclose(f);
}
