// Software-Rasterizer fuer Tests am PC: gleiche Mathe wie der 3DS-Shader (Licht, Nebel in Alpha, Texturatlas)
#include "../source/gfx.h"
#include "../source/tex.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define SW 400
#define SH 240
static float s_col[SH][SW][3];
static float s_z[SH][SW];
static M4 s_view;
static V3 s_light;
static int s_mode;
static float s_fogInv, s_fogStart, s_fogOn; static unsigned s_fogCol;
static float s_amb = 0.45f, s_dif = 0.6f, s_f, s_aspect = (float)SW / SH;
static const float NEAR = 0.25f;
static unsigned s_tex[TEX_SIZE * TEX_SIZE];
static unsigned s_ext[3][64 * 64];
static int s_curTex;
static float s_uvOff[2], s_hemi = 0.12f, s_rim = 0.25f;
static V3 s_upV;

void gfx_tex_init(const unsigned* rgba) { memcpy(s_tex, rgba, sizeof(s_tex)); }
void gfx_tex_extra(int id, const unsigned* rgba) { memcpy(s_ext[id], rgba, sizeof(s_ext[id])); }
void gfx_uv_offset(float u, float v) { s_uvOff[0] = u; s_uvOff[1] = v; }
void gfx_upload(Mesh* m) { (void)m; }
void gfx_release(Mesh* m) { (void)m; }
void gfx_light(float a, float d) { s_amb = a; s_dif = d; s_hemi = 0.12f; s_rim = 0.25f; }
void gfx_light_ex(float a, float d, float h, float r) { s_amb = a; s_dif = d; s_hemi = h; s_rim = r; }

void soft_clear(unsigned rgb) {
	for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) {
		s_col[y][x][0] = colR(rgb); s_col[y][x][1] = colG(rgb); s_col[y][x][2] = colB(rgb); s_z[y][x] = 1e9f;
	}
}
void gfx_begin3d(const M4* view, float fovy, V3 light) {
	s_view = *view;
	s_f = 1.0f / tanf(fovy * PI / 360.0f);
	s_light = v3norm(m4dir(view, light));
	s_upV = v3norm(m4dir(view, v3(0, 1, 0)));
	s_fogOn = 0; s_mode = GM_OPAQUE;
}
void gfx_fog(unsigned c, float st, float en) { s_fogCol = c; s_fogStart = st; s_fogOn = en > st; s_fogInv = en > st ? 1 / (en - st) : 0; }
void gfx_mode(int m) { s_mode = m; }
int gfx_get_mode(void) { return s_mode; }

typedef struct { float x, y, z, r, g, b, a, u, v; } CV; // Ansicht: x,y,z (z negativ)
typedef struct { float sx, sy, iw, z, r, g, b, a, u, v; } SV;

static void sample(float u, float v, float* o) {
	if (s_curTex) {
		u += s_uvOff[0]; v += s_uvOff[1];
		int x = (int)floorf((u - floorf(u)) * 64) & 63, y = (int)floorf((v - floorf(v)) * 64) & 63;
		unsigned p = s_ext[s_curTex][y * 64 + x];
		o[0] = (p >> 24) / 255.0f; o[1] = ((p >> 16) & 255) / 255.0f; o[2] = ((p >> 8) & 255) / 255.0f; o[3] = (p & 255) / 255.0f;
		return;
	}
	int x = (int)(u * TEX_SIZE), y = (int)(v * TEX_SIZE);
	x = x < 0 ? 0 : (x >= TEX_SIZE ? TEX_SIZE - 1 : x);
	y = y < 0 ? 0 : (y >= TEX_SIZE ? TEX_SIZE - 1 : y);
	unsigned p = s_tex[y * TEX_SIZE + x];
	o[0] = (p >> 24) / 255.0f; o[1] = ((p >> 16) & 255) / 255.0f; o[2] = ((p >> 8) & 255) / 255.0f; o[3] = (p & 255) / 255.0f;
}

static void raster(SV* a, SV* b, SV* c) {
	float minx = fminf(a->sx, fminf(b->sx, c->sx)), maxx = fmaxf(a->sx, fmaxf(b->sx, c->sx));
	float miny = fminf(a->sy, fminf(b->sy, c->sy)), maxy = fmaxf(a->sy, fmaxf(b->sy, c->sy));
	int x0 = (int)fmaxf(0, floorf(minx)), x1 = (int)fminf(SW - 1, ceilf(maxx));
	int y0 = (int)fmaxf(0, floorf(miny)), y1 = (int)fminf(SH - 1, ceilf(maxy));
	float area = (b->sx - a->sx) * (c->sy - a->sy) - (b->sy - a->sy) * (c->sx - a->sx);
	if (fabsf(area) < 1e-8f) return;
	float fr = colR(s_fogCol), fg = colG(s_fogCol), fb = colB(s_fogCol);
	for (int y = y0; y <= y1; y++)
		for (int x = x0; x <= x1; x++) {
			float px = x + 0.5f, py = y + 0.5f;
			float w0 = ((b->sx - px) * (c->sy - py) - (b->sy - py) * (c->sx - px)) / area;
			float w1 = ((c->sx - px) * (a->sy - py) - (c->sy - py) * (a->sx - px)) / area;
			float w2 = 1 - w0 - w1;
			if (w0 < 0 || w1 < 0 || w2 < 0) continue;
			float z = w0 * a->z + w1 * b->z + w2 * c->z;
			if (z >= s_z[y][x]) continue;
			float iw = w0 * a->iw + w1 * b->iw + w2 * c->iw;
			float k0 = w0 * a->iw / iw, k1 = w1 * b->iw / iw, k2 = w2 * c->iw / iw;
			float r = k0 * a->r + k1 * b->r + k2 * c->r, g = k0 * a->g + k1 * b->g + k2 * c->g, bl = k0 * a->b + k1 * b->b + k2 * c->b;
			float al = k0 * a->a + k1 * b->a + k2 * c->a;
			float t[4]; sample(k0 * a->u + k1 * b->u + k2 * c->u, k0 * a->v + k1 * b->v + k2 * c->v, t);
			r = fminf(1, r) * t[0]; g = fminf(1, g) * t[1]; bl = fminf(1, bl) * t[2];
			float* d = s_col[y][x];
			if (s_mode == GM_OPAQUE) {
				if (t[3] < 0.5f) continue;
				al = clampf(al, 0, 1);
				d[0] = r * al + fr * (1 - al); d[1] = g * al + fg * (1 - al); d[2] = bl * al + fb * (1 - al);
				s_z[y][x] = z;
			} else {
				float sa = clampf(al * t[3], 0, 1);
				if (s_mode == GM_ADD) { d[0] = fminf(1, d[0] + r * sa); d[1] = fminf(1, d[1] + g * sa); d[2] = fminf(1, d[2] + bl * sa); }
				else { d[0] = d[0] * (1 - sa) + r * sa; d[1] = d[1] * (1 - sa) + g * sa; d[2] = d[2] * (1 - sa) + bl * sa; }
			}
		}
}

static CV lerpCV(const CV* a, const CV* b, float t) {
	CV o;
	o.x = lerpf(a->x, b->x, t); o.y = lerpf(a->y, b->y, t); o.z = lerpf(a->z, b->z, t);
	o.r = lerpf(a->r, b->r, t); o.g = lerpf(a->g, b->g, t); o.b = lerpf(a->b, b->b, t); o.a = lerpf(a->a, b->a, t);
	o.u = lerpf(a->u, b->u, t); o.v = lerpf(a->v, b->v, t);
	return o;
}
static SV proj(const CV* c) {
	SV s;
	float w = -c->z;
	s.iw = 1 / w;
	s.sx = (s_f / s_aspect * c->x / w * 0.5f + 0.5f) * SW;
	s.sy = (1 - (s_f * c->y / w * 0.5f + 0.5f)) * SH;
	s.z = w;
	s.r = c->r; s.g = c->g; s.b = c->b; s.a = c->a; s.u = c->u; s.v = c->v;
	return s;
}

static void drawTri(CV* in) {
	// an der Nah-Ebene abschneiden
	CV poly[4]; int n = 0;
	for (int i = 0; i < 3; i++) {
		CV* a = &in[i]; CV* b = &in[(i + 1) % 3];
		int ina = a->z <= -NEAR, inb = b->z <= -NEAR;
		if (ina) poly[n++] = *a;
		if (ina != inb) { float t = (-NEAR - a->z) / (b->z - a->z); poly[n++] = lerpCV(a, b, t); }
	}
	if (n < 3) return;
	SV s[4];
	for (int i = 0; i < n; i++) s[i] = proj(&poly[i]);
	raster(&s[0], &s[1], &s[2]);
	if (n == 4) raster(&s[0], &s[2], &s[3]);
}

long g_softVerts, g_softDraws;
static void drawVerts(const Vtx* v, int nv, const M4* model, unsigned tint, float alpha, int lit) {
	g_softVerts += nv; g_softDraws++;
	M4 mv = model ? m4mul(&s_view, model) : s_view;
	float tr = colR(tint), tg = colG(tint), tb = colB(tint);
	for (int i = 0; i + 2 < nv; i += 3) {
		CV c[3];
		for (int k = 0; k < 3; k++) {
			const Vtx* q = &v[i + k];
			V3 p = m4point(&mv, v3(q->x, q->y, q->z));
			float l = 1;
			if (lit) {
				V3 n = v3norm(m4dir(&mv, v3(q->nx, q->ny, q->nz)));
				float rim = 1 - fabsf(n.z);
				l = clampf(s_amb + s_dif * fmaxf(0, v3dot(n, s_light)) + s_hemi * v3dot(n, s_upV) + s_rim * rim * rim, 0, 1);
			}
			float f = s_fogOn ? clampf((-p.z - s_fogStart) * s_fogInv, 0, 1) : 0;
			c[k].x = p.x; c[k].y = p.y; c[k].z = p.z;
			c[k].r = q->r * tr * l; c[k].g = q->g * tg * l; c[k].b = q->b * tb * l;
			c[k].a = q->a * alpha * (1 - f);
			c[k].u = q->u; c[k].v = q->v;
		}
		drawTri(c);
	}
}

void gfx_draw(const Mesh* m, const M4* model, unsigned tint, float alpha, int lit) { s_curTex = m->tex; drawVerts(m->v, m->n, model, tint, alpha, lit); s_curTex = 0; }
void gfx_draw_verts(const Vtx* v, int n, unsigned tint, float alpha) { drawVerts(v, n, NULL, tint, alpha, 0); }

void soft_save(const char* path) {
	FILE* f = fopen(path, "wb");
	fprintf(f, "P6 %d %d 255\n", SW, SH);
	for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++)
		for (int c = 0; c < 3; c++) { int v = (int)(s_col[y][x][c] * 255); fputc(v < 0 ? 0 : v > 255 ? 255 : v, f); }
	fclose(f);
}
