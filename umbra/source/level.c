#include "level.h"
#include "gfx.h"
#include <string.h>
#include <stdlib.h>

Level g_lv;
static Cell s_wallCell = { C_WALL, '#', 0, 0, 0, 0, { 50, 50, 50, 50 } };

static float hsh(int x, int y, int s) {
	unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)s * 2246822519u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
}

Cell* lvl_cell(int cx, int cz) {
	if (cx < 0 || cz < 0 || cx >= g_lv.w || cz >= g_lv.h) return &s_wallCell;
	return &g_lv.cells[cz * LMAX + cx];
}

int lvl_is_solid(int t) {
	return t == C_WALL || t == C_TREE || t == C_PILLAR || t == C_GRAVE || t == C_ROCK || t == C_DOOR || t == C_BOSSDOOR ||
	       t == C_GATE || t == C_SEALGATE || t == C_CRACK || t == C_BLOCK;
}
int lvl_is_floorlike(int t) { return !lvl_is_solid(t) && t != C_PIT && t != C_WATER && t != C_LAVA; }

static float bilerp(const float c[4], float fx, float fz) {
	return lerpf(lerpf(c[0], c[1], fx), lerpf(c[3], c[2], fx), fz);
}

float lvl_ground(float x, float z) {
	int cx = lvl_cx(x), cz = lvl_cx(z);
	Cell* c = lvl_cell(cx, cz);
	if (c->type == C_PIT) return -100;
	if (lvl_is_solid(c->type)) return c->type == C_WALL ? c->c[0] : c->lvl * LVLH;
	return bilerp(c->c, x / CS - cx, z / CS - cz);
}

float lvl_top_at(int cx, int cz, float x, float z) {
	Cell* c = lvl_cell(cx, cz);
	if (lvl_is_solid(c->type)) return 1e9f;
	if (c->type == C_PIT) return -100;
	float fx = clampf(x / CS - cx, 0, 1), fz = clampf(z / CS - cz, 0, 1);
	return bilerp(c->c, fx, fz);
}

int lvl_collide(V3* p, float r, float footY) {
	int hit = 0;
	for (int it = 0; it < 2; it++) {
		int x0 = lvl_cx(p->x - r), x1 = lvl_cx(p->x + r), z0 = lvl_cx(p->z - r), z1 = lvl_cx(p->z + r);
		for (int cz = z0; cz <= z1; cz++)
			for (int cx = x0; cx <= x1; cx++) {
				float bx0 = cx * CS, bx1 = bx0 + CS, bz0 = cz * CS, bz1 = bz0 + CS;
				float qx = clampf(p->x, bx0, bx1), qz = clampf(p->z, bz0, bz1);
				float top = lvl_top_at(cx, cz, qx, qz);
				if (top <= footY + STEP_UP) continue;
				float dx = p->x - qx, dz = p->z - qz, d2 = dx * dx + dz * dz;
				if (d2 >= r * r) continue;
				if (d2 < 1e-8f) {
					// Mittelpunkt in der Zelle: zur naechsten Kante hinaus
					float l = p->x - bx0, rr = bx1 - p->x, b = p->z - bz0, f = bz1 - p->z;
					float m = fminf(fminf(l, rr), fminf(b, f));
					if (m == l) p->x = bx0 - r; else if (m == rr) p->x = bx1 + r; else if (m == b) p->z = bz0 - r; else p->z = bz1 + r;
				} else {
					float d = sqrtf(d2), push = r - d;
					p->x += dx / d * push; p->z += dz / d * push;
				}
				hit = 1;
			}
	}
	return hit;
}

int lvl_raycast(V3 a, V3 b, float* t) {
	V3 d = v3sub(b, a);
	float len = v3len(d);
	int steps = (int)(len / 0.25f) + 1;
	for (int i = 1; i <= steps; i++) {
		float k = (float)i / steps;
		V3 q = v3mad(a, d, k);
		int cx = lvl_cx(q.x), cz = lvl_cx(q.z);
		Cell* c = lvl_cell(cx, cz);
		float top;
		if (c->type == C_WALL) top = fmaxf(fmaxf(c->c[0], c->c[1]), fmaxf(c->c[2], c->c[3]));
		else if (c->type == C_TREE) top = c->lvl * LVLH + 2.5f;
		else if (c->type == C_PILLAR && c->ch != 'T') top = c->lvl * LVLH + 0.4f; // Schalter/Pfosten: nur der Sockel
		else if (lvl_is_solid(c->type)) top = c->lvl * LVLH + (c->type == C_GRAVE || c->type == C_BLOCK ? 1.2f : 4.0f);
		else if (c->type == C_PIT) top = -100;
		else top = bilerp(c->c, q.x / CS - cx, q.z / CS - cz);
		if (q.y < top) { if (t) *t = (float)(i - 1) / steps; return 1; }
	}
	if (t) *t = 1;
	return 0;
}

void lvl_set_type(int cx, int cz, int type) {
	Cell* c = lvl_cell(cx, cz);
	if (c != &s_wallCell) c->type = type;
}

// ------------------------------------------------------------------ Parser
static int typeOf(char ch, int* lvl) {
	*lvl = -99;
	switch (ch) {
	case '#': return C_WALL;
	case '.': case '-': case '`': *lvl = 0; return C_FLOOR;
	case ',': case '=': *lvl = 1; return C_FLOOR;
	case ';': *lvl = 2; return C_FLOOR;
	case ':': *lvl = 3; return C_FLOOR;
	case '_': *lvl = -1; return C_FLOOR;
	case '/': return C_RAMP;
	case ' ': return C_PIT;
	case '~': return C_WATER;
	case '^': return C_LAVA;
	case 'T': return C_TREE;
	case 'g': return C_GRAVE;
	case 'R': return C_ROCK;
	case '%': return C_CRACK;
	case 'D': return C_DOOR;
	case 'B': return C_BOSSDOOR;
	case '0': return C_SEALGATE;
	case '>': return C_WARP;
	case 'P': return C_BLOCK;
	case 'C': case 'S': case 't': return C_GRAVE;   // feste, niedrige Objekte
	case 'c': case 'e': case 'O': return C_PILLAR;  // feste, hohe Objekte
	default:
		if (ch >= '1' && ch <= '9') return C_GATE;
		return C_FLOOR; // Objekte und Gegner stehen auf Boden
	}
}

static int isLevelSource(const Cell* c) { return c->type != C_WALL && c->type != C_PIT && c->lvl != -99; }

static void parse(const MapDef* def) {
	g_lv.w = 0; g_lv.h = 0;
	for (int z = 0; def->rows[z]; z++) {
		int l = (int)strlen(def->rows[z]);
		if (l > g_lv.w) g_lv.w = l;
		g_lv.h = z + 1;
	}
	if (g_lv.w > LMAX) g_lv.w = LMAX;
	if (g_lv.h > LMAX) g_lv.h = LMAX;
	for (int z = 0; z < g_lv.h; z++) {
		const char* row = def->rows[z];
		int l = (int)strlen(row);
		for (int x = 0; x < g_lv.w; x++) {
			Cell* c = &g_lv.cells[z * LMAX + x];
			memset(c, 0, sizeof(*c));
			char ch = x < l ? row[x] : '#';
			int lv;
			c->ch = ch;
			c->type = typeOf(ch, &lv);
			c->lvl = lv;
			if (ch >= '1' && ch <= '9') c->group = ch - '0';
		}
	}
	// Ebene erben (Objekte, Tueren, Wasser ...): Mehrheit der Nachbarn
	for (int pass = 0; pass < 6; pass++)
		for (int z = 0; z < g_lv.h; z++)
			for (int x = 0; x < g_lv.w; x++) {
				Cell* c = lvl_cell(x, z);
				if (c->lvl != -99 || c->type == C_WALL || c->type == C_RAMP) continue;
				int cnt[8] = { 0 }, any = 0;
				const int dx[4] = { 1, -1, 0, 0 }, dz[4] = { 0, 0, 1, -1 };
				for (int k = 0; k < 4; k++) {
					Cell* n = lvl_cell(x + dx[k], z + dz[k]);
					if (n->type != C_RAMP && n->lvl != -99 && n->type != C_WALL) { cnt[n->lvl + 2]++; any = 1; }
				}
				if (!any) continue;
				int best = 0;
				for (int k = 1; k < 8; k++) if (cnt[k] > cnt[best]) best = k;
				c->lvl = best - 2;
			}
	for (int z = 0; z < g_lv.h; z++)
		for (int x = 0; x < g_lv.w; x++) { Cell* c = lvl_cell(x, z); if (c->lvl == -99 && c->type != C_RAMP) c->lvl = 0; }
}

static float cornerNoise(int ix, int iz, float amp) { return amp > 0 ? (hsh(ix, iz, 5) - 0.5f) * amp : 0; }

static void computeHeights(void) {
	const Theme* th = g_lv.th;
	for (int z = 0; z < g_lv.h; z++)
		for (int x = 0; x < g_lv.w; x++) {
			Cell* c = lvl_cell(x, z);
			int ci[4][2] = { { x, z }, { x + 1, z }, { x + 1, z + 1 }, { x, z + 1 } };
			if (c->type == C_RAMP) {
				// Rampenlauf entlang x oder z suchen
				int done = 0;
				for (int axis = 0; axis < 2 && !done; axis++) {
					int a0 = axis ? z : x, a1 = a0;
					while (lvl_cell(axis ? x : a0 - 1, axis ? a0 - 1 : z)->type == C_RAMP) a0--;
					while (lvl_cell(axis ? x : a1 + 1, axis ? a1 + 1 : z)->type == C_RAMP) a1++;
					Cell* lo = lvl_cell(axis ? x : a0 - 1, axis ? a0 - 1 : z);
					Cell* hi = lvl_cell(axis ? x : a1 + 1, axis ? a1 + 1 : z);
					if (!isLevelSource(lo) || !isLevelSource(hi) || lo->lvl == hi->lvl) continue;
					float h0 = lo->lvl * LVLH, h1 = hi->lvl * LVLH;
					int run = a1 - a0 + 1, me = (axis ? z : x) - a0;
					float s0 = h0 + (h1 - h0) * me / run, s1 = h0 + (h1 - h0) * (me + 1) / run;
					if (!axis) { c->c[0] = c->c[3] = s0; c->c[1] = c->c[2] = s1; }
					else { c->c[0] = c->c[1] = s0; c->c[2] = c->c[3] = s1; }
					c->lvl = (signed char)floorf((s0 + s1) * 0.5f / LVLH + 0.5f);
					done = 1;
				}
				if (!done) { c->type = C_FLOOR; c->lvl = 0; for (int k = 0; k < 4; k++) c->c[k] = 0; }
				continue;
			}
			if (c->type == C_WALL) {
				int best = -99;
				for (int dz = -2; dz <= 2; dz++)
					for (int dx = -2; dx <= 2; dx++) {
						Cell* n = lvl_cell(x + dx, z + dz);
						if (n->type != C_WALL && n->type != C_PIT && n->lvl != -99 && n->lvl > best) best = n->lvl;
					}
				if (best == -99) best = 0;
				float top = best * LVLH + th->wallH;
				for (int k = 0; k < 4; k++) c->c[k] = top + cornerNoise(ci[k][0], ci[k][1], th->wallRough) + (th->wallRough > 0 ? th->wallRough * 0.5f : 0);
				continue;
			}
			float base = c->lvl * LVLH;
			if (c->type == C_WATER || c->type == C_LAVA) base -= 0.5f;
			float amp = (th->outdoor && c->type == C_FLOOR && c->ch != '-') ? th->rough * (c->ch == '`' ? 0.6f : 1) : 0;
			for (int k = 0; k < 4; k++) {
				// Rauschen nur, wenn alle angrenzenden Zellen dieselbe Ebene haben (keine Spalten an Kanten)
				float n = 0;
				if (amp > 0) {
					int ok = 1;
					for (int dz = -1; dz <= 0 && ok; dz++)
						for (int dx = -1; dx <= 0 && ok; dx++) {
							Cell* q = lvl_cell(ci[k][0] + dx, ci[k][1] + dz);
							if (q->type == C_RAMP || q->type == C_WATER || q->type == C_LAVA || q->type == C_PIT || q->ch == '-' ||
							    (q->type != C_WALL && q->type != C_TREE && q->type != C_ROCK && q->lvl != c->lvl)) ok = 0;
						}
					if (ok) n = cornerNoise(ci[k][0], ci[k][1], amp);
				}
				c->c[k] = base + n;
			}
		}
}

// ------------------------------------------------------------------ Licht backen
static V3 s_sunDir;
static float s_ambR, s_ambG, s_ambB, s_sunR, s_sunG, s_sunB;

static float cellTop(int cx, int cz) {
	Cell* c = lvl_cell(cx, cz);
	switch (c->type) {
	case C_WALL: return fmaxf(fmaxf(c->c[0], c->c[1]), fmaxf(c->c[2], c->c[3]));
	case C_TREE: return c->lvl * LVLH + 7.0f;
	case C_PILLAR: return c->lvl * LVLH + 4.5f;
	case C_ROCK: return c->lvl * LVLH + 1.6f;
	case C_GRAVE: return c->lvl * LVLH + 1.0f;
	case C_PIT: return -100;
	default: return fmaxf(fmaxf(c->c[0], c->c[1]), fmaxf(c->c[2], c->c[3]));
	}
}

static int occludedStep(V3 a, V3 b, float stepLen) {
	V3 d = v3sub(b, a);
	float len = v3len(d);
	int steps = (int)(len / stepLen);
	for (int i = 1; i < steps; i++) {
		V3 q = v3mad(a, d, (float)i / steps);
		int cx = lvl_cx(q.x), cz = lvl_cx(q.z);
		Cell* c = lvl_cell(cx, cz);
		if (c->type == C_FLOOR || c->type == C_RAMP) { if (q.y < lvl_ground(q.x, q.z) - 0.05f) return 1; continue; }
		if (q.y < cellTop(cx, cz)) return 1;
	}
	return 0;
}
static int occluded(V3 a, V3 b) { return occludedStep(a, b, 0.8f); }

// Beschleunigung beim Backen: gemeinsame Ecken nur einmal rechnen (Zwischenspeicher),
// kleine Deko-Teile mit einem Lichtwert pro Teil (s_fixed)
#define BAKE_CACHE (1 << 15)
typedef struct { int kx, ky, kz, kn; float r, g, b; } BakeEntry;
static BakeEntry* s_cache;
static int s_fixed;
static float s_fr, s_fg, s_fb;
static void bakeLightRaw(V3 p, V3 n, float ao, float* lr, float* lg, float* lb);
static void bakeLight(V3 p, V3 n, float ao, float* lr, float* lg, float* lb) {
	if (s_fixed) {
		float k = (0.78f + 0.22f * clampf(n.y, -0.5f, 1)) * ao;
		*lr = s_fr * k; *lg = s_fg * k; *lb = s_fb * k;
		return;
	}
	if (!s_cache) { bakeLightRaw(p, n, ao, lr, lg, lb); return; }
	int kx = (int)floorf(p.x * 16), ky = (int)floorf(p.y * 16), kz = (int)floorf(p.z * 16);
	int kn = ((int)(n.x * 4 + 4) * 81 + (int)(n.y * 4 + 4) * 9 + (int)(n.z * 4 + 4)) * 64 + (int)(ao * 32);
	unsigned h = ((unsigned)kx * 73856093u) ^ ((unsigned)ky * 19349663u) ^ ((unsigned)kz * 83492791u) ^ ((unsigned)kn * 2654435761u);
	BakeEntry* e = &s_cache[h & (BAKE_CACHE - 1)];
	if (e->kn == kn && e->kx == kx && e->ky == ky && e->kz == kz) { *lr = e->r; *lg = e->g; *lb = e->b; return; }
	bakeLightRaw(p, n, ao, lr, lg, lb);
	e->kx = kx; e->ky = ky; e->kz = kz; e->kn = kn; e->r = *lr; e->g = *lg; e->b = *lb;
}
static void fixLightAt(V3 p) {
	s_fixed = 0;
	bakeLight(p, v3(0, 1, 0), 1, &s_fr, &s_fg, &s_fb);
	s_fixed = 1;
}
static void unfixLight(void) { s_fixed = 0; }

static void bakeLightRaw(V3 p, V3 n, float ao, float* lr, float* lg, float* lb) {
	float r = s_ambR * ao, g = s_ambG * ao, b = s_ambB * ao;
	float nd = v3dot(n, s_sunDir);
	if (nd > 0 && (s_sunR + s_sunG + s_sunB) > 0) {
		V3 a = v3mad(p, n, 0.15f);
		V3 e = v3mad(a, s_sunDir, 20);
		float sh = occludedStep(a, e, 1.0f) ? 0.15f : 1;
		r += s_sunR * nd * sh; g += s_sunG * nd * sh; b += s_sunB * nd * sh;
	}
	for (int i = 0; i < g_lv.nlights; i++) {
		Light* L = &g_lv.lights[i];
		V3 d = v3sub(L->p, p);
		float dist2 = v3dot(d, d);
		if (dist2 > L->r * L->r) continue;
		float dist = sqrtf(dist2) + 1e-4f;
		V3 dn = v3scale(d, 1 / dist);
		float k = v3dot(n, dn);
		k = k * 0.7f + 0.3f;
		if (k <= 0) continue;
		float fall = 1 - dist / L->r;
		fall *= fall;
		if (occluded(v3mad(p, n, 0.2f), L->p)) fall *= 0.12f;
		r += L->cr * k * fall; g += L->cg * k * fall; b += L->cb * k * fall;
	}
	*lr = r; *lg = g; *lb = b;
}

unsigned lvl_light_at(V3 p) {
	float r, g, b;
	bakeLightRaw(v3add(p, v3(0, 1, 0)), v3norm(v3(s_sunDir.x, 0.6f, s_sunDir.z)), 1, &r, &g, &b);
	return col_rgb(fminf(1, r * 1.15f + 0.2f), fminf(1, g * 1.15f + 0.2f), fminf(1, b * 1.15f + 0.22f));
}

// Vertex mit gebackenem Licht
static void bv(Mesh* m, V3 p, V3 n, float ao, unsigned albedo, int tile, float s, float t) {
	float r, g, b, u, v;
	bakeLight(p, n, ao, &r, &g, &b);
	tile_uv(tile, s, t, &u, &v);
	mesh_vert_uv(m, p, n, col_rgb(colR(albedo) * r, colG(albedo) * g, colB(albedo) * b), 1, u, v);
}

// Viereck p0..p3 mit UV (0,0),(1,0),(1,1),(0,1) bzw. vt0/vt1 fuer die Hoehe
static void quadB(Mesh* m, V3 p0, V3 p1, V3 p2, V3 p3, V3 n, const float ao[4], unsigned alb, int tile, float t0, float t1) {
	bv(m, p0, n, ao[0], alb, tile, 0, t0); bv(m, p1, n, ao[1], alb, tile, 1, t0); bv(m, p2, n, ao[2], alb, tile, 1, t1);
	bv(m, p0, n, ao[0], alb, tile, 0, t0); bv(m, p2, n, ao[2], alb, tile, 1, t1); bv(m, p3, n, ao[3], alb, tile, 0, t1);
}

static int blocksAO(int cx, int cz, float h) {
	Cell* c = lvl_cell(cx, cz);
	if (c->type == C_WALL || c->type == C_PILLAR || c->type == C_TREE || c->type == C_CRACK) return 1;
	if (c->type == C_PIT || c->type == C_WATER || c->type == C_LAVA) return 0;
	return cellTop(cx, cz) > h + 0.8f;
}

// Wandflaeche von unten (b0,b1) bis oben (t0,t1) zwischen Punkten a (x,z) und b (x,z), in 2-m-Abschnitten
static void wallFace(Mesh* m, float ax, float az, float bx, float bz, float b0, float b1, float t0, float t1, V3 n, unsigned alb, int tile, int darkBase) {
	if (t0 <= b0 + 0.01f && t1 <= b1 + 0.01f) return;
	float hmax = fmaxf(t0 - b0, t1 - b1);
	int seg = (int)ceilf(hmax / CS - 0.05f);
	if (seg < 1) seg = 1;
	for (int s = 0; s < seg; s++) {
		float k0 = (float)s / seg, k1 = (float)(s + 1) / seg;
		float y00 = lerpf(b0, t0, k0), y01 = lerpf(b0, t0, k1), y10 = lerpf(b1, t1, k0), y11 = lerpf(b1, t1, k1);
		float ao[4] = { 1, 1, 1, 1 };
		if (darkBase && s == 0) { ao[0] = ao[1] = 0.55f; }
		float tt0 = (y00 - b0) / CS, tt1 = (y01 - b0) / CS;
		tt0 -= floorf(tt0); tt1 = tt0 + (y01 - y00) / CS;
		quadB(m, v3(ax, y00, az), v3(bx, y10, bz), v3(bx, y11, bz), v3(ax, y01, az), n, ao, alb, tile, tt0, fminf(1, tt1));
	}
}

static unsigned varTint(unsigned base, int x, int z, float amt) {
	float k = 1 - amt * 0.5f + amt * hsh(x, z, 17);
	return col_mul(base, k);
}

static void treeModel(Mesh* m, V3 c, int x, int z, int dead) {
	fixLightAt(v3add(c, v3(0, 2.5f, 0)));
	float s = 0.85f + 0.4f * hsh(x, z, 3);
	float ang = hsh(x, z, 4) * PI;
	float amb = 0.75f;
	unsigned bark = col_mul(0xD8C8B8, 0.9f);
	float trunkH = 3.2f * s;
	// Stamm (leicht verjuengt, Licht grob: Umgebung)
	int t0 = m->n;
	g_meshTile = TX_BARK; g_meshUVScale = 1;
	mesh_cyl_y2(m, c, 0.34f * s, 0.2f * s, trunkH, 5, bark, 0);
	if (dead) {
		// kahle Aeste
		for (int i = 0; i < 4; i++) {
			float a = ang + i * 1.7f;
			V3 b0 = v3(c.x, c.y + trunkH * (0.55f + 0.1f * i), c.z);
			V3 b1 = v3(c.x + cosf(a) * 1.4f * s, b0.y + 1.0f * s, c.z + sinf(a) * 1.4f * s);
			mesh_beam(m, b0, b1, 0.08f * s, bark);
		}
	}
	// Licht auf Stamm
	for (int i = t0; i < m->n; i++) {
		Vtx* v = &m->v[i];
		float r, g, b;
		bakeLight(v3(v->x, v->y, v->z), v3(v->nx, v->ny, v->nz), amb, &r, &g, &b);
		v->r *= r; v->g *= g; v->b *= b;
	}
	if (dead) { g_meshTile = TX_WHITE; unfixLight(); return; }
	// Krone: gekreuzte, alpha-getestete Blattflaechen in drei Etagen
	g_meshTile = TX_LEAVES;
	for (int lvl = 0; lvl < 2; lvl++) {
		float y0 = c.y + trunkH * 0.55f + lvl * 1.4f * s, rad = (2.4f - lvl * 0.7f) * s;
		for (int k = 0; k < 3; k++) {
			float a = ang + k * PI / 3 + lvl * 0.5f;
			float dx = cosf(a) * rad, dz = sinf(a) * rad;
			V3 p0 = v3(c.x - dx, y0, c.z - dz), p1 = v3(c.x + dx, y0, c.z + dz);
			V3 p2 = v3(p1.x, y0 + 2.2f * s, p1.z), p3 = v3(p0.x, y0 + 2.2f * s, p0.z);
			V3 n = v3(0, 1, 0);
			float ao[4] = { 0.7f, 0.7f, 1, 1 };
			unsigned lc = varTint(0xFFFFFF, x + k, z + lvl, 0.3f);
			quadB(m, p0, p1, p2, p3, n, ao, lc, TX_LEAVES, 0, 1);
		}
		// waagrechte Lage
		V3 q[4];
		for (int k = 0; k < 4; k++) { float a = ang + k * PI / 2 + PI / 4; q[k] = v3(c.x + cosf(a) * rad * 0.9f, y0 + 1.1f * s, c.z + sinf(a) * rad * 0.9f); }
		float ao[4] = { 1, 1, 1, 1 };
		quadB(m, q[0], q[1], q[2], q[3], v3(0, 1, 0), ao, 0xFFFFFF, TX_LEAVES, 0, 1);
	}
	g_meshTile = TX_WHITE;
	unfixLight();
}

static void bakeRange(Mesh* m, int from, float ao) {
	for (int i = from; i < m->n; i++) {
		Vtx* v = &m->v[i];
		float r, g, b;
		bakeLight(v3(v->x, v->y, v->z), v3(v->nx, v->ny, v->nz), ao, &r, &g, &b);
		v->r *= r; v->g *= g; v->b *= b;
	}
}

static void propModel(Mesh* m, Cell* c, int x, int z) {
	V3 ctr = v3((x + 0.5f) * CS, c->lvl * LVLH, (z + 0.5f) * CS);
	if (c->type != C_TREE) fixLightAt(v3add(ctr, v3(0, 1.0f, 0)));
	int t0 = m->n;
	const Theme* th = g_lv.th;
	if (c->type == C_TREE) {
		if (th->outdoor || g_lv.id == MAP_FOREST) { treeModel(m, ctr, x, z, g_lv.id != MAP_FOREST && hsh(x, z, 8) < 0.25f); return; }
		// Saeule im Dungeon
		g_meshTile = th->wallTex; g_meshUVScale = 1;
		mesh_box(m, v3(ctr.x - 0.85f, ctr.y, ctr.z - 0.85f), v3(ctr.x + 0.85f, ctr.y + 0.5f, ctr.z + 0.85f), th->wallTint);
		mesh_cyl_y2(m, v3(ctr.x, ctr.y + 0.5f, ctr.z), 0.6f, 0.5f, 4.0f, 8, th->wallTint, 0);
		mesh_box(m, v3(ctr.x - 0.8f, ctr.y + 4.5f, ctr.z - 0.8f), v3(ctr.x + 0.8f, ctr.y + 5.0f, ctr.z + 0.8f), th->wallTint);
	} else if (c->type == C_GRAVE) {
		g_meshTile = TX_ROCK; g_meshUVScale = 0.5f;
		float a = (hsh(x, z, 2) - 0.5f) * 0.4f;
		M4 r = m4trsY(ctr, a, 1);
		Mesh tmp; mesh_init(&tmp);
		mesh_box(&tmp, v3(-0.45f, 0, -0.12f), v3(0.45f, 1.0f, 0.12f), 0xA8A8A0);
		mesh_cyl_y(&tmp, v3(0, 1.0f, 0), 0.45f, 0.0f, 6, 0xA8A8A0, 0xA8A8A0);
		mesh_box(&tmp, v3(-0.6f, 0, -0.35f), v3(0.6f, 0.15f, 0.35f), 0x908C84);
		mesh_append(m, &tmp, &r, 0xFFFFFF);
		mesh_free(&tmp);
	} else if (c->type == C_ROCK) {
		g_meshTile = TX_ROCK; g_meshUVScale = 1;
		mesh_ellipsoid(m, v3(ctr.x, ctr.y + 0.2f, ctr.z), v3(1.0f + 0.2f * hsh(x, z, 1), 1.2f, 0.95f), 6, 4, 0xB0A8A0);
	}
	g_meshUVScale = 1;
	g_meshTile = TX_WHITE;
	bakeRange(m, t0, 0.9f);
	unfixLight();
}

static void grassTufts(Mesh* m, Cell* c, int x, int z) {
	// feine Halme: schmale Dreiecke mit Farbverlauf (dunkel unten, hell oben), leicht gebogen
	int n = hsh(x, z, 21) < 0.62f ? 1 + (int)(hsh(x, z, 22) * 2.4f) : 0;
	if (!n) return;
	fixLightAt(v3((x + 0.5f) * CS, c->lvl * LVLH + 0.4f, (z + 0.5f) * CS));
	float u, v; tile_uv(TX_WHITE, 0.5f, 0.5f, &u, &v);
	for (int i = 0; i < n; i++) {
		float fx = 0.15f + 0.7f * hsh(x * 3 + i, z, 23), fz = 0.15f + 0.7f * hsh(x, z * 3 + i, 24);
		float px = (x + fx) * CS, pz = (z + fz) * CS;
		float py = bilerp(c->c, fx, fz) - 0.02f;
		float dry = hsh(x + i, z, 27);
		int blades = 5 + (int)(hsh(x, z + i, 28) * 3);
		for (int k = 0; k < blades; k++) {
			float a = hsh(x * 7 + k, z * 5 + i, 25) * 2 * PI;
			float r0 = 0.05f + 0.1f * hsh(x + k, z + i, 29);
			float hgt = 0.22f + 0.3f * hsh(x + i * 3, z + k, 26);
			float w = 0.022f + 0.012f * hsh(k, x + z, 30);
			V3 base = v3(px + cosf(a) * r0, py, pz + sinf(a) * r0);
			V3 out = v3(cosf(a), 0, sinf(a));
			V3 side = v3(-sinf(a + 0.7f), 0, cosf(a + 0.7f));
			V3 tip = v3add(base, v3(out.x * hgt * 0.45f, hgt, out.z * hgt * 0.45f));
			V3 mid = v3add(base, v3(out.x * hgt * 0.12f, hgt * 0.55f, out.z * hgt * 0.12f));
			unsigned cb = col_mix(0x2A4418, 0x3A4A20, dry), cm = col_mix(0x4E7A2A, 0x7A7A3A, dry), ct = col_mix(0x9CC860, 0xC8C070, dry);
			float lr, lg, lb;
			bakeLight(base, v3(0, 1, 0), 1, &lr, &lg, &lb);
			unsigned B = col_rgb(colR(cb) * lr, colG(cb) * lg, colB(cb) * lb), M = col_rgb(colR(cm) * lr, colG(cm) * lg, colB(cm) * lb), T = col_rgb(colR(ct) * lr, colG(ct) * lg, colB(ct) * lb);
			V3 nn = v3(0, 1, 0);
			V3 b0 = v3sub(base, v3scale(side, w)), b1 = v3add(base, v3scale(side, w));
			V3 m0 = v3sub(mid, v3scale(side, w * 0.7f)), m1 = v3add(mid, v3scale(side, w * 0.7f));
			mesh_vert_uv(m, b0, nn, B, 1, u, v); mesh_vert_uv(m, b1, nn, B, 1, u, v); mesh_vert_uv(m, m1, nn, M, 1, u, v);
			mesh_vert_uv(m, b0, nn, B, 1, u, v); mesh_vert_uv(m, m1, nn, M, 1, u, v); mesh_vert_uv(m, m0, nn, M, 1, u, v);
			mesh_vert_uv(m, m0, nn, M, 1, u, v); mesh_vert_uv(m, m1, nn, M, 1, u, v); mesh_vert_uv(m, tip, nn, T, 1, u, v);
		}
	}
	unfixLight();
}


// ------------------------------------------------------------------ Details: Leisten, Treppen, Boegen, Fackeln, Deko je Gebiet
static void appendBaked(Mesh* m, Mesh* t, const M4* x, float ao) { int from = m->n; mesh_append(m, t, x, 0xFFFFFF); bakeRange(m, from, ao); }
static void appendGlow(Mesh* m, Mesh* t, const M4* x) { mesh_append(m, t, x, 0xFFFFFF); }

static int isFloorCell(const Cell* c) { return c->type == C_FLOOR || c->type == C_RAMP; }
static int plainFloor(const Cell* c) { return c->type == C_FLOOR && (c->ch == '.' || c->ch == ',' || c->ch == ';' || c->ch == ':' || c->ch == '_' || c->ch == '`' || c->ch == '-'); }

// Sockelleiste und Sims an einer Wandflaeche (Dungeon)
static void wallTrim(Mesh* m, float ax, float az, float bx, float bz, float b0, float b1, float t0, float t1, V3 n, unsigned tint, int tile) {
	float ao[4] = { 0.7f, 0.7f, 0.95f, 0.95f }, ao2[4] = { 1, 1, 1, 1 };
	float o = 0.08f, hb = 0.3f;
	V3 A = v3(ax + n.x * o, 0, az + n.z * o), B = v3(bx + n.x * o, 0, bz + n.z * o);
	quadB(m, v3(A.x, b0, A.z), v3(B.x, b1, B.z), v3(B.x, b1 + hb, B.z), v3(A.x, b0 + hb, A.z), n, ao, col_mul(tint, 0.85f), tile, 0, 0.15f);
	quadB(m, v3(ax, b0 + hb, az), v3(bx, b1 + hb, bz), v3(B.x, b1 + hb, B.z), v3(A.x, b0 + hb, A.z), v3(0, 1, 0), ao2, col_mul(tint, 0.9f), tile, 0, 0.05f);
	// Sims knapp unter der Mauerkrone
	float oc = 0.14f, c0 = t0 - 0.42f, c1 = t1 - 0.42f, h = 0.22f;
	V3 C = v3(ax + n.x * oc, 0, az + n.z * oc), D = v3(bx + n.x * oc, 0, bz + n.z * oc);
	quadB(m, v3(C.x, c0, C.z), v3(D.x, c1, D.z), v3(D.x, c1 + h, D.z), v3(C.x, c0 + h, C.z), n, ao2, col_mul(tint, 1.05f), tile, 0.3f, 0.42f);
	quadB(m, v3(ax, c0 + h, az), v3(bx, c1 + h, bz), v3(D.x, c1 + h, D.z), v3(C.x, c0 + h, C.z), v3(0, 1, 0), ao2, tint, tile, 0, 0.07f);
	float aoU[4] = { 0.6f, 0.6f, 0.6f, 0.6f };
	quadB(m, v3(ax, c0, az), v3(C.x, c0, C.z), v3(D.x, c1, D.z), v3(bx, c1, bz), v3(0, -1, 0), aoU, col_mul(tint, 0.7f), tile, 0, 0.07f);
}

// Treppe statt Rampe (Dungeon)
static void stairs(Mesh* m, Cell* c, int x, int z, int tile, unsigned alb) {
	float x0 = x * CS, z0 = z * CS;
	int alongX = fabsf(c->c[0] - c->c[1]) > 0.01f;
	float h0 = c->c[0], h1 = alongX ? c->c[1] : c->c[3];
	const int K = 4;
	float ao[4] = { 1, 1, 1, 1 }, aoR[4] = { 0.65f, 0.65f, 0.95f, 0.95f };
	float prevTop = 0;
	for (int j = 0; j < K; j++) {
		float s0 = (float)j / K, s1 = (float)(j + 1) / K;
		float top = h1 > h0 ? lerpf(h0, h1, s1) : lerpf(h0, h1, s0);
		V3 q[4];
		if (alongX) { q[0] = v3(x0 + s0 * CS, top, z0); q[1] = v3(x0 + s1 * CS, top, z0); q[2] = v3(x0 + s1 * CS, top, z0 + CS); q[3] = v3(x0 + s0 * CS, top, z0 + CS); }
		else { q[0] = v3(x0, top, z0 + s0 * CS); q[1] = v3(x0 + CS, top, z0 + s0 * CS); q[2] = v3(x0 + CS, top, z0 + s1 * CS); q[3] = v3(x0, top, z0 + s1 * CS); }
		quadB(m, q[3], q[2], q[1], q[0], v3(0, 1, 0), ao, col_mul(alb, 0.95f + 0.1f * (j & 1)), tile, 0, 0.25f);
		if (j > 0) {
			float lo = fminf(prevTop, top), hi = fmaxf(prevTop, top);
			float sb = s0;
			V3 nn = alongX ? v3(h1 > h0 ? -1 : 1, 0, 0) : v3(0, 0, h1 > h0 ? -1 : 1);
			if (alongX) quadB(m, v3(x0 + sb * CS, lo, z0), v3(x0 + sb * CS, lo, z0 + CS), v3(x0 + sb * CS, hi, z0 + CS), v3(x0 + sb * CS, hi, z0), nn, aoR, col_mul(alb, 0.8f), tile, 0, 0.15f);
			else quadB(m, v3(x0, lo, z0 + sb * CS), v3(x0 + CS, lo, z0 + sb * CS), v3(x0 + CS, hi, z0 + sb * CS), v3(x0, hi, z0 + sb * CS), nn, aoR, col_mul(alb, 0.8f), tile, 0, 0.15f);
		}
		prevTop = top;
	}
}

// Torbogen um Tueren, Gitter und Durchgaenge
static void archway(Mesh* m, Cell* c, int x, int z, const Theme* th) {
	int wallsX = lvl_is_solid(lvl_cell(x - 1, z)->type) && lvl_is_solid(lvl_cell(x + 1, z)->type);
	int wallsZ = lvl_is_solid(lvl_cell(x, z - 1)->type) && lvl_is_solid(lvl_cell(x, z + 1)->type);
	if (!wallsX && !wallsZ) return;
	Mesh t; mesh_init(&t);
	g_meshTile = th->outdoor ? TX_ROCK : th->wallTex; g_meshUVScale = 0.5f;
	unsigned col = col_mul(th->wallTint, 0.85f);
	float hgt = c->type == C_BOSSDOOR ? 4.3f : 3.6f;
	for (int sd = -1; sd <= 1; sd += 2) {
		mesh_box(&t, v3(sd * 1.0f - 0.22f, 0, -1.22f), v3(sd * 1.0f + 0.22f, hgt, 1.22f), col);
		mesh_box(&t, v3(sd * 1.0f - 0.3f, 0, -1.3f), v3(sd * 1.0f + 0.3f, 0.35f, 1.3f), col_mul(col, 0.9f));
	}
	mesh_box(&t, v3(-1.25f, hgt, -1.25f), v3(1.25f, hgt + 0.45f, 1.25f), col);
	mesh_box(&t, v3(-0.22f, hgt - 0.15f, -1.32f), v3(0.22f, hgt + 0.55f, 1.32f), col_mul(col, 1.1f));
	if (c->type == C_BOSSDOOR) {
		g_meshTile = TX_WHITE;
		for (int sd = -1; sd <= 1; sd += 2) mesh_ellipsoid(&t, v3(0, hgt + 0.2f, sd * 1.3f), v3(0.28f, 0.28f, 0.1f), 8, 5, 0xC8B898); // Schaedel
	}
	g_meshTile = TX_WHITE; g_meshUVScale = 1;
	V3 ctr = v3((x + 0.5f) * CS, c->lvl * LVLH, (z + 0.5f) * CS);
	M4 xf = m4trsY(ctr, wallsX ? 0 : PI / 2, 1);
	appendBaked(m, &t, &xf, 0.85f);
	mesh_free(&t);
}

static void collectSconces(void) {
	g_lv.nsconce = 0;
	if (g_lv.th->outdoor) return;
	const int ndx[4] = { 0, 1, 0, -1 }, ndz[4] = { -1, 0, 1, 0 };
	for (int z = 0; z < g_lv.h; z++)
		for (int x = 0; x < g_lv.w; x++) {
			Cell* c = lvl_cell(x, z);
			if (c->type != C_WALL) continue;
			for (int k = 0; k < 4; k++) {
				Cell* nb = lvl_cell(x + ndx[k], z + ndz[k]);
				if (!plainFloor(nb) || hsh(x * 4 + k, z, 61) > 0.16f) continue;
				V3 n = v3(ndx[k], 0, ndz[k]);
				V3 edge = v3((x + 0.5f) * CS + n.x * CS * 0.5f, nb->lvl * LVLH + 2.4f, (z + 0.5f) * CS + n.z * CS * 0.5f);
				V3 p = v3mad(edge, n, 0.32f);
				int close = 0;
				for (int i = 0; i < g_lv.nsconce; i++) if (distXZ(g_lv.sconce[i].p, p) < 7) close = 1;
				if (close || g_lv.nsconce >= 96) continue;
				g_lv.sconce[g_lv.nsconce].p = p; g_lv.sconce[g_lv.nsconce].n = n; g_lv.nsconce++;
			}
		}
	// Lichtstrahlen aus Ritzen in der Decke
	g_lv.nshaft = 0;
	for (int z = 1; z < g_lv.h - 1; z++)
		for (int x = 1; x < g_lv.w - 1; x++) {
			Cell* c = lvl_cell(x, z);
			if (!plainFloor(c) || hsh(x, z, 77) > 0.03f || g_lv.nshaft >= 24) continue;
			int open = 1;
			for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) if (!isFloorCell(lvl_cell(x + dx, z + dz))) open = 0;
			if (open) g_lv.shaft[g_lv.nshaft++] = v3((x + 0.5f) * CS, c->lvl * LVLH, (z + 0.5f) * CS);
		}
}

static void sconceModel(Mesh* m, V3 p, V3 n) {
	Mesh t; mesh_init(&t);
	fixLightAt(p);
	g_meshTile = TX_METAL;
	V3 wall = v3mad(p, n, -0.32f);
	mesh_capsule(&t, v3(wall.x, wall.y - 0.35f, wall.z), v3(p.x, p.y - 0.25f, p.z), 0.025f, 0.02f, 5, 0x3A3A40);
	mesh_box(&t, v3(wall.x - 0.08f, wall.y - 0.45f, wall.z - 0.08f), v3(wall.x + 0.08f, wall.y - 0.2f, wall.z + 0.08f), 0x4A4A50);
	float cp[] = { 0.03f, -0.25f, 0.09f, -0.12f, 0.11f, -0.02f };
	mesh_lathe(&t, p, cp, 3, 6, 1, 1, 0x505058);
	g_meshTile = TX_WOOD;
	mesh_capsule(&t, v3(p.x, p.y - 0.2f, p.z), v3(p.x, p.y + 0.02f, p.z), 0.035f, 0.03f, 5, 0x8A6040);
	g_meshTile = TX_WHITE;
	appendBaked(m, &t, NULL, 0.9f);
	mesh_free(&t);
	unfixLight();
}

// Deko je Gebiet auf einer Bodenzelle
static void decorCell(Mesh* m, Cell* c, int x, int z, const Theme* th) {
	if (!plainFloor(c)) return;
	const int ndx[4] = { 0, 1, 0, -1 }, ndz[4] = { -1, 0, 1, 0 };
	int wk = -1;
	for (int k = 0; k < 4; k++) { Cell* nb = lvl_cell(x + ndx[k], z + ndz[k]); if (nb->type == C_WALL && nb != &s_wallCell) { wk = k; break; } }
	float h1 = hsh(x, z, 101), h2 = hsh(x, z, 102), h3 = hsh(x, z, 103);
	float fy = c->lvl * LVLH;
	V3 ctr = v3((x + 0.5f) * CS, fy, (z + 0.5f) * CS);
	V3 wn = wk >= 0 ? v3(ndx[wk], 0, ndz[wk]) : v3(0, 0, 0);   // Richtung zur Wand
	V3 side = v3(-wn.z, 0, wn.x);
	V3 atWall = v3mad(ctr, wn, CS * 0.5f - 0.02f);               // Wandflaeche (Mitte der Kante)
	Mesh t; mesh_init(&t);
	int id = g_lv.id;
	fixLightAt(v3add(ctr, v3(0, 0.6f, 0)));
	if (id == MAP_FOREST || (id == MAP_OVER && c->ch == '.')) {
		if (id == MAP_FOREST && wk >= 0 && h1 < 0.5f) {
			// Ranken haengen von der Mauerkrone
			Cell* w = lvl_cell(x + ndx[wk], z + ndz[wk]);
			float top = w->c[0] - 0.2f;
			int ns = 2 + (int)(h2 * 3);
			for (int i = 0; i < ns; i++) {
				float off = (hsh(x + i, z, 104) - 0.5f) * 1.6f, len = 1.2f + hsh(x, z + i, 105) * (top - fy - 1.2f);
				V3 a = v3mad(v3mad(atWall, side, off), wn, -0.05f);
				float w2 = 0.22f;
				for (int sgt = 0; sgt < 3; sgt++) {
					float y0 = top - len * sgt / 3, y1 = top - len * (sgt + 1) / 3;
					V3 p0 = v3add(a, v3scale(side, -w2)), p1 = v3add(a, v3scale(side, w2));
					float ao[4] = { 0.8f, 0.8f, 0.8f, 0.8f };
					quadB(m, v3(p0.x, y1, p0.z), v3(p1.x, y1, p1.z), v3(p1.x, y0, p1.z), v3(p0.x, y0, p0.z), v3scale(wn, -1), ao, 0xC0E0A0, TX_LEAVES, 0, 1);
					w2 *= 0.85f;
				}
			}
		}
		if (id == MAP_FOREST && wk >= 0 && h2 < 0.12f) {
			g_meshTile = TX_BARK;
			for (int i = 0; i < 2; i++) {
				V3 a = v3mad(v3mad(atWall, side, (i - 1) * 0.5f), v3(0, 1, 0), 0.3f + i * 0.2f);
				V3 b = v3mad(v3mad(ctr, side, (i - 1) * 0.7f + (h3 - 0.5f)), wn, -0.3f);
				b.y = fy + 0.05f;
				mesh_capsule(&t, a, b, 0.09f, 0.03f, 4, 0x8A7050);
			}
			g_meshTile = TX_WHITE;
			appendBaked(m, &t, NULL, 0.8f); mesh_clear(&t);
		}
		if (h3 < (id == MAP_FOREST ? 0.035f : 0.02f)) {
			// Pilzgruppe (im Hain leuchtend)
			int glow = id == MAP_FOREST;
			for (int i = 0; i < 3; i++) {
				V3 b = v3add(ctr, v3((hsh(x + i, z, 106) - 0.5f) * 1.2f, 0, (hsh(x, z + i, 107) - 0.5f) * 1.2f));
				float s = 0.6f + 0.6f * hsh(x + i, z + i, 108);
				Mesh st; mesh_init(&st);
				mesh_cyl_y2(&st, b, 0.035f * s, 0.028f * s, 0.24f * s, 4, 0xE0D8C0, 0);
				appendBaked(m, &st, NULL, 0.9f); mesh_free(&st);
				mesh_ellipsoid(&t, v3add(b, v3(0, 0.24f * s, 0)), v3(0.13f * s, 0.07f * s, 0.13f * s), 6, 3, glow ? 0x70FFD0 : 0xC03028);
			}
			if (glow) appendGlow(m, &t, NULL); else appendBaked(m, &t, NULL, 1);
			mesh_clear(&t);
		}
		if (id == MAP_OVER && h1 < 0.06f) {
			// Blumen
			unsigned cols[4] = { 0xB0C8FF, 0xF0E080, 0xF4F0F0, 0xE0A0C0 };
			unsigned fc = cols[(int)(h2 * 4) & 3];
			for (int i = 0; i < 5; i++) {
				V3 b = v3add(ctr, v3((hsh(x + i, z, 109) - 0.5f) * 1.5f, 0, (hsh(x, z + i, 110) - 0.5f) * 1.5f));
				b.y = lvl_ground(b.x, b.z);
				float hgt = 0.2f + 0.15f * hsh(i, x, 111);
				Mesh st; mesh_init(&st);
				mesh_tri(&st, v3add(b, v3(-0.012f, 0, 0)), v3add(b, v3(0.012f, 0, 0)), v3add(b, v3(0, hgt, 0)), 0x508030);
				V3 hp = v3add(b, v3(0, hgt, 0));
				float a = i * 1.1f;
				V3 d1 = v3(cosf(a) * 0.07f, 0, sinf(a) * 0.07f), d2 = v3(-sinf(a) * 0.07f, 0, cosf(a) * 0.07f);
				mesh_quad(&st, v3sub(hp, d1), v3sub(hp, d2), v3add(hp, d1), v3add(hp, d2), fc);
				mesh_quad(&st, v3add(v3sub(hp, v3scale(d1, 0.35f)), v3(0, 0.005f, 0)), v3add(v3sub(hp, v3scale(d2, 0.35f)), v3(0, 0.005f, 0)), v3add(v3add(hp, v3scale(d1, 0.35f)), v3(0, 0.005f, 0)), v3add(v3add(hp, v3scale(d2, 0.35f)), v3(0, 0.005f, 0)), 0xF0C040);
				appendBaked(m, &st, NULL, 1); mesh_free(&st);
			}
		}
		if (id == MAP_OVER && (wk >= 0 || lvl_cell(x + 1, z)->type == C_TREE || lvl_cell(x, z + 1)->type == C_TREE) && h2 < 0.22f) {
			// Busch aus Blattkugeln
			g_meshTile = TX_LEAVES;
			V3 b = v3add(ctr, v3((h3 - 0.5f) * 0.8f, 0, (h1 - 0.5f) * 0.8f));
			b.y = lvl_ground(b.x, b.z);
			for (int i = 0; i < 3; i++) {
				float r = 0.45f + 0.25f * hsh(x + i, z, 112);
				mesh_ellipsoid(&t, v3add(b, v3((i - 1) * 0.4f, r * 0.7f, (hsh(i, z, 113) - 0.5f) * 0.4f)), v3(r, r * 0.85f, r), 6, 4, 0xA8D090);
			}
			g_meshTile = TX_WHITE;
			appendBaked(m, &t, NULL, 0.85f); mesh_clear(&t);
		}
	}
	if (id == MAP_CRYPT || id == MAP_TOWER) {
		if (wk >= 0 && h1 < (id == MAP_CRYPT ? 0.1f : 0.08f)) {
			// Kristallgruppe an der Wand (leuchtet)
			g_meshTile = TX_CRYSTAL;
			unsigned cc = id == MAP_CRYPT ? 0xA0D0FF : 0xD0A0FF;
			V3 b = v3mad(atWall, wn, -0.35f);
			b.y = fy;
			for (int i = 0; i < 4; i++) {
				float a = i * 1.3f + h2 * 5;
				V3 dir = v3norm(v3add(v3add(v3scale(wn, -0.4f), v3(0, 1, 0)), v3scale(side, sinf(a) * 0.6f)));
				float len = 0.5f + 0.8f * hsh(x + i, z, 114);
				V3 base = v3add(b, v3scale(side, (i - 2) * 0.18f));
				mesh_capsule(&t, base, v3mad(base, dir, len), 0.1f + 0.05f * (i & 1), 0.01f, 4, cc);
			}
			g_meshTile = TX_WHITE;
			appendGlow(m, &t, NULL); mesh_clear(&t);
		}
		if (h2 < 0.03f) {
			// Knochen und Schaedel
			V3 b = v3add(ctr, v3((h3 - 0.5f) * 1.2f, 0, (h1 - 0.5f) * 1.2f));
			mesh_ellipsoid(&t, v3add(b, v3(0, 0.1f, 0)), v3(0.1f, 0.1f, 0.11f), 5, 4, 0xD8D0B8);
			mesh_ellipsoid(&t, v3add(b, v3(0.02f, 0.1f, 0.08f)), v3(0.025f, 0.028f, 0.02f), 4, 3, 0x201810);
			mesh_ellipsoid(&t, v3add(b, v3(-0.04f, 0.1f, 0.08f)), v3(0.025f, 0.028f, 0.02f), 4, 3, 0x201810);
			for (int i = 0; i < 3; i++) { float a = i * 2.1f + h2 * 7; mesh_capsule(&t, v3add(b, v3(cosf(a) * 0.15f, 0.03f, sinf(a) * 0.15f)), v3add(b, v3(cosf(a) * 0.5f, 0.03f, sinf(a) * 0.45f)), 0.025f, 0.02f, 4, 0xD0C8B0); }
			appendBaked(m, &t, NULL, 0.9f); mesh_clear(&t);
		}
		if (id == MAP_CRYPT && h3 < 0.03f) {
			// Urne
			g_meshTile = TX_DIRT;
			float up[] = { 0.12f, 0, 0.22f, 0.15f, 0.25f, 0.35f, 0.16f, 0.6f, 0.12f, 0.7f, 0.15f, 0.75f };
			mesh_lathe(&t, ctr, up, 6, 8, 1, 1, 0x8090A8);
			g_meshTile = TX_WHITE;
			appendBaked(m, &t, NULL, 0.9f); mesh_clear(&t);
		}
	}
	if (id == MAP_ASH || c->ch == '`') {
		if (id == MAP_ASH && wk >= 0 && h1 < 0.12f) {
			// Kette haengt von der Mauerkrone
			Cell* w = lvl_cell(x + ndx[wk], z + ndz[wk]);
			float top = w->c[0] - 0.1f, len = 1.5f + 2.0f * h2;
			V3 a = v3mad(v3mad(atWall, side, (h3 - 0.5f) * 1.4f), wn, -0.12f);
			g_meshTile = TX_METAL;
			int links = (int)(len / 0.16f);
			for (int i = 0; i < links; i++) {
				float y = top - i * 0.16f;
				V3 o = (i & 1) ? v3scale(side, 0.045f) : v3scale(wn, 0.045f);
				V3 th = (i & 1) ? v3scale(wn, 0.012f) : v3scale(side, 0.012f);
				V3 mn = v3(a.x - fabsf(o.x) - fabsf(th.x), y - 0.15f, a.z - fabsf(o.z) - fabsf(th.z));
				V3 mx = v3(a.x + fabsf(o.x) + fabsf(th.x), y, a.z + fabsf(o.z) + fabsf(th.z));
				mesh_box(&t, mn, mx, 0x48484E);
			}
			g_meshTile = TX_WHITE;
			appendBaked(m, &t, NULL, 0.9f); mesh_clear(&t);
		}
		if (h2 < (id == MAP_ASH ? 0.2f : 0.08f)) {
			// gluehende Risse im Boden
			V3 p = v3add(ctr, v3((h3 - 0.5f) * 1.0f, 0, (h1 - 0.5f) * 1.0f));
			float a = h2 * 40;
			for (int i = 0; i < 4; i++) {
				V3 q = v3add(p, v3(cosf(a) * 0.35f, 0, sinf(a) * 0.35f));
				p.y = lvl_ground(p.x, p.z) + 0.02f; q.y = lvl_ground(q.x, q.z) + 0.02f;
				V3 sd = v3scale(v3norm(v3(-(q.z - p.z), 0, q.x - p.x)), 0.035f);
				mesh_vert(&t, v3sub(p, sd), v3(0, 1, 0), 0xFF7020, 1); mesh_vert(&t, v3add(p, sd), v3(0, 1, 0), 0xFF7020, 1); mesh_vert(&t, v3add(q, sd), v3(0, 1, 0), 0xFFA040, 1);
				mesh_vert(&t, v3sub(p, sd), v3(0, 1, 0), 0xFF7020, 1); mesh_vert(&t, v3add(q, sd), v3(0, 1, 0), 0xFFA040, 1); mesh_vert(&t, v3sub(q, sd), v3(0, 1, 0), 0xFFA040, 1);
				p = q; a += (hsh(i, x + z, 115) - 0.5f) * 2.0f;
			}
			appendGlow(m, &t, NULL); mesh_clear(&t);
		}
		if (h3 < 0.06f) {
			g_meshTile = TX_ROCK;
			for (int i = 0; i < 4; i++) {
				V3 b = v3add(ctr, v3((hsh(x + i, z, 116) - 0.5f) * 1.5f, 0.08f, (hsh(x, z + i, 117) - 0.5f) * 1.5f));
				float r = 0.1f + 0.15f * hsh(i, x, 118);
				mesh_ellipsoid(&t, b, v3(r, r * 0.7f, r * 1.1f), 4, 3, 0x8A8078);
			}
			g_meshTile = TX_WHITE;
			appendBaked(m, &t, NULL, 0.8f); mesh_clear(&t);
		}
	}
	if (id == MAP_OVER && c->ch == '.' && h3 > 0.97f) {
		g_meshTile = TX_ROCK;
		for (int i = 0; i < 3; i++) {
			V3 b = v3add(ctr, v3((hsh(x + i, z, 119) - 0.5f) * 1.4f, 0, (hsh(x, z + i, 120) - 0.5f) * 1.4f));
			b.y = lvl_ground(b.x, b.z) + 0.05f;
			float r = 0.12f + 0.2f * hsh(i, z, 121);
			mesh_ellipsoid(&t, b, v3(r * 1.2f, r * 0.7f, r), 5, 3, 0xA09888);
		}
		g_meshTile = TX_WHITE;
		appendBaked(m, &t, NULL, 0.85f); mesh_clear(&t);
	}
	mesh_free(&t);
	g_meshTile = TX_WHITE; g_meshUVScale = 1;
	unfixLight();
}

static void buildChunk(int chx, int chz) {
	Mesh* m = &g_lv.chunk[chz * NCH + chx];
	Mesh* dm = &g_lv.detail[chz * NCH + chx];
	mesh_init(dm);
	Mesh* wm = &g_lv.water[chz * NCH + chx];
	Mesh* lm = &g_lv.lava[chz * NCH + chx];
	mesh_init(m); mesh_init(wm); mesh_init(lm);
	wm->tex = 2; lm->tex = 1;
	const Theme* th = g_lv.th;
	for (int z = chz * CHUNK; z < (chz + 1) * CHUNK && z < g_lv.h; z++)
		for (int x = chx * CHUNK; x < (chx + 1) * CHUNK && x < g_lv.w; x++) {
			Cell* c = lvl_cell(x, z);
			float x0 = x * CS, x1 = x0 + CS, z0 = z * CS, z1 = z0 + CS;
			V3 p[4] = { v3(x0, c->c[0], z0), v3(x1, c->c[1], z0), v3(x1, c->c[2], z1), v3(x0, c->c[3], z1) };
			const int ex[4][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 } }; // Kanten: -z, +x, +z, -x
			const int ndx[4] = { 0, 1, 0, -1 }, ndz[4] = { -1, 0, 1, 0 };
			// Kante k des Nachbarn: gegenueberliegende Ecken
			const int opp[4][2] = { { 3, 2 }, { 0, 3 }, { 1, 0 }, { 2, 1 } };
			if (c->type == C_WALL) {
				int tile = th->wallTex;
				float ao[4] = { 1, 1, 1, 1 };
				unsigned tint = varTint(th->wallTint, x, z, 0.12f);
				quadB(m, p[3], p[2], p[1], p[0], v3(0, 1, 0), ao, tint, th->outdoor ? TX_ROCK : tile, 0, 1);
				for (int k = 0; k < 4; k++) {
					Cell* nb = lvl_cell(x + ndx[k], z + ndz[k]);
					if (nb == &s_wallCell) continue;
					float b0, b1;
					if (nb->type == C_WALL) {
						b0 = nb->c[opp[k][1]]; b1 = nb->c[opp[k][0]];
						if (b0 >= p[ex[k][0]].y && b1 >= p[ex[k][1]].y) continue;
					} else if (nb->type == C_PIT) { b0 = b1 = -12; }
					else { b0 = nb->c[opp[k][1]]; b1 = nb->c[opp[k][0]]; if (lvl_is_solid(nb->type)) b0 = b1 = nb->lvl * LVLH; }
					V3 a = p[ex[k][0]], b = p[ex[k][1]];
					wallFace(m, a.x, a.z, b.x, b.z, b0, b1, a.y, b.y, v3(ndx[k], 0, ndz[k]), tint, tile, nb->type != C_PIT);
					if (!th->outdoor && isFloorCell(nb) && a.y - b0 > 1.5f) wallTrim(m, a.x, a.z, b.x, b.z, b0, b1, a.y, b.y, v3(ndx[k], 0, ndz[k]), tint, tile);
				}
				continue;
			}
			if (c->type == C_PIT) continue;
			// Boden
			int tile = th->floorTex;
			unsigned alb = th->floorTint;
			if (c->ch == '-') tile = th->pathTex;
			else if (c->ch == '`') tile = TX_ASH;
			else if (c->lvl > 0 && c->type == C_FLOOR) tile = th->raisedTex;
			if (c->type == C_RAMP) tile = th->outdoor ? th->pathTex : th->raisedTex;
			if (c->type == C_WARP) alb = col_mul(alb, 0.6f);
			alb = varTint(alb, x, z, 0.16f);
			float ao[4];
			const int cco[4][2] = { { x, z }, { x + 1, z }, { x + 1, z + 1 }, { x, z + 1 } };
			for (int k = 0; k < 4; k++) {
				int cnt = 0;
				float h = c->c[k];
				for (int dz = -1; dz <= 0; dz++) for (int dx = -1; dx <= 0; dx++) cnt += blocksAO(cco[k][0] + dx, cco[k][1] + dz, h);
				ao[k] = 1 - 0.2f * cnt;
			}
			V3 n = v3norm(v3cross(v3sub(p[3], p[0]), v3sub(p[1], p[0])));
			if (c->type == C_WATER || c->type == C_LAVA) {
				Mesh* tm = c->type == C_WATER ? wm : lm;
				float ao1[4] = { 1, 1, 1, 1 };
				if (c->type == C_LAVA) {
					// unbeleuchtet, leuchtet selbst; Welt-UV fuer fliessende Textur
					const int idx[6] = { 0, 1, 2, 0, 2, 3 };
					for (int i = 0; i < 6; i++) mesh_vert_uv(tm, p[idx[i]], v3(0, 1, 0), 0xFFFFFF, 1, p[idx[i]].x / 5.0f, p[idx[i]].z / 5.0f);
				} else {
					const int idx[6] = { 0, 1, 2, 0, 2, 3 };
					for (int i = 0; i < 6; i++) {
						float r, gg, b;
						bakeLight(p[idx[i]], v3(0, 1, 0), 1, &r, &gg, &b);
						mesh_vert_uv(tm, p[idx[i]], v3(0, 1, 0), col_rgb(0.75f * r + 0.15f, 0.85f * gg + 0.15f, 0.9f * b + 0.18f), 1, p[idx[i]].x / 6.0f, p[idx[i]].z / 6.0f);
					}
				}
				// Becken-Grund unter Wasser
				if (c->type == C_WATER) {
					V3 q[4]; for (int k = 0; k < 4; k++) q[k] = v3(p[k].x, p[k].y - 1.0f, p[k].z);
					quadB(m, q[0], q[1], q[2], q[3], v3(0, 1, 0), ao1, 0x506050, TX_DIRT, 0, 1);
				}
			} else {
				if (!th->outdoor && c->type == C_RAMP) stairs(m, c, x, z, tile, alb);
				else quadB(m, p[0], p[1], p[2], p[3], n, ao, alb, tile, 0, 1);
				if (th->outdoor && c->type == C_FLOOR && c->ch == '.' && tile == TX_GRASS) grassTufts(dm, c, x, z);
				decorCell(dm, c, x, z, th);
				if (c->type == C_DOOR || c->type == C_BOSSDOOR || c->type == C_GATE || c->type == C_SEALGATE || (c->type == C_WARP && !th->outdoor)) archway(m, c, x, z, th);
			}
			// Stufenkanten zu tieferen Nachbarn (Klippen, Gruben)
			for (int k = 0; k < 4; k++) {
				Cell* nb = lvl_cell(x + ndx[k], z + ndz[k]);
				if (nb->type == C_WALL || nb == &s_wallCell) continue;
				float b0, b1;
				if (nb->type == C_PIT) b0 = b1 = c->lvl * LVLH - 14;
				else if (lvl_is_solid(nb->type)) { b0 = b1 = nb->lvl * LVLH; }
				else { b0 = nb->c[opp[k][1]]; b1 = nb->c[opp[k][0]]; }
				if (c->type == C_WATER) { b0 -= 1; b1 -= 1; }
				V3 a = p[ex[k][0]], b = p[ex[k][1]];
				if (a.y > b0 + 0.05f || b.y > b1 + 0.05f) {
					int wt = th->outdoor ? TX_ROCK : th->wallTex;
					Mesh* tgt = (c->type == C_LAVA) ? m : m;
					wallFace(tgt, a.x, a.z, b.x, b.z, fminf(b0, a.y), fminf(b1, b.y), a.y, b.y, v3(ndx[k], 0, ndz[k]), varTint(th->wallTint, x, z, 0.1f), wt, nb->type != C_PIT);
				}
			}
			if (c->ch == 'T' || c->ch == 'g' || c->ch == 'R') propModel(m, c, x, z);
		}
	// Wandfackeln dieses Chunks
	for (int i = 0; i < g_lv.nsconce; i++) {
		int cx = lvl_cx(g_lv.sconce[i].p.x), cz = lvl_cx(g_lv.sconce[i].p.z);
		if (cx / CHUNK == chx && cz / CHUNK == chz) sconceModel(dm, g_lv.sconce[i].p, g_lv.sconce[i].n);
	}
	mesh_bounds(m); mesh_bounds(wm); mesh_bounds(lm); mesh_bounds(dm);
	gfx_upload(m); gfx_upload(wm); gfx_upload(lm); gfx_upload(dm);
}

static void addLight(V3 p, float r, unsigned col, float k) {
	if (g_lv.nlights >= MAX_LIGHTS) return;
	Light* L = &g_lv.lights[g_lv.nlights++];
	L->p = p; L->r = r; L->cr = colR(col) * k; L->cg = colG(col) * k; L->cb = colB(col) * k;
}

static void collectLights(void) {
	g_lv.nlights = 0;
	for (int i = 0; i < g_lv.nsconce; i++) {
		unsigned col = g_lv.id == MAP_CRYPT ? 0x90B8FF : (g_lv.id == MAP_TOWER ? 0xB080FF : (g_lv.id == MAP_ASH ? 0xFF8A40 : 0xFFB060));
		addLight(v3add(g_lv.sconce[i].p, v3(0, 0.3f, 0)), 8.0f, col, 1.05f);
	}
	for (int z = 0; z < g_lv.h; z++)
		for (int x = 0; x < g_lv.w; x++) {
			Cell* c = lvl_cell(x, z);
			V3 ctr = v3((x + 0.5f) * CS, c->lvl * LVLH, (z + 0.5f) * CS);
			switch (c->ch) {
			case 't': addLight(v3(ctr.x, ctr.y + 1.8f, ctr.z), g_lv.id == MAP_TOWER ? 11.0f : 10.0f, g_lv.id == MAP_TOWER ? 0xB070FF : 0xFF9A40, 1.3f); break;
			case 'S': addLight(v3(ctr.x, ctr.y + 1.5f, ctr.z), 10.0f, 0xFFC870, 1.1f); break;
			case '>': addLight(v3(ctr.x, ctr.y + 1.2f, ctr.z), 5.0f, 0x8090FF, 0.4f); break;
			case 'B': addLight(v3(ctr.x, ctr.y + 2.5f, ctr.z), 7.0f, 0xC03030, 0.8f); break;
			case 'c': addLight(v3(ctr.x, ctr.y + 1.2f, ctr.z), 5.0f, 0x60A0FF, 0.6f); break;
			case '^': if (((x + z) & 1) == 0 && ((x / 2 + z) % 3) == 0) addLight(v3(ctr.x, ctr.y + 0.5f, ctr.z), 7.5f, 0xFF5010, 1.1f); break;
			}
		}
}

void lvl_unload(void) {
	if (!g_lv.built) return;
	for (int i = 0; i < NCH * NCH; i++) {
		gfx_release(&g_lv.chunk[i]); gfx_release(&g_lv.water[i]); gfx_release(&g_lv.lava[i]); gfx_release(&g_lv.detail[i]);
		mesh_free(&g_lv.chunk[i]); mesh_free(&g_lv.water[i]); mesh_free(&g_lv.lava[i]); mesh_free(&g_lv.detail[i]);
	}
	g_lv.built = 0;
}

void (*g_lvlProgress)(float) = 0;

void lvl_load(int mapId) {
	if (g_lv.built && g_lv.id == mapId) {
		// gleiche Karte: Meshes behalten, nur das Raster neu (Tueren, Bloecke ... kommen aus dem Spielstand)
		parse(g_lv.def);
		computeHeights();
		return;
	}
	lvl_unload();
	g_lv.id = mapId;
	g_lv.def = &g_maps[mapId];
	g_lv.th = &g_themes[g_lv.def->theme];
	const Theme* th = g_lv.th;
	s_sunDir = v3norm(v3(th->sunX, th->sunY, th->sunZ));
	s_ambR = colR(th->ambient); s_ambG = colG(th->ambient); s_ambB = colB(th->ambient);
	s_sunR = colR(th->sun); s_sunG = colG(th->sun); s_sunB = colB(th->sun);
	parse(g_lv.def);
	computeHeights();
	collectSconces();
	collectLights();
	s_cache = (BakeEntry*)calloc(BAKE_CACHE, sizeof(BakeEntry));
	if (s_cache) for (int i = 0; i < BAKE_CACHE; i++) s_cache[i].kn = -1;
	int rows = (g_lv.h + CHUNK - 1) / CHUNK;
	for (int cz = 0; cz < NCH; cz++) {
		for (int cx = 0; cx < NCH; cx++) {
			if (cx * CHUNK >= g_lv.w || cz * CHUNK >= g_lv.h) { mesh_init(&g_lv.chunk[cz * NCH + cx]); mesh_init(&g_lv.water[cz * NCH + cx]); mesh_init(&g_lv.lava[cz * NCH + cx]); mesh_init(&g_lv.detail[cz * NCH + cx]); continue; }
			buildChunk(cx, cz);
		}
		if (g_lvlProgress && cz < rows) g_lvlProgress((float)(cz + 1) / rows);
	}
	free(s_cache); s_cache = NULL;
	g_lv.built = 1;
}
