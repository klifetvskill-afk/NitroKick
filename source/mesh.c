#include "mesh.h"
#include <stdlib.h>
#include <string.h>

void mesh_init(Mesh* m) { memset(m, 0, sizeof(*m)); }
void mesh_free(Mesh* m) { free(m->v); m->v = NULL; m->n = m->cap = 0; }
void mesh_clear(Mesh* m) { m->n = 0; }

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

void mesh_vert(Mesh* m, V3 p, V3 n, unsigned col, float a) {
	if (m->n >= m->cap) {
		m->cap = m->cap ? m->cap * 2 : 256;
		m->v = (Vtx*)realloc(m->v, sizeof(Vtx) * m->cap);
	}
	Vtx* v = &m->v[m->n++];
	v->x = p.x; v->y = p.y; v->z = p.z;
	v->nx = n.x; v->ny = n.y; v->nz = n.z;
	v->r = colR(col); v->g = colG(col); v->b = colB(col); v->a = a;
}

void mesh_tri(Mesh* m, V3 a, V3 b, V3 c, unsigned col) {
	V3 n = v3norm(v3cross(v3sub(b, a), v3sub(c, a)));
	mesh_vert(m, a, n, col, 1); mesh_vert(m, b, n, col, 1); mesh_vert(m, c, n, col, 1);
}
void mesh_tri_c(Mesh* m, V3 a, V3 b, V3 c, unsigned ca, unsigned cb, unsigned cc) {
	V3 n = v3norm(v3cross(v3sub(b, a), v3sub(c, a)));
	mesh_vert(m, a, n, ca, 1); mesh_vert(m, b, n, cb, 1); mesh_vert(m, c, n, cc, 1);
}
void mesh_quad(Mesh* m, V3 a, V3 b, V3 c, V3 d, unsigned col) {
	mesh_tri(m, a, b, c, col);
	mesh_tri(m, a, c, d, col);
}
void mesh_quad_grad(Mesh* m, V3 a, V3 b, V3 c, V3 d, unsigned cb, unsigned ct) {
	// a,b unten; c,d oben
	mesh_tri_c(m, a, b, c, cb, cb, ct);
	mesh_tri_c(m, a, c, d, cb, ct, ct);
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

void mesh_cyl_z(Mesh* m, V3 c, float r, float hw, int seg, unsigned side, unsigned cap) {
	for (int i = 0; i < seg; i++) {
		float a0 = 2 * PI * i / seg, a1 = 2 * PI * (i + 1) / seg;
		V3 p0 = v3(c.x + r * cosf(a0), c.y + r * sinf(a0), c.z - hw);
		V3 p1 = v3(c.x + r * cosf(a1), c.y + r * sinf(a1), c.z - hw);
		V3 p2 = v3(p1.x, p1.y, c.z + hw), p3 = v3(p0.x, p0.y, c.z + hw);
		mesh_quad(m, p0, p1, p2, p3, side);
		mesh_tri(m, v3(c.x, c.y, c.z + hw), p3, p2, cap);
		mesh_tri(m, v3(c.x, c.y, c.z - hw), p1, p0, cap);
	}
}

void mesh_cyl_y(Mesh* m, V3 c, float r, float h, int seg, unsigned side, unsigned cap) {
	for (int i = 0; i < seg; i++) {
		float a0 = 2 * PI * i / seg, a1 = 2 * PI * (i + 1) / seg;
		V3 p0 = v3(c.x + r * cosf(a0), c.y, c.z + r * sinf(a0));
		V3 p1 = v3(c.x + r * cosf(a1), c.y, c.z + r * sinf(a1));
		V3 p2 = v3(p1.x, c.y + h, p1.z), p3 = v3(p0.x, c.y + h, p0.z);
		mesh_quad(m, p0, p3, p2, p1, side);
		mesh_tri(m, v3(c.x, c.y + h, c.z), p2, p3, cap);
		mesh_tri(m, v3(c.x, c.y, c.z), p0, p1, cap);
	}
}

void mesh_cone_y(Mesh* m, V3 c, float r, float h, int seg, unsigned col) {
	V3 tip = v3(c.x, c.y + h, c.z);
	for (int i = 0; i < seg; i++) {
		float a0 = 2 * PI * i / seg, a1 = 2 * PI * (i + 1) / seg;
		V3 p0 = v3(c.x + r * cosf(a0), c.y, c.z + r * sinf(a0));
		V3 p1 = v3(c.x + r * cosf(a1), c.y, c.z + r * sinf(a1));
		mesh_tri(m, p0, tip, p1, col);
		mesh_tri(m, c, p0, p1, col);
	}
}

void mesh_cone_x(Mesh* m, V3 c, float r, float len, int seg, unsigned col) {
	V3 tip = v3(c.x + len, c.y, c.z);
	for (int i = 0; i < seg; i++) {
		float a0 = 2 * PI * i / seg, a1 = 2 * PI * (i + 1) / seg;
		V3 p0 = v3(c.x, c.y + r * cosf(a0), c.z + r * sinf(a0));
		V3 p1 = v3(c.x, c.y + r * cosf(a1), c.z + r * sinf(a1));
		mesh_tri(m, p0, p1, tip, col);
		mesh_tri(m, c, p1, p0, col);
	}
}

void mesh_sphere(Mesh* m, V3 c, float r, int sl, int st, unsigned c1, unsigned c2, int pattern) {
	for (int j = 0; j < st; j++) {
		float t0 = PI * j / st - PI / 2, t1 = PI * (j + 1) / st - PI / 2;
		for (int i = 0; i < sl; i++) {
			float a0 = 2 * PI * i / sl, a1 = 2 * PI * (i + 1) / sl;
			V3 p[4] = {
				{ cosf(t0) * cosf(a0), sinf(t0), cosf(t0) * sinf(a0) },
				{ cosf(t0) * cosf(a1), sinf(t0), cosf(t0) * sinf(a1) },
				{ cosf(t1) * cosf(a1), sinf(t1), cosf(t1) * sinf(a1) },
				{ cosf(t1) * cosf(a0), sinf(t1), cosf(t1) * sinf(a0) },
			};
			unsigned col = c1;
			if (pattern == 1) col = ((i + j) & 1) ? c2 : c1;
			else if (pattern == 2) col = (j == st / 2 || j == st / 2 - 1) ? c2 : c1;
			else if (pattern == 3) col = ((i / 2 + j / 2) & 1) ? c2 : c1;
			else if (pattern == 4) {
				// Fussball: dunkle Flecken an den 12 Ecken eines Ikosaeders
				static const float PHI = 1.618034f;
				static const float ico[12][3] = { { 0, 1, PHI }, { 0, -1, PHI }, { 0, 1, -PHI }, { 0, -1, -PHI },
					{ 1, PHI, 0 }, { -1, PHI, 0 }, { 1, -PHI, 0 }, { -1, -PHI, 0 },
					{ PHI, 0, 1 }, { -PHI, 0, 1 }, { PHI, 0, -1 }, { -PHI, 0, -1 } };
				float tm = 0.5f * (t0 + t1), am = 0.5f * (a0 + a1);
				V3 dirc = v3(cosf(tm) * cosf(am), sinf(tm), cosf(tm) * sinf(am));
				col = c1;
				for (int q = 0; q < 12; q++) {
					V3 iv = v3norm(v3(ico[q][0], ico[q][1], ico[q][2]));
					if (v3dot(dirc, iv) > 0.93f) { col = c2; break; }
				}
			}
			for (int k = 0; k < 4; k++) p[k] = v3(c.x + p[k].x * r, c.y + p[k].y * r, c.z + p[k].z * r);
			// glatte Normalen fuer Kugeln
			V3 n[4];
			for (int k = 0; k < 4; k++) n[k] = v3norm(v3sub(p[k], c));
			mesh_vert(m, p[0], n[0], col, 1); mesh_vert(m, p[2], n[2], col, 1); mesh_vert(m, p[1], n[1], col, 1);
			mesh_vert(m, p[0], n[0], col, 1); mesh_vert(m, p[3], n[3], col, 1); mesh_vert(m, p[2], n[2], col, 1);
		}
	}
}

void mesh_disc_y(Mesh* m, V3 c, float r, int seg, unsigned col) {
	for (int i = 0; i < seg; i++) {
		float a0 = 2 * PI * i / seg, a1 = 2 * PI * (i + 1) / seg;
		mesh_tri(m, c, v3(c.x + r * cosf(a1), c.y, c.z + r * sinf(a1)), v3(c.x + r * cosf(a0), c.y, c.z + r * sinf(a0)), col);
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
	// unterer Ring bei a, oberer Ring bei b
	p[0] = v3sub(v3sub(a, s), u); p[1] = v3sub(v3add(a, s), u); p[2] = v3add(v3add(a, s), u); p[3] = v3add(v3sub(a, s), u);
	p[4] = v3sub(v3sub(b, s), u); p[5] = v3sub(v3add(b, s), u); p[6] = v3add(v3add(b, s), u); p[7] = v3add(v3sub(b, s), u);
	// Seitenflaechen
	for (int i = 0; i < 4; i++) {
		int j = (i + 1) & 3;
		mesh_quad(m, p[i], p[j], p[j + 4], p[i + 4], col);
	}
	mesh_quad(m, p[0], p[3], p[2], p[1], col);
	mesh_quad(m, p[4], p[5], p[6], p[7], col);
}
