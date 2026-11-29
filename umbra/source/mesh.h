// Prozedurale Low-Poly-Meshes mit Vertexfarben und Texturkoordinaten (Atlas)
#pragma once
#include "mathx.h"

typedef struct { float x, y, z, nx, ny, nz, r, g, b, a, u, v; } Vtx;

typedef struct {
	Vtx* v;
	int n, cap;
	void* gpu;   // Backend-Daten (z.B. linearer Speicher auf dem 3DS)
	V3 bmin, bmax; // Bounding-Box (mesh_bounds)
	unsigned char tex; // 0 = Atlas, 1 = Lava, 2 = Wasser (eigene, kachelnde Textur mit Welt-UV)
} Mesh;

// Texturatlas: 4x4 Kacheln
enum {
	TX_BRICK, TX_FLAG, TX_GRASS, TX_DIRT, TX_WOOD, TX_ROCK, TX_MOSS, TX_CRYSTAL,
	TX_LAVA, TX_WATER, TX_OBSID, TX_ASH, TX_BARK, TX_LEAVES, TX_METAL, TX_WHITE, TX_COUNT
};
extern int g_meshTile;   // Kachel fuer die Primitive (TX_WHITE = untexturiert)
extern float g_meshUVScale; // Kachelwiederholung (1 = eine Kachel pro Flaeche)
extern int g_meshLod;       // 1 = vereinfachte Fassung (weniger Unterteilung) fuer entfernte Figuren
void tile_uv(int tile, float s, float t, float* u, float* v);

void mesh_init(Mesh* m);
void mesh_free(Mesh* m);
void mesh_clear(Mesh* m);
void mesh_bounds(Mesh* m);
void mesh_vert(Mesh* m, V3 p, V3 n, unsigned col, float a);
void mesh_vert_uv(Mesh* m, V3 p, V3 n, unsigned col, float a, float u, float v);
void mesh_tri(Mesh* m, V3 a, V3 b, V3 c, unsigned col);
void mesh_tri_c(Mesh* m, V3 a, V3 b, V3 c, unsigned ca, unsigned cb, unsigned cc);
void mesh_quad(Mesh* m, V3 a, V3 b, V3 c, V3 d, unsigned col);
void mesh_quad_grad(Mesh* m, V3 a, V3 b, V3 c, V3 d, unsigned cBottom, unsigned cTop);
// p[0..3] unterer Ring, p[4..7] oberer Ring, je (-x,-z),(+x,-z),(+x,+z),(-x,+z)
void mesh_hexa(Mesh* m, const V3 p[8], unsigned col);
void mesh_box(Mesh* m, V3 mn, V3 mx, unsigned col);
void mesh_taper(Mesh* m, float x0, float x1, float y0, float zb, float tx0, float tx1, float y1, float zt, unsigned col);
void mesh_cyl_y(Mesh* m, V3 c, float r, float h, int seg, unsigned side, unsigned cap);
void mesh_cyl_y2(Mesh* m, V3 c, float r0, float r1, float h, int seg, unsigned side, unsigned cap);
void mesh_cone_y(Mesh* m, V3 c, float r, float h, int seg, unsigned col);
void mesh_sphere(Mesh* m, V3 c, float r, int sl, int st, unsigned c1, unsigned c2, int pattern);
void mesh_ellipsoid(Mesh* m, V3 c, V3 r, int sl, int st, unsigned col);
void mesh_disc_y(Mesh* m, V3 c, float r, int seg, unsigned col, float a);
void mesh_ring_y(Mesh* m, V3 c, float r0, float r1, int seg, unsigned col);
void mesh_beam(Mesh* m, V3 a, V3 b, float th, unsigned col); // Stab zwischen zwei Punkten
void mesh_append(Mesh* dst, const Mesh* src, const M4* xf, unsigned tint);
// Runde Formen mit weichen Normalen
// Kapsel von a nach b (Radien ra/rb, halbkugelige Enden), seg = Unterteilung rundherum
void mesh_capsule(Mesh* m, V3 a, V3 b, float ra, float rb, int seg, unsigned col);
// Drehkoerper um die y-Achse: prof = Paare (Radius, Hoehe) von unten nach oben, sx/sz = elliptische Streckung
void mesh_lathe(Mesh* m, V3 c, const float* prof, int n, int seg, float sx, float sz, unsigned col);
// Torus um die y-Achse
void mesh_torus(Mesh* m, V3 c, float R, float r, int seg, int sides, unsigned col);
// Vertex mit Kachel-Koordinaten (s,t in 0..1 der aktuellen Kachel)
void mesh_vst(Mesh* m, V3 p, V3 n, unsigned col, float a, float s, float t);

static inline float colR(unsigned c) { return ((c >> 16) & 255) / 255.0f; }
static inline float colG(unsigned c) { return ((c >> 8) & 255) / 255.0f; }
static inline float colB(unsigned c) { return (c & 255) / 255.0f; }
unsigned col_mul(unsigned c, float k);
unsigned col_mix(unsigned a, unsigned b, float t);
unsigned col_rgb(float r, float g, float b);
