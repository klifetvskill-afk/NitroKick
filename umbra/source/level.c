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

static int occluded(V3 a, V3 b) {
	V3 d = v3sub(b, a);
	float len = v3len(d);
	int steps = (int)(len / 0.6f);
	for (int i = 1; i < steps; i++) {
		V3 q = v3mad(a, d, (float)i / steps);
		int cx = lvl_cx(q.x), cz = lvl_cx(q.z);
		Cell* c = lvl_cell(cx, cz);
		if (c->type == C_FLOOR || c->type == C_RAMP) { if (q.y < lvl_ground(q.x, q.z) - 0.05f) return 1; continue; }
		if (q.y < cellTop(cx, cz)) return 1;
	}
	return 0;
}

static void bakeLight(V3 p, V3 n, float ao, float* lr, float* lg, float* lb) {
	float r = s_ambR * ao, g = s_ambG * ao, b = s_ambB * ao;
	float nd = v3dot(n, s_sunDir);
	if (nd > 0 && (s_sunR + s_sunG + s_sunB) > 0) {
		V3 a = v3mad(p, n, 0.15f);
		V3 e = v3mad(a, s_sunDir, 26);
		float sh = occluded(a, e) ? 0.15f : 1;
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
	bakeLight(v3add(p, v3(0, 1, 0)), v3norm(v3(s_sunDir.x, 0.6f, s_sunDir.z)), 1, &r, &g, &b);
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
	float s = 0.85f + 0.4f * hsh(x, z, 3);
	float ang = hsh(x, z, 4) * PI;
	float amb = 0.75f;
	unsigned bark = col_mul(0xD8C8B8, 0.9f);
	float trunkH = 3.2f * s;
	// Stamm (leicht verjuengt, Licht grob: Umgebung)
	int t0 = m->n;
	g_meshTile = TX_BARK; g_meshUVScale = 1;
	mesh_cyl_y2(m, c, 0.34f * s, 0.2f * s, trunkH, 6, bark, 0);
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
	if (dead) { g_meshTile = TX_WHITE; return; }
	// Krone: gekreuzte, alpha-getestete Blattflaechen in drei Etagen
	g_meshTile = TX_LEAVES;
	for (int lvl = 0; lvl < 3; lvl++) {
		float y0 = c.y + trunkH * 0.55f + lvl * 1.1f * s, rad = (2.3f - lvl * 0.55f) * s;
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
}

static void grassTufts(Mesh* m, Cell* c, int x, int z) {
	int n = hsh(x, z, 21) < 0.55f ? 1 + (int)(hsh(x, z, 22) * 3) : 0;
	for (int i = 0; i < n; i++) {
		float fx = 0.2f + 0.6f * hsh(x * 3 + i, z, 23), fz = 0.2f + 0.6f * hsh(x, z * 3 + i, 24);
		float px = (x + fx) * CS, pz = (z + fz) * CS;
		float py = bilerp(c->c, fx, fz);
		float a = hsh(x + i, z, 25) * PI, s = 0.5f + 0.35f * hsh(x, z + i, 26);
		for (int k = 0; k < 2; k++) {
			float aa = a + k * PI / 2, dx = cosf(aa) * s, dz = sinf(aa) * s;
			V3 p0 = v3(px - dx, py - 0.05f, pz - dz), p1 = v3(px + dx, py - 0.05f, pz + dz);
			V3 p2 = v3(p1.x, py + s * 0.9f, p1.z), p3 = v3(p0.x, py + s * 0.9f, p0.z);
			float ao[4] = { 0.6f, 0.6f, 1, 1 };
			quadB(m, p0, p1, p2, p3, v3(0, 1, 0), ao, 0xB8E090, TX_LEAVES, 0, 0.5f);
		}
	}
}

static void buildChunk(int chx, int chz) {
	Mesh* m = &g_lv.chunk[chz * NCH + chx];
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
				quadB(m, p[0], p[1], p[2], p[3], n, ao, alb, tile, 0, 1);
				if (th->outdoor && c->type == C_FLOOR && c->ch == '.' && tile == TX_GRASS) grassTufts(m, c, x, z);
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
	mesh_bounds(m); mesh_bounds(wm); mesh_bounds(lm);
	gfx_upload(m); gfx_upload(wm); gfx_upload(lm);
}

static void addLight(V3 p, float r, unsigned col, float k) {
	if (g_lv.nlights >= MAX_LIGHTS) return;
	Light* L = &g_lv.lights[g_lv.nlights++];
	L->p = p; L->r = r; L->cr = colR(col) * k; L->cg = colG(col) * k; L->cb = colB(col) * k;
}

static void collectLights(void) {
	g_lv.nlights = 0;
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
		gfx_release(&g_lv.chunk[i]); gfx_release(&g_lv.water[i]); gfx_release(&g_lv.lava[i]);
		mesh_free(&g_lv.chunk[i]); mesh_free(&g_lv.water[i]); mesh_free(&g_lv.lava[i]);
	}
	g_lv.built = 0;
}

void lvl_load(int mapId) {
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
	collectLights();
	for (int cz = 0; cz < NCH; cz++)
		for (int cx = 0; cx < NCH; cx++) {
			if (cx * CHUNK >= g_lv.w || cz * CHUNK >= g_lv.h) { mesh_init(&g_lv.chunk[cz * NCH + cx]); mesh_init(&g_lv.water[cz * NCH + cx]); mesh_init(&g_lv.lava[cz * NCH + cx]); continue; }
			buildChunk(cx, cz);
		}
	g_lv.built = 1;
}
