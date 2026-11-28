// Prozedurale Low-Poly-Meshes
#pragma once
#include "mathx.h"

typedef struct { float x, y, z, nx, ny, nz, r, g, b, a; } Vtx;

typedef struct {
	Vtx* v;
	int n, cap;
	void* gpu;   // Backend-Daten (z.B. linearer Speicher auf dem 3DS)
} Mesh;

void mesh_init(Mesh* m);
void mesh_free(Mesh* m);
void mesh_clear(Mesh* m);
void mesh_vert(Mesh* m, V3 p, V3 n, unsigned col, float a);
void mesh_tri(Mesh* m, V3 a, V3 b, V3 c, unsigned col);
void mesh_tri_c(Mesh* m, V3 a, V3 b, V3 c, unsigned ca, unsigned cb, unsigned cc);
void mesh_quad(Mesh* m, V3 a, V3 b, V3 c, V3 d, unsigned col);
void mesh_quad_grad(Mesh* m, V3 a, V3 b, V3 c, V3 d, unsigned cBottom, unsigned cTop);
// p[0..3] unterer Ring, p[4..7] oberer Ring, je (-x,-z),(+x,-z),(+x,+z),(-x,+z)
void mesh_hexa(Mesh* m, const V3 p[8], unsigned col);
void mesh_box(Mesh* m, V3 mn, V3 mx, unsigned col);
// Quader mit verjuengter Oberseite: unten [x0,x1]x[-zb,zb], oben [tx0,tx1]x[-zt,zt]
void mesh_taper(Mesh* m, float x0, float x1, float y0, float zb, float tx0, float tx1, float y1, float zt, unsigned col);
void mesh_cyl_z(Mesh* m, V3 c, float r, float hw, int seg, unsigned side, unsigned cap);
void mesh_cyl_y(Mesh* m, V3 c, float r, float h, int seg, unsigned side, unsigned cap);
void mesh_cone_y(Mesh* m, V3 c, float r, float h, int seg, unsigned col);
void mesh_cone_x(Mesh* m, V3 c, float r, float len, int seg, unsigned col);
void mesh_sphere(Mesh* m, V3 c, float r, int sl, int st, unsigned c1, unsigned c2, int pattern);
void mesh_disc_y(Mesh* m, V3 c, float r, int seg, unsigned col);
void mesh_ring_y(Mesh* m, V3 c, float r0, float r1, int seg, unsigned col);
void mesh_beam(Mesh* m, V3 a, V3 b, float th, unsigned col); // Stab zwischen zwei Punkten

static inline float colR(unsigned c) { return ((c >> 16) & 255) / 255.0f; }
static inline float colG(unsigned c) { return ((c >> 8) & 255) / 255.0f; }
static inline float colB(unsigned c) { return (c & 255) / 255.0f; }
unsigned col_mul(unsigned c, float k);
unsigned col_mix(unsigned a, unsigned b, float t);
