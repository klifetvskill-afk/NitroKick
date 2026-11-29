#include "mesh.h"
#include <stdlib.h>
#include <string.h>

int g_meshTile = TX_WHITE;
float g_meshUVScale = 1;
int g_meshLod = 0;

void tile_uv(int tile, float s, float t, float* u, float* v) {
	const float in = 1.5f / 256.0f, ts = 0.25f - 2 * in;
	*u = (tile & 3) * 0.25f + in + clampf(s, 0, 1) * ts;
	*v = (tile >> 2) * 0.25f + in + clampf(t, 0, 1) * ts;
}

void mesh_init(Mesh* m) { memset(m, 0, sizeof(*m)); }
void mesh_free(Mesh* m) { free(m->v); m->v = NULL; m->n = m->cap = 0; }
void mesh_clear(Mesh* m) { m->n = 0; }
void mesh_bounds(Mesh* m) {
	m->bmin = v3(1e9f, 1e9f, 1e9f); m->bmax = v3(-1e9f, -1e9f, -1e9f);
	for (int i = 0; i < m->n; i++) {
		Vtx* v = &m->v[i];
		m->bmin.x = fminf(m->bmin.x, v->x); m->bmin.y = fminf(m->bmin.y, v->y); m->bmin.z = fminf(m->bmin.z, v->z);
		m->bmax.x = fmaxf(m->bmax.x, v->x); m->bmax.y = fmaxf(m->bmax.y, v->y); m->bmax.z = fmaxf(m->bmax.z, v->z);
	}
}

unsigned col_mul(unsigned c, float k) {
	int r = (int)(((c >> 16) & 255) * k), g = (int)(((c >> 8) & 255) * k), b = (int)((c & 255) * k);
	r = r > 255 ? 255 : (r < 0 ? 0 : r);
	g = g > 255 ? 255 : (g < 0 ? 0 : g);
	b = b > 255 ? 255 : (b < 0 ? 0 : b);
	return (r << 16) | (g << 8) | b;
}
unsigned col_mix(unsigned a, unsigned b, float t) {
	int r = (int)lerpf((a >> 16) & 255, (b >> 16) & 255, t);
	int g = (int)lerpf((a >> 8) & 255, (b >> 8) & 255, t);
	int bl = (int)lerpf(a & 255, b & 255, t);
	return (r << 16) | (g << 8) | bl;
}
unsigned col_rgb(float r, float g, float b) {
	int ir = (int)(clampf(r, 0, 1) * 255), ig = (int)(clampf(g, 0, 1) * 255), ib = (int)(clampf(b, 0, 1) * 255);
	return (ir << 16) | (ig << 8) | ib;
}

void mesh_vert_uv(Mesh* m, V3 p, V3 n, unsigned col, float a, float u, float v) {
	if (m->n >= m->cap) {
		m->cap = m->cap ? m->cap * 2 : 256;
		m->v = (Vtx*)realloc(m->v, sizeof(Vtx) * m->cap);
	}
	Vtx* o = &m->v[m->n++];
	o->x = p.x; o->y = p.y; o->z = p.z;
	o->nx = n.x; o->ny = n.y; o->nz = n.z;
	o->r = colR(col); o->g = colG(col); o->b = colB(col); o->a = a;
	o->u = u; o->v = v;
}
void mesh_vert(Mesh* m, V3 p, V3 n, unsigned col, float a) {
	float u, v; tile_uv(TX_WHITE, 0.5f, 0.5f, &u, &v);
	mesh_vert_uv(m, p, n, col, a, u, v);
}

static void triUV(Mesh* m, V3 a, V3 b, V3 c, unsigned ca, unsigned cb, unsigned cc, float sa, float ta, float sb, float tb, float sc, float tc) {
	V3 n = v3norm(v3cross(v3sub(b, a), v3sub(c, a)));
	float u, v;
	tile_uv(g_meshTile, sa, ta, &u, &v); mesh_vert_uv(m, a, n, ca, 1, u, v);
	tile_uv(g_meshTile, sb, tb, &u, &v); mesh_vert_uv(m, b, n, cb, 1, u, v);
	tile_uv(g_meshTile, sc, tc, &u, &v); mesh_vert_uv(m, c, n, cc, 1, u, v);
}

void mesh_tri(Mesh* m, V3 a, V3 b, V3 c, unsigned col) { triUV(m, a, b, c, col, col, col, 0, 0, 1, 0, 0.5f, 1); }
void mesh_tri_c(Mesh* m, V3 a, V3 b, V3 c, unsigned ca, unsigned cb, unsigned cc) { triUV(m, a, b, c, ca, cb, cc, 0, 0, 1, 0, 0.5f, 1); }
void mesh_quad(Mesh* m, V3 a, V3 b, V3 c, V3 d, unsigned col) {
	float s = g_meshUVScale;
	triUV(m, a, b, c, col, col, col, 0, 0, s, 0, s, s);
	triUV(m, a, c, d, col, col, col, 0, 0, s, s, 0, s);
}
void mesh_quad_grad(Mesh* m, V3 a, V3 b, V3 c, V3 d, unsigned cb, unsigned ct) {
	triUV(m, a, b, c, cb, cb, ct, 0, 0, 1, 0, 1, 1);
	triUV(m, a, c, d, cb, ct, ct, 0, 0, 1, 1, 0, 1);
}

void mesh_hexa(Mesh* m, const V3 p[8], unsigned col) {
	mesh_quad(m, p[4], p[7], p[6], p[5], col);           // oben
	mesh_quad(m, p[0], p[1], p[2], p[3], col);           // unten
	mesh_quad(m, p[0], p[4], p[5], p[1], col);           // -z
	mesh_quad(m, p[3], p[2], p[6], p[7], col);           // +z
	mesh_quad(m, p[1], p[5], p[6], p[2], col);           // +x
	mesh_quad(m, p[0], p[3], p[7], p[4], col);           // -x
}

void mesh_box(Mesh* m, V3 a, V3 b, unsigned col) {
	V3 p[8] = {
		{ a.x, a.y, a.z }, { b.x, a.y, a.z }, { b.x, a.y, b.z }, { a.x, a.y, b.z },
		{ a.x, b.y, a.z }, { b.x, b.y, a.z }, { b.x, b.y, b.z }, { a.x, b.y, b.z },
	};
	mesh_hexa(m, p, col);
}

void mesh_taper(Mesh* m, float x0, float x1, float y0, float zb, float tx0, float tx1, float y1, float zt, unsigned col) {
	V3 p[8] = {
		{ x0, y0, -zb }, { x1, y0, -zb }, { x1, y0, zb }, { x0, y0, zb },
		{ tx0, y1, -zt }, { tx1, y1, -zt }, { tx1, y1, zt }, { tx0, y1, zt },
	};
	mesh_hexa(m, p, col);
}

void mesh_cyl_y2(Mesh* m, V3 c, float r0, float r1, float h, int seg, unsigned side, unsigned cap) {
	for (int i = 0; i < seg; i++) {
		float a0 = 2 * PI * i / seg, a1 = 2 * PI * (i + 1) / seg;
		V3 p0 = v3(c.x + r0 * cosf(a0), c.y, c.z + r0 * sinf(a0));
		V3 p1 = v3(c.x + r0 * cosf(a1), c.y, c.z + r0 * sinf(a1));
		V3 p2 = v3(c.x + r1 * cosf(a1), c.y + h, c.z + r1 * sinf(a1));
		V3 p3 = v3(c.x + r1 * cosf(a0), c.y + h, c.z + r1 * sinf(a0));
		// weiche Normalen fuer runde Seiten
		V3 n0 = v3norm(v3((p0.x - c.x), (r0 - r1) * 0.5f, (p0.z - c.z)));
		V3 n1 = v3norm(v3((p1.x - c.x), (r0 - r1) * 0.5f, (p1.z - c.z)));
		float s0 = (float)i / seg * g_meshUVScale, s1 = (float)(i + 1) / seg * g_meshUVScale, u, v;
		float t1 = g_meshUVScale;
		tile_uv(g_meshTile, s0, 0, &u, &v); mesh_vert_uv(m, p0, n0, side, 1, u, v);
		tile_uv(g_meshTile, s0, t1, &u, &v); mesh_vert_uv(m, p3, n0, side, 1, u, v);
		tile_uv(g_meshTile, s1, t1, &u, &v); mesh_vert_uv(m, p2, n1, side, 1, u, v);
		tile_uv(g_meshTile, s0, 0, &u, &v); mesh_vert_uv(m, p0, n0, side, 1, u, v);
		tile_uv(g_meshTile, s1, t1, &u, &v); mesh_vert_uv(m, p2, n1, side, 1, u, v);
		tile_uv(g_meshTile, s1, 0, &u, &v); mesh_vert_uv(m, p1, n1, side, 1, u, v);
		if (cap) {
			if (r1 > 0.001f) mesh_tri(m, v3(c.x, c.y + h, c.z), p2, p3, cap);
			if (r0 > 0.001f) mesh_tri(m, v3(c.x, c.y, c.z), p0, p1, cap);
		}
	}
}
void mesh_cyl_y(Mesh* m, V3 c, float r, float h, int seg, unsigned side, unsigned cap) { mesh_cyl_y2(m, c, r, r, h, seg, side, cap); }
void mesh_cone_y(Mesh* m, V3 c, float r, float h, int seg, unsigned col) { mesh_cyl_y2(m, c, r, 0, h, seg, col, col); }

void mesh_ellipsoid(Mesh* m, V3 c, V3 r, int sl, int st, unsigned col) {
	float rmax = fmaxf(r.x, fmaxf(r.y, r.z));
	if (rmax < 0.012f) { if (sl > 4) sl = 4; if (st > 3) st = 3; }
	else if (rmax < 0.03f) { if (sl > 6) sl = 6; if (st > 4) st = 4; }
	else if (rmax < 0.08f) { if (sl > 8) sl = 8; if (st > 5) st = 5; }
	else if (rmax < 0.14f) { if (sl > 10) sl = 10; if (st > 7) st = 7; }
	if (g_meshLod) { if (sl > 6) sl = 6; if (st > 4) st = 4; if (rmax < 0.03f) { sl = 4; st = 2; } }
	for (int j = 0; j < st; j++) {
		float t0 = PI * j / st - PI / 2, t1 = PI * (j + 1) / st - PI / 2;
		for (int i = 0; i < sl; i++) {
			float a0 = 2 * PI * i / sl, a1 = 2 * PI * (i + 1) / sl;
			V3 q[4] = {
				{ cosf(t0) * cosf(a0), sinf(t0), cosf(t0) * sinf(a0) },
				{ cosf(t0) * cosf(a1), sinf(t0), cosf(t0) * sinf(a1) },
				{ cosf(t1) * cosf(a1), sinf(t1), cosf(t1) * sinf(a1) },
				{ cosf(t1) * cosf(a0), sinf(t1), cosf(t1) * sinf(a0) },
			};
			V3 p[4], n[4];
			for (int k = 0; k < 4; k++) {
				p[k] = v3(c.x + q[k].x * r.x, c.y + q[k].y * r.y, c.z + q[k].z * r.z);
				n[k] = v3norm(v3(q[k].x / r.x, q[k].y / r.y, q[k].z / r.z));
			}
			float s[4] = { (float)i / sl, (float)(i + 1) / sl, (float)(i + 1) / sl, (float)i / sl };
			float t[4] = { (float)j / st, (float)j / st, (float)(j + 1) / st, (float)(j + 1) / st };
			const int idx[6] = { 0, 2, 1, 0, 3, 2 };
			for (int k = 0; k < 6; k++) {
				float u, v; tile_uv(g_meshTile, s[idx[k]] * g_meshUVScale, t[idx[k]], &u, &v);
				mesh_vert_uv(m, p[idx[k]], n[idx[k]], col, 1, u, v);
			}
		}
	}
}

void mesh_sphere(Mesh* m, V3 c, float r, int sl, int st, unsigned c1, unsigned c2, int pattern) {
	(void)c2; (void)pattern;
	mesh_ellipsoid(m, c, v3(r, r, r), sl, st, c1);
}

void mesh_disc_y(Mesh* m, V3 c, float r, int seg, unsigned col, float a) {
	for (int i = 0; i < seg; i++) {
		float a0 = 2 * PI * i / seg, a1 = 2 * PI * (i + 1) / seg;
		V3 n = v3(0, 1, 0);
		float u, v;
		tile_uv(g_meshTile, 0.5f, 0.5f, &u, &v); mesh_vert_uv(m, c, n, col, a, u, v);
		tile_uv(g_meshTile, 0.5f + 0.5f * cosf(a1), 0.5f + 0.5f * sinf(a1), &u, &v);
		mesh_vert_uv(m, v3(c.x + r * cosf(a1), c.y, c.z + r * sinf(a1)), n, col, a, u, v);
		tile_uv(g_meshTile, 0.5f + 0.5f * cosf(a0), 0.5f + 0.5f * sinf(a0), &u, &v);
		mesh_vert_uv(m, v3(c.x + r * cosf(a0), c.y, c.z + r * sinf(a0)), n, col, a, u, v);
	}
}

void mesh_ring_y(Mesh* m, V3 c, float r0, float r1, int seg, unsigned col) {
	for (int i = 0; i < seg; i++) {
		float a0 = 2 * PI * i / seg, a1 = 2 * PI * (i + 1) / seg;
		V3 p0 = v3(c.x + r0 * cosf(a0), c.y, c.z + r0 * sinf(a0));
		V3 p1 = v3(c.x + r0 * cosf(a1), c.y, c.z + r0 * sinf(a1));
		V3 p2 = v3(c.x + r1 * cosf(a1), c.y, c.z + r1 * sinf(a1));
		V3 p3 = v3(c.x + r1 * cosf(a0), c.y, c.z + r1 * sinf(a0));
		mesh_quad(m, p0, p3, p2, p1, col);
	}
}

void mesh_beam(Mesh* m, V3 a, V3 b, float th, unsigned col) {
	V3 d = v3norm(v3sub(b, a));
	V3 up = fabsf(d.y) > 0.9f ? v3(1, 0, 0) : v3(0, 1, 0);
	V3 s = v3scale(v3norm(v3cross(d, up)), th);
	V3 u = v3scale(v3norm(v3cross(s, d)), th);
	V3 p[8];
	p[0] = v3sub(v3sub(a, s), u); p[1] = v3sub(v3add(a, s), u); p[2] = v3add(v3add(a, s), u); p[3] = v3add(v3sub(a, s), u);
	p[4] = v3sub(v3sub(b, s), u); p[5] = v3sub(v3add(b, s), u); p[6] = v3add(v3add(b, s), u); p[7] = v3add(v3sub(b, s), u);
	for (int i = 0; i < 4; i++) {
		int j = (i + 1) & 3;
		mesh_quad(m, p[i], p[j], p[j + 4], p[i + 4], col);
	}
	mesh_quad(m, p[0], p[3], p[2], p[1], col);
	mesh_quad(m, p[4], p[5], p[6], p[7], col);
}

void mesh_append(Mesh* dst, const Mesh* src, const M4* xf, unsigned tint) {
	float tr = colR(tint), tg = colG(tint), tb = colB(tint);
	for (int i = 0; i < src->n; i++) {
		const Vtx* s = &src->v[i];
		V3 p = xf ? m4point(xf, v3(s->x, s->y, s->z)) : v3(s->x, s->y, s->z);
		V3 n = xf ? v3norm(m4dir(xf, v3(s->nx, s->ny, s->nz))) : v3(s->nx, s->ny, s->nz);
		mesh_vert_uv(dst, p, n, col_rgb(s->r * tr, s->g * tg, s->b * tb), s->a, s->u, s->v);
	}
}

// ------------------------------------------------------------------ runde Formen
void mesh_vst(Mesh* m, V3 p, V3 n, unsigned col, float a, float s, float t) {
	float u, v;
	tile_uv(g_meshTile, s, t, &u, &v);
	mesh_vert_uv(m, p, n, col, a, u, v);
}

// Ringe verbinden: rings[r][k] Punkte/Normalen, k = 0..seg
static void stitch(Mesh* m, const V3* P, const V3* N, int rings, int seg, unsigned col) {
	for (int r = 0; r + 1 < rings; r++)
		for (int k = 0; k < seg; k++) {
			int a = r * (seg + 1) + k, b = a + 1, c = a + seg + 1, d = c + 1;
			float s0 = (float)k / seg * g_meshUVScale, s1 = (float)(k + 1) / seg * g_meshUVScale;
			float t0 = (float)r / (rings - 1), t1 = (float)(r + 1) / (rings - 1);
			mesh_vst(m, P[a], N[a], col, 1, s0, t0); mesh_vst(m, P[c], N[c], col, 1, s0, t1); mesh_vst(m, P[d], N[d], col, 1, s1, t1);
			mesh_vst(m, P[a], N[a], col, 1, s0, t0); mesh_vst(m, P[d], N[d], col, 1, s1, t1); mesh_vst(m, P[b], N[b], col, 1, s1, t0);
		}
}

void mesh_capsule(Mesh* m, V3 a, V3 b, float ra, float rb, int seg, unsigned col) {
	V3 d = v3sub(b, a);
	float len = v3len(d);
	V3 ax = len > 1e-5f ? v3scale(d, 1 / len) : v3(0, 1, 0);
	V3 ref = fabsf(ax.y) > 0.9f ? v3(1, 0, 0) : v3(0, 1, 0);
	V3 u = v3norm(v3cross(ax, ref)), w = v3cross(ax, u);
	// Detailstufe nach Groesse: kleine Teile brauchen wenig Unterteilung
	float rmax = fmaxf(ra, rb);
	int HR = rmax < 0.025f ? 1 : 2;
	if (rmax < 0.015f && seg > 4) seg = 4;
	else if (rmax < 0.035f && seg > 5) seg = 5;
	else if (rmax < 0.07f && seg > 7) seg = 7;
	if (g_meshLod) { HR = 1; if (seg > 4) seg = 4; }
	int rings = HR * 2 + 2;
	V3 P[(2 * 2 + 2) * 17], N[(2 * 2 + 2) * 17];
	if (seg > 16) seg = 16;
	int ri = 0;
	for (int h = 0; h < rings; h++) {
		float phi; V3 c; float r;
		if (h <= HR) { phi = -PI / 2 + (PI / 2) * h / HR; c = a; r = ra; }
		else { phi = (PI / 2) * (h - HR - 1) / HR; c = b; r = rb; }
		float cp = cosf(phi), sp = sinf(phi);
		for (int k = 0; k <= seg; k++) {
			float th = 2 * PI * k / seg;
			V3 radial = v3add(v3scale(u, cosf(th)), v3scale(w, sinf(th)));
			V3 n = v3norm(v3add(v3scale(radial, cp), v3scale(ax, sp)));
			P[ri] = v3add(c, v3scale(n, r));
			N[ri] = n;
			ri++;
		}
	}
	stitch(m, P, N, rings, seg, col);
}

void mesh_lathe(Mesh* m, V3 c, const float* prof, int n, int seg, float sx, float sz, unsigned col) {
	if (n > 24) n = 24;
	if (seg > 24) seg = 24;
	float rmax = 0;
	for (int j = 0; j < n; j++) rmax = fmaxf(rmax, prof[j * 2] * fmaxf(sx, sz));
	if (rmax < 0.1f && seg > 8) seg = 8;
	else if (rmax < 0.25f && seg > 10) seg = 10;
	if (g_meshLod && seg > 6) seg = 6;
	V3 P[24 * 25], N[24 * 25];
	for (int j = 0; j < n; j++) {
		int j0 = j > 0 ? j - 1 : j, j1 = j < n - 1 ? j + 1 : j;
		float dr = prof[j1 * 2] - prof[j0 * 2], dy = prof[j1 * 2 + 1] - prof[j0 * 2 + 1];
		float l = sqrtf(dr * dr + dy * dy);
		float nr = l > 1e-6f ? dy / l : 0, ny = l > 1e-6f ? -dr / l : 1;
		for (int k = 0; k <= seg; k++) {
			float th = 2 * PI * k / seg, ct = cosf(th), st = sinf(th);
			float r = prof[j * 2];
			P[j * (seg + 1) + k] = v3(c.x + r * ct * sx, c.y + prof[j * 2 + 1], c.z + r * st * sz);
			N[j * (seg + 1) + k] = v3norm(v3(nr * ct / sx, ny, nr * st / sz));
		}
	}
	stitch(m, P, N, n, seg, col);
}

void mesh_torus(Mesh* m, V3 c, float R, float r, int seg, int sides, unsigned col) {
	if (seg > 24) seg = 24;
	if (r < 0.02f && sides > 4) sides = 4;
	if (R < 0.12f && seg > 10) seg = 10;
	if (g_meshLod) { if (seg > 6) seg = 6; if (sides > 3) sides = 3; }
	if (sides > 12) sides = 12;
	V3 P[13 * 25], N[13 * 25];
	for (int j = 0; j <= sides; j++) {
		float ph = 2 * PI * j / sides;
		for (int k = 0; k <= seg; k++) {
			float th = 2 * PI * k / seg;
			V3 radial = v3(cosf(th), 0, sinf(th));
			V3 n = v3add(v3scale(radial, cosf(ph)), v3(0, sinf(ph), 0));
			P[j * (seg + 1) + k] = v3add(c, v3add(v3scale(radial, R), v3scale(n, r)));
			N[j * (seg + 1) + k] = n;
		}
	}
	stitch(m, P, N, sides + 1, seg, col);
}
