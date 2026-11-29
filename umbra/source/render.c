// 3D-Darstellung: Himmel, Level, Objekte, Figuren mit Posen, Geschosse, Partikel, Schwertspuren
#include "render.h"
#include "gfx.h"
#include "anim.h"
#include <string.h>

static M4 s_view;
static V3 s_eye, s_right, s_up, s_fwd;
static float s_fov = 58;
#define DETAIL_DIST 30.0f

#define MAXDYN 3000
static Vtx s_dyn[MAXDYN];
static int s_ndyn;

// --------------------------------------------------------------------- Hilfen
static void dv(V3 p, unsigned col, float a, float u, float v) {
	if (s_ndyn >= MAXDYN) return;
	Vtx* o = &s_dyn[s_ndyn++];
	o->x = p.x; o->y = p.y; o->z = p.z; o->nx = 0; o->ny = 1; o->nz = 0;
	o->r = colR(col); o->g = colG(col); o->b = colB(col); o->a = a; o->u = u; o->v = v;
}
static void dquad(V3 a, V3 b, V3 c, V3 d, unsigned col, float aa, float ab, float ac, float ad) {
	float u, v; tile_uv(TX_WHITE, 0.5f, 0.5f, &u, &v);
	dv(a, col, aa, u, v); dv(b, col, ab, u, v); dv(c, col, ac, u, v);
	dv(a, col, aa, u, v); dv(c, col, ac, u, v); dv(d, col, ad, u, v);
}
static void flush(int mode) {
	if (!s_ndyn) return;
	gfx_mode(mode);
	gfx_draw_verts(s_dyn, s_ndyn, 0xFFFFFF, 1);
	s_ndyn = 0;
}
// weiches, rundes Partikel aus 6 Dreiecken (Mitte hell, Rand transparent)
static void billboard(V3 p, float s, unsigned col, float a) {
	float u, v; tile_uv(TX_WHITE, 0.5f, 0.5f, &u, &v);
	for (int i = 0; i < 6; i++) {
		float a0 = i * PI / 3, a1 = (i + 1) * PI / 3;
		V3 p0 = v3add(p, v3add(v3scale(s_right, cosf(a0) * s), v3scale(s_up, sinf(a0) * s)));
		V3 p1 = v3add(p, v3add(v3scale(s_right, cosf(a1) * s), v3scale(s_up, sinf(a1) * s)));
		dv(p, col, a, u, v); dv(p0, col, 0, u, v); dv(p1, col, 0, u, v);
	}
}

int render_project(V3 p, float* sx, float* sy) {
	V3 v = m4point(&s_view, p);
	if (v.z > -0.3f) return 0;
	float f = 1.0f / tanf(s_fov * PI / 360.0f), a = 400.0f / 240.0f;
	float x = f / a * v.x / -v.z, y = f * v.y / -v.z;
	*sx = (x * 0.5f + 0.5f) * 400; *sy = (1 - (y * 0.5f + 0.5f)) * 240;
	return *sx > -50 && *sx < 450 && *sy > -50 && *sy < 290;
}

static int visible(V3 c, float r, float maxd) {
	V3 v = m4point(&s_view, c);
	if (v.z > r) return 0;
	if (-v.z > maxd + r) return 0;
	float f = 1.0f / tanf(s_fov * PI / 360.0f), a = 400.0f / 240.0f;
	// Seitenebenen (grob, mit Radius)
	float hx = atanf(a / f), hy = atanf(1 / f);
	if (v.x * cosf(hx) + v.z * sinf(hx) > r) return 0;
	if (-v.x * cosf(hx) + v.z * sinf(hx) > r) return 0;
	if (v.y * cosf(hy) + v.z * sinf(hy) > r) return 0;
	if (-v.y * cosf(hy) + v.z * sinf(hy) > r) return 0;
	return 1;
}

// --------------------------------------------------------------------- Himmel
static void drawSky(const Theme* th) {
	float u, v; tile_uv(TX_WHITE, 0.5f, 0.5f, &u, &v);
	float R = 150;
	for (int j = 0; j < 5; j++) {
		float t0 = -0.25f + j * 0.37f, t1 = t0 + 0.37f;
		if (t1 > PI / 2) t1 = PI / 2;
		float k0 = clampf((sinf(t0) + 0.15f) / 0.9f, 0, 1), k1 = clampf((sinf(t1) + 0.15f) / 0.9f, 0, 1);
		unsigned c0 = col_mix(th->skyBot, th->skyTop, sqrtf(k0)), c1 = col_mix(th->skyBot, th->skyTop, sqrtf(k1));
		for (int i = 0; i < 16; i++) {
			float a0 = i * 2 * PI / 16, a1 = (i + 1) * 2 * PI / 16;
			V3 p00 = v3add(s_eye, v3(cosf(a0) * cosf(t0) * R, sinf(t0) * R, sinf(a0) * cosf(t0) * R));
			V3 p10 = v3add(s_eye, v3(cosf(a1) * cosf(t0) * R, sinf(t0) * R, sinf(a1) * cosf(t0) * R));
			V3 p01 = v3add(s_eye, v3(cosf(a0) * cosf(t1) * R, sinf(t1) * R, sinf(a0) * cosf(t1) * R));
			V3 p11 = v3add(s_eye, v3(cosf(a1) * cosf(t1) * R, sinf(t1) * R, sinf(a1) * cosf(t1) * R));
			dv(p00, c0, 1, u, v); dv(p10, c0, 1, u, v); dv(p11, c1, 1, u, v);
			dv(p00, c0, 1, u, v); dv(p11, c1, 1, u, v); dv(p01, c1, 1, u, v);
		}
	}
	flush(GM_OPAQUE);
	// Finsternis: schwarze Sonne mit Korona
	V3 sd = v3norm(v3(th->sunX, th->sunY + 0.25f, th->sunZ));
	V3 c = v3add(s_eye, v3scale(sd, 120));
	float t = g.time;
	for (int i = 0; i < 28; i++) {
		float a0 = i * 2 * PI / 28, a1 = (i + 1) * 2 * PI / 28;
		float w0 = 1.9f + 0.35f * sinf(a0 * 5 + t * 0.6f), w1 = 1.9f + 0.35f * sinf(a1 * 5 + t * 0.6f);
		V3 i0 = v3add(c, v3add(v3scale(s_right, cosf(a0) * 9), v3scale(s_up, sinf(a0) * 9)));
		V3 i1 = v3add(c, v3add(v3scale(s_right, cosf(a1) * 9), v3scale(s_up, sinf(a1) * 9)));
		V3 o0 = v3add(c, v3add(v3scale(s_right, cosf(a0) * 9 * w0), v3scale(s_up, sinf(a0) * 9 * w0)));
		V3 o1 = v3add(c, v3add(v3scale(s_right, cosf(a1) * 9 * w1), v3scale(s_up, sinf(a1) * 9 * w1)));
		dv(i0, 0xFFD8A0, 0.9f, u, v); dv(i1, 0xFFD8A0, 0.9f, u, v); dv(o1, 0xFF6020, 0, u, v);
		dv(i0, 0xFFD8A0, 0.9f, u, v); dv(o1, 0xFF6020, 0, u, v); dv(o0, 0xFF6020, 0, u, v);
	}
	flush(GM_ADD);
	for (int i = 0; i < 28; i++) {
		float a0 = i * 2 * PI / 28, a1 = (i + 1) * 2 * PI / 28;
		dv(c, 0x06040A, 1, u, v);
		dv(v3add(c, v3add(v3scale(s_right, cosf(a0) * 9.2f), v3scale(s_up, sinf(a0) * 9.2f))), 0x06040A, 1, u, v);
		dv(v3add(c, v3add(v3scale(s_right, cosf(a1) * 9.2f), v3scale(s_up, sinf(a1) * 9.2f))), 0x06040A, 1, u, v);
	}
	flush(GM_OPAQUE);
}

// --------------------------------------------------------------------- Objekte
static unsigned objLight(V3 p) { return lvl_light_at(p); }

// Flamme aus weichen, flackernden Lichtkugeln (wirkt aus jedem Winkel rund)
static void flameAt(V3 base, float size, int seed, int cold) {
	float t = g.time * 1.0f + seed * 0.37f;
	for (int k = 0; k < 6; k++) {
		float u = k / 6.0f;
		float h = (0.06f + u * 0.62f) * size;
		float r = (0.3f * (1 - u * 0.75f) + 0.04f * sinf(t * 17 + k * 2.1f)) * size;
		V3 p = v3add(base, v3(sinf(t * 7 + k * 1.3f) * 0.05f * size * u, h, cosf(t * 6 + k) * 0.05f * size * u));
		unsigned c = cold ? col_mix(0xC0D0FF, 0x6040FF, u) : (u < 0.3f ? col_mix(0xFFF4C0, 0xFFC050, u / 0.3f) : col_mix(0xFFB040, 0xFF4010, (u - 0.3f) / 0.7f));
		billboard(p, r, c, 0.85f - u * 0.45f);
	}
	// Funkenflug
	float e = fmodf(t * 1.3f, 1.0f);
	billboard(v3add(base, v3(sinf(seed + floorf(t * 1.3f)) * 0.2f * size, (0.5f + e * 1.2f) * size, cosf(seed * 3 + floorf(t * 1.3f)) * 0.2f * size)), 0.04f * size, cold ? 0xA080FF : 0xFFB060, 1 - e);
}

static int openSide(int cx, int cz) {
	const int dx[4] = { 0, 1, 0, -1 }, dz[4] = { 1, 0, -1, 0 };
	for (int k = 0; k < 4; k++) if (lvl_is_floorlike(lvl_cell(cx + dx[k], cz + dz[k])->type)) return k;
	return 0;
}

static void drawSconces(void) {
	int cold = g_lv.id == MAP_CRYPT || g_lv.id == MAP_TOWER;
	for (int i = 0; i < g_lv.nsconce; i++) {
		V3 p = g_lv.sconce[i].p;
		if (distXZ(p, s_eye) > g_lv.th->fogEnd || !visible(p, 1, g_lv.th->fogEnd)) continue;
		flameAt(v3add(p, v3(0, 0.04f, 0)), 0.55f, i * 13, cold);
		billboard(v3add(p, v3(0, 0.3f, 0)), 1.1f, cold ? (g_lv.id == MAP_CRYPT ? 0x5080FF : 0x9050FF) : 0xFF8030, 0.22f);
	}
	// Lichtstrahlen
	float u, v; tile_uv(TX_WHITE, 0.5f, 0.5f, &u, &v);
	unsigned sc = g_lv.id == MAP_CRYPT ? 0x90B0FF : (g_lv.id == MAP_ASH ? 0xFFA060 : (g_lv.id == MAP_TOWER ? 0xC090FF : 0xD0FFC0));
	for (int i = 0; i < g_lv.nshaft; i++) {
		V3 b = g_lv.shaft[i];
		if (!visible(v3add(b, v3(0, 4, 0)), 5, g_lv.th->fogEnd)) continue;
		V3 side = v3norm(v3(s_right.x, 0, s_right.z));
		float pul = 0.8f + 0.2f * sinf(g.time * 0.7f + i);
		for (int k = 0; k < 2; k++) {
			V3 sd = v3scale(side, k ? 0.5f : 0.9f);
			V3 lean = v3(0.8f, 0, 0.5f);
			V3 a0 = v3sub(b, sd), a1 = v3add(b, sd), t0 = v3add(v3sub(b, v3scale(sd, 1.3f)), v3add(lean, v3(0, 9, 0))), t1 = v3add(v3add(b, v3scale(sd, 1.3f)), v3add(lean, v3(0, 9, 0)));
			float ab = (k ? 0.16f : 0.08f) * pul;
			dv(a0, sc, ab, u, v); dv(a1, sc, ab, u, v); dv(t1, sc, 0, u, v);
			dv(a0, sc, ab, u, v); dv(t1, sc, 0, u, v); dv(t0, sc, 0, u, v);
		}
		// Staub im Licht
		for (int k = 0; k < 4; k++) {
			float ph = fmodf(g.time * 0.15f + k * 0.25f + i * 0.13f, 1.0f);
			billboard(v3add(b, v3(sinf(k * 2.3f + g.time * 0.3f) * 0.4f + ph * 0.4f, ph * 6, cosf(k * 1.7f) * 0.4f + ph * 0.25f)), 0.04f, 0xFFFFFF, sinf(ph * PI) * 0.7f);
		}
	}
}

static void drawObjects(void) {
	gfx_light(0.55f, 0.6f);
	for (int i = 0; i < g.nob; i++) {
		Obj* o = &g.ob[i];
		if (!o->alive) continue;
		if (!visible(v3add(o->p, v3(0, 1.5f, 0)), 3.5f, g_lv.th->fogEnd + 5)) continue;
		if (!o->light || o->type == O_BLOCK) o->light = objLight(o->p) | 0x1000000;
		unsigned L = o->light & 0xFFFFFF;
		float yawAx = o->axis ? PI / 2 : 0;
		M4 m;
		switch (o->type) {
		case O_CHEST: {
			float yaw = openSide(o->cx, o->cz) * PI / 2;
			yaw = atan2f(sinf(yaw), cosf(yaw));
			m = m4trsY(o->p, yaw, 1);
			gfx_draw(&g_om[OM_CHEST], &m, L, 1, 1);
			M4 t = m4translate(0, 0.5f, -0.38f), r = m4rotX(-o->anim * 1.9f);
			M4 lm = m4mul3(&m, &t, &r);
			gfx_draw(&g_om[OM_LID], &lm, L, 1, 1);
			if (o->state == 1) billboard(v3add(o->p, v3(0, 0.8f + o->anim * 0.5f, 0)), 0.9f * o->anim, 0xFFE080, 0.8f);
		} break;
		case O_DOOR: case O_BOSSDOOR:
			if (o->anim >= 1) break;
			m = m4trsY(v3add(o->p, v3(0, -o->anim * 4.2f, 0)), yawAx, 1);
			gfx_draw(&g_om[o->type == O_DOOR ? OM_DOOR : OM_BOSSDOOR], &m, L, 1, 1);
			break;
		case O_GATE:
			if (o->anim >= 1) break;
			m = m4trsY(v3add(o->p, v3(0, o->anim * 3.3f, 0)), yawAx, 1);
			gfx_draw(&g_om[OM_GATE], &m, L, 1, 1);
			break;
		case O_SEALGATE:
			if (o->anim >= 1) break;
			m = m4trsY(v3add(o->p, v3(0, -o->anim * 5.2f, 0)), yawAx, 1);
			gfx_draw(&g_om[OM_SEALGATE], &m, col_mix(L, 0xB080FF, 0.3f), 1, 1);
			{ float pul = 0.5f + 0.5f * sinf(g.time * 2 + o->cx); billboard(v3add(o->p, v3(0, 2.8f - o->anim * 5, 0)), 0.8f, 0x9060FF, 0.4f + 0.3f * pul); }
			break;
		case O_CRACK: m = m4trsY(o->p, 0, 1); gfx_draw(&g_om[OM_CRACK], &m, col_mul(L, 1.1f), 1, 1); break;
		case O_BLOCK: m = m4trsY(o->p, 0, 1); gfx_draw(&g_om[OM_BLOCK], &m, L, 1, 1); break;
		case O_CRYSTAL:
			m = m4trsY(o->p, g.time * (o->state ? 1.5f : 0.3f), 1);
			gfx_draw(&g_om[OM_CRYSTAL], &m, o->state ? 0xFFFFFF : col_mix(L, 0x8090C0, 0.3f), 1, 1);
			if (o->state) billboard(v3add(o->p, v3(0, 1.1f, 0)), 1.2f, 0x60C0FF, 0.5f);
			break;
		case O_EYE: {
			float yaw = (float)o->param * PI / 2; yaw = (o->param == 0) ? 0 : (o->param == 1 ? PI / 2 : (o->param == 2 ? PI : -PI / 2));
			m = m4trsY(o->p, yaw, 1);
			gfx_draw(&g_om[OM_EYE], &m, o->state ? col_mul(L, 0.5f) : L, 1, 1);
			if (!o->state) billboard(v3add(o->p, v3(sinf(yaw) * 0.5f, 2.95f, cosf(yaw) * 0.5f)), 0.5f + 0.1f * sinf(g.time * 4), 0xFF3010, 0.6f);
		} break;
		case O_PLATE: m = m4trsY(v3add(o->p, v3(0, o->state ? -0.08f : 0, 0)), 0, 1); gfx_draw(&g_om[OM_PLATE], &m, o->state ? col_mix(L, 0xFFE080, 0.4f) : L, 1, 1); break;
		case O_SHRINE: {
			m = m4trsY(o->p, 0, 1);
			gfx_draw(&g_om[OM_SHRINE], &m, L, 1, 1);
			int lit = game_shrine_lit(g.sv.map, o->param);
			flameAt(v3add(o->p, v3(0, 1.3f, 0)), lit ? 1.0f : 0.45f, o->cx * 7 + o->cz, !lit);
			billboard(v3add(o->p, v3(0, 1.6f, 0)), lit ? 1.5f : 0.6f, 0xFFA040, lit ? 0.35f : 0.15f);
		} break;
		case O_POT: m = m4trsY(o->p, o->cx * 1.3f, 1); gfx_draw(&g_om[OM_POT], &m, L, 1, 1); break;
		case O_HOOK: m = m4trsY(o->p, 0, 1); gfx_draw(&g_om[OM_HOOKPOST], &m, L, 1, 1); billboard(v3add(o->p, v3(0, 2.4f, 0)), 0.45f, 0xFFD060, 0.35f + 0.2f * sinf(g.time * 3)); break;
		case O_BRAZIER: {
			m = m4trsY(o->p, 0, 1); gfx_draw(&g_om[OM_BRAZIER], &m, L, 1, 1);
			flameAt(v3add(o->p, v3(0, 1.3f, 0)), 0.9f, o->cx * 7 + o->cz, g_lv.id == MAP_TOWER);
			billboard(v3add(o->p, v3(0, 1.6f, 0)), 1.3f, g_lv.id == MAP_TOWER ? 0x9050FF : 0xFF7020, 0.3f);
		} break;
		case O_WARP: {
			int k = openSide(o->cx, o->cz);
			float yaw = k == 0 ? 0 : (k == 1 ? PI / 2 : (k == 2 ? PI : -PI / 2));
			m = m4trsY(o->p, yaw, 1.1f);
			gfx_mode(GM_ADD); gfx_draw(&g_om[OM_PORTAL], &m, g_lv.th->outdoor ? 0x806040 : 0x5050A0, 0.7f, 0); gfx_mode(GM_OPAQUE);
		} break;
		case O_REWARD: {
			V3 c = v3add(o->p, v3(0, 1.5f + 0.2f * sinf(g.time * 2), 0));
			m = m4trsY(c, g.time * 1.5f, 1);
			gfx_draw(&g_om[OM_SEAL], &m, 0xFFFFFF, 1, 0);
			billboard(c, 2.0f, 0xFFD080, 0.5f);
		} break;
		case O_PORTAL: {
			m = m4trsY(o->p, yawTo(o->p, g.cam.eye), 1.0f);
			gfx_mode(GM_ADD); gfx_draw(&g_om[OM_PORTAL], &m, 0xC0A0FF, 0.8f + 0.2f * sinf(g.time * 3), 0); gfx_mode(GM_OPAQUE);
			M4 r = m4trsY(v3add(o->p, v3(0, 0.05f, 0)), g.time, 1.2f);
			gfx_mode(GM_ADD); gfx_draw(&g_om[OM_RING], &r, 0x8060FF, 0.8f, 0); gfx_mode(GM_OPAQUE);
		} break;
		case O_DROP: {
			V3 c = v3add(o->p, v3(0, 0.5f + 0.1f * sinf(g.time * 3), 0));
			billboard(c, 0.9f, 0x40FFA0, 0.6f);
			M4 s = m4trsY(c, 0, 0.5f);
			gfx_mode(GM_ADD); gfx_draw(&g_om[OM_DROP], &s, 0x40FFA0, 0.8f, 0); gfx_mode(GM_OPAQUE);
		} break;
		case O_PICKUP: {
			V3 c = v3add(o->p, v3(0, 0.4f + 0.1f * sinf(g.time * 4), 0));
			m = m4trsY(c, g.time * 2, 1);
			if (o->param == 'a') gfx_draw(&g_om[OM_ARROW], &m, L, 1, 1);
			else if (o->param == 'B') gfx_draw(&g_om[OM_BOMB], &m, L, 1, 1);
			else billboard(c, 0.5f, 0x40FFA0, 0.6f);
		} break;
		case O_MIRROR: {
			float yaw = openSide(o->cx, o->cz) * PI / 2;
			m = m4trsY(o->p, yaw, 1);
			gfx_draw(&g_om[OM_MIRROR], &m, col_mix(L, 0xA080FF, 0.2f), 1, 1);
		} break;
		}
	}
	flush(GM_ADD);
}

// --------------------------------------------------------------------- Figuren
static unsigned flashTint(unsigned L, float flash) { return flash > 0 ? col_mix(L, 0xFF9090, clampf(flash * 5, 0, 0.8f)) : L; }

static void shadowAt(V3 p, float r) {
	float gy = lvl_ground(p.x, p.z);
	if (gy < -50) return;
	M4 m = m4trsY(v3(p.x, gy + 0.04f, p.z), 0, r);
	gfx_draw(&g_om[OM_SHADOW], &m, 0xFFFFFF, 0.9f, 0);
}

// Schwertspur: Abtastwerte der Klinge, mit Catmull-Rom geglaettet, weicher Verlauf
static V3 cr(V3 p0, V3 p1, V3 p2, V3 p3, float t) {
	float t2 = t * t, t3 = t2 * t;
	V3 r;
	r.x = 0.5f * (2 * p1.x + (-p0.x + p2.x) * t + (2 * p0.x - 5 * p1.x + 4 * p2.x - p3.x) * t2 + (-p0.x + 3 * p1.x - 3 * p2.x + p3.x) * t3);
	r.y = 0.5f * (2 * p1.y + (-p0.y + p2.y) * t + (2 * p0.y - 5 * p1.y + 4 * p2.y - p3.y) * t2 + (-p0.y + 3 * p1.y - 3 * p2.y + p3.y) * t3);
	r.z = 0.5f * (2 * p1.z + (-p0.z + p2.z) * t + (2 * p0.z - 5 * p1.z + 4 * p2.z - p3.z) * t2 + (-p0.z + 3 * p1.z - 3 * p2.z + p3.z) * t3);
	return r;
}
static void fx_sword_trail(void) {
	Player* p = &g.pl;
	int swinging = (p->st == PS_ATK && p->t > 0.08f && p->t < 0.42f) || (p->st == PS_SPIN && p->t < 0.5f) || (p->st == PS_HEAVY && p->t > 0.36f && p->t < 0.62f) || (p->st == PS_RIPOSTE && p->t > 0.4f && p->t < 0.62f);
	if (swinging) {
		for (int k = 11; k > 0; k--) { p->trail[k][0] = p->trail[k - 1][0]; p->trail[k][1] = p->trail[k - 1][1]; }
		p->trail[0][0] = p->base; p->trail[0][1] = p->tip;
		if (p->ntrail < 12) p->ntrail++;
	} else if (p->ntrail > 0) {
		// Spur zieht sich zurueck
		for (int k = 11; k > 0; k--) { p->trail[k][0] = p->trail[k - 1][0]; p->trail[k][1] = p->trail[k - 1][1]; }
		p->ntrail -= 2; if (p->ntrail < 0) p->ntrail = 0;
	}
	int n = p->ntrail;
	if (n < 2) return;
	static const unsigned swc[4] = { 0xE8F0FF, 0xC8FFB0, 0x80D8FF, 0xFF9040 };
	unsigned col = p->st == PS_SPIN ? 0x90C8FF : (p->st == PS_HEAVY ? 0xFFE0B0 : swc[g.sv.curSword & 3]);
	const int SUB = 3;
	V3 pb = p->trail[0][0], pt = p->trail[0][1];
	for (int k = 0; k + 1 < n; k++) {
		int k0 = k > 0 ? k - 1 : k, k2 = k + 1, k3 = k + 2 < n ? k + 2 : k + 1;
		for (int s2 = 1; s2 <= SUB; s2++) {
			float t = (float)s2 / SUB;
			V3 nb = cr(p->trail[k0][0], p->trail[k][0], p->trail[k2][0], p->trail[k3][0], t);
			V3 nt = cr(p->trail[k0][1], p->trail[k][1], p->trail[k2][1], p->trail[k3][1], t);
			float f0 = 1 - (k + (s2 - 1) / (float)SUB) / (n - 1), f1 = 1 - (k + t) / (n - 1);
			// innen schwach, aussen hell
			V3 mb = v3lerp(pb, pt, 0.35f), mb2 = v3lerp(nb, nt, 0.35f);
			dquad(mb, mb2, nt, pt, col, 0.05f * f0, 0.05f * f1, 0.75f * f1, 0.75f * f0);
			pb = nb; pt = nt;
		}
	}
	flush(GM_ADD);
}

static void heldItem(V3 head) {
	int it = g.itemGet;
	V3 c = v3add(head, v3(0, 0.55f + 0.05f * sinf(g.time * 3), 0));
	M4 m = m4trsY(c, g.time * 1.2f, 1.3f);
	switch (it) {
	case 'k': case 'K': gfx_draw(&g_om[OM_KEY], &m, it == 'K' ? 0xFFD060 : 0xFFFFFF, 1, 1); break;
	case 'o': case 'B': gfx_draw(&g_om[OM_BOMB], &m, 0xFFFFFF, 1, 1); break;
	case 'h': gfx_draw(&g_om[OM_HOOK], &m, 0xFFFFFF, 1, 1); break;
	case 'S': gfx_draw(&g_om[OM_SEAL], &m, 0xFFFFFF, 1, 0); break;
	case 'b': { M4 a = m4trsY(c, g.time * 1.2f, 1.0f); gfx_draw(&g_om[OM_ARROW], &a, 0xFFFFFF, 1, 1); } break;
	default: { M4 s = m4trsY(c, 0, 0.35f); gfx_mode(GM_ADD); gfx_draw(&g_om[OM_DROP], &s, 0x60FFD0, 0.9f, 0); gfx_mode(GM_OPAQUE); } break;
	}
	billboard(c, 1.1f, 0xFFE8A0, 0.55f);
	for (int i = 0; i < 6; i++) {
		float a = g.time * 1.5f + i * 1.047f;
		billboard(v3add(c, v3(cosf(a) * 0.5f, sinf(g.time * 2 + i) * 0.2f, sinf(a) * 0.5f)), 0.08f, 0xFFF0C0, 0.9f);
	}
}

static void drawActors(void) {
	Player* p = &g.pl;
	gfx_light(0.55f, 0.65f);
	anim_begin();
	// Schatten zuerst (transparent, ohne Tiefe schreiben)
	gfx_mode(GM_ALPHA);
	shadowAt(p->p, 0.55f);
	for (int i = 0; i < g.nact; i++) {
		Actor* a = &g.act[i];
		if (!a->alive || a->type == A_WISP) continue;
		if (distXZ(a->p, s_eye) > 45) continue;
		shadowAt(a->p, actor_radius(a) * 1.3f + 0.15f);
	}
	gfx_mode(GM_OPAQUE);
	// Spieler
	{
		Pose ps; anim_player(&ps);
		static unsigned pl; static int plT;
		if (!pl || ++plT > 4) { pl = lvl_light_at(p->p); plT = 0; }
		unsigned L = flashTint(pl, p->flash);
		float yaw = p->yaw;
		V3 head;
		hum_draw(HM_HERO, &ps, p->p, yaw, HERO_SCALE, L, 1, &p->tip, &p->base, &head);
		g.plHead = head;
		if (g.ui == UI_ITEMGET || (p->st == PS_OPEN && p->t > 0.9f)) heldItem(head);
		fx_sword_trail();
		if (p->st == PS_CHARGE && p->t > (game_skill(SK_QUICKSPIN) ? 0.26f : 0.42f)) { billboard(p->tip, 0.45f + 0.1f * sinf(g.time * 30), 0xA0D0FF, 0.8f); flush(GM_ADD); }
		// Enterhaken-Kette
		if (p->st == PS_HOOKSHOT || p->st == PS_HOOKFLY) {
			V3 hand = p->tip;
			V3 d = v3sub(p->hookP, hand);
			float len = v3len(d);
			int links = (int)(len / 0.12f);
			if (links > 120) links = 120;
			for (int k = 0; k < links; k++) {
				V3 c = v3mad(hand, d, (k + 0.5f) / links);
				billboard(c, 0.035f, k & 1 ? 0xB0A070 : 0x807050, 1);
			}
			flush(GM_ALPHA);
			M4 hm = m4trsY(p->hookP, yaw, 1);
			gfx_draw(&g_om[OM_HOOK], &hm, 0xFFFFFF, 1, 1);
		}
	}
	for (int i = 0; i < g.nact; i++) {
		Actor* a = &g.act[i];
		if (!a->alive) continue;
		float big = a->type == A_COLOSSUS ? 6 : (a->type == A_STAG ? 4 : 1.5f);
		if (!visible(v3add(a->p, v3(0, big * 0.5f, 0)), big + 1, fminf(g_lv.th->fogEnd + 2, 40 + big * 4))) continue;
		a->lightT -= 1 / 30.0f;
		if (!a->light || a->lightT <= 0) { a->light = lvl_light_at(a->p) | 0x1000000; a->lightT = 0.25f + (i % 5) * 0.02f; }
		unsigned L = flashTint(a->light & 0xFFFFFF, a->flash);
		float alpha = 1;
		V3 pos = a->p;
		if (a->st == ES_DYING) { alpha = 1 - clampf(a->t / (a->type >= A_STAG && a->type <= A_UMBRA ? 2.5f : 1.0f), 0, 1); pos.y -= (1 - alpha) * 0.3f; }
		if (alpha < 1) gfx_mode(GM_ALPHA);
		Pose ps;
		V3 head = v3add(pos, v3(0, 1.6f, 0));
		if (a->type != A_HOUND && a->type != A_STAG && a->type != A_WISP) anim_actor(a, &ps);
		switch (a->type) {
		case A_HUSK: hum_draw(HM_HUSK, &ps, pos, a->yaw, 1, L, alpha, &a->tip, &a->base, &head); break;
		case A_BONE: hum_draw(HM_BONE, &ps, pos, a->yaw, 0.95f, col_mix(L, 0xC0D0FF, 0.3f), alpha, &a->tip, &a->base, &head); break;
		case A_ARCHER: hum_draw(HM_ARCHER, &ps, pos, a->yaw, 1, L, alpha, &a->tip, &a->base, &head); break;
		case A_KNIGHT: hum_draw(HM_KNIGHT, &ps, pos, a->yaw, 1, L, alpha, &a->tip, &a->base, &head); break;
		case A_HOUND: { QPose q; anim_quad(a, &q); quad_draw(QM_HOUND, &q, pos, a->yaw, 1, L, alpha, &head); } break;
		case A_STAG: {
			QPose q; anim_quad(a, &q);
			if (a->aware && a->st != ES_DYING && ((int)(g.time * 60) % 6) == 0) {
				// Sporen und Blaetter fallen aus dem Geweih
				float ang = g.time * 3.7f;
				Part* lf = fx_new(PT_LEAF, v3add(pos, v3(cosf(ang) * 1.2f, 4.5f, sinf(ang) * 1.2f)), v3(0, -0.6f, 0), 0x5A7A2A, 0.09f, 3.0f, 0, 0.3f);
				(void)lf;
				fx_part(v3add(pos, v3(sinf(ang) * 1.0f, 3.5f, cosf(ang) * 1.0f)), v3(0, 0.3f, 0), 0x90FF60, 0.06f, 1.5f, 1, -0.2f);
			}
			quad_draw(QM_STAG, &q, pos, a->yaw, 1, L, alpha, &head);
			if (a->st == ES_S1 || a->st == ES_S2) billboard(v3add(head, v3(0, 0.3f, 0)), 0.7f, 0x80FF60, 0.8f);
			if (a->st == ES_S3 && a->done) {
				float r = 1.5f + (a->t - 0.85f) * 11;
				M4 rm = m4trsY(v3add(a->p, v3(0, 0.15f, 0)), 0, r);
				gfx_mode(GM_ADD); gfx_draw(&g_om[OM_RING], &rm, 0xC0A060, 0.8f * clampf(1 - r / 10, 0, 1), 0); gfx_mode(GM_OPAQUE);
			}
		} break;
		case A_WISP: {
			V3 c = v3add(pos, v3(0, 1.4f + 0.2f * sinf(g.time * 3 + a->home.x), 0));
			float s = a->st == ES_WIND ? 0.32f + a->t * 0.4f : 0.28f;
			unsigned col = a->st == ES_WIND && ((int)(a->t * 12) & 1) ? 0xFFFFFF : 0x60C0FF;
			M4 m = m4trsY(c, g.time * 2, s);
			gfx_mode(GM_ADD); gfx_draw(&g_om[OM_ORB], &m, col, alpha, 0); gfx_mode(GM_OPAQUE);
			billboard(c, s * 3.5f, 0x4090FF, 0.5f * alpha);
			billboard(c, s * 1.2f, 0xE0F4FF, 0.9f * alpha);
			for (int k = 0; k < 3; k++) {
				float ang = g.time * 4 + k * 2.09f;
				billboard(v3add(c, v3(cosf(ang) * s * 1.6f, sinf(ang * 1.3f) * s, sinf(ang) * s * 1.6f)), 0.06f, 0xA0E0FF, 0.9f * alpha);
			}
		} break;
		case A_QUEEN: {
			if (a->st != ES_DYING && ((int)(g.time * 60) % 5) == 0) {
				float ang = g.time * 4.1f;
				fx_part(v3add(pos, v3(cosf(ang) * 1.0f, 0.3f, sinf(ang) * 1.0f)), v3(0, 1.2f, 0), 0x80B0FF, 0.08f, 1.4f, 1, -0.3f);
			}
			V3 fp = v3add(pos, v3(0, (a->st == ES_STAGGER ? 0.2f : 1.0f + 0.15f * sinf(g.time * 1.7f)), 0));
			hum_draw(HM_QUEEN, &ps, fp, a->yaw, 1, col_mix(L, 0xB0C0FF, 0.25f), alpha, &a->tip, &a->base, &head);
			billboard(a->tip, 0.5f + 0.08f * sinf(g.time * 6), 0x80C0FF, 0.75f);
			// schwebende Knochen um sie herum
			if (a->st != ES_DYING) for (int k = 0; k < 5; k++) {
				float ang = g.time * 0.8f + k * 1.2566f;
				V3 bp = v3add(fp, v3(cosf(ang) * 1.6f, 1.2f + sinf(g.time * 1.5f + k) * 0.3f, sinf(ang) * 1.6f));
				M4 bm = m4trsY(bp, ang * 2, 0.5f);
				gfx_draw(&g_om[OM_SPIKE], &bm, 0xE0D8C0, alpha, 1);
			}
			if (a->barrier > 0 && a->st != ES_DYING) {
				M4 bm = m4trsY(v3add(fp, v3(0, 1.4f, 0)), g.time, 1.6f);
				gfx_mode(GM_ADD);
				M4 sc = m4scale(1, 1.4f, 1); M4 bb = m4mul(&bm, &sc);
				gfx_draw(&g_om[OM_ORB], &bb, 0x3050A0, 0.25f + 0.08f * sinf(g.time * 5), 0);
				M4 r1 = m4trsY(v3add(fp, v3(0, 1.4f + sinf(g.time) * 0.8f, 0)), g.time * 0.7f, 1.55f);
				gfx_draw(&g_om[OM_RING], &r1, 0x80A0FF, 0.5f, 0);
				gfx_mode(GM_OPAQUE);
			}
		} break;
		case A_COLOSSUS: {
			hum_draw(HM_COLOSSUS, &ps, pos, a->yaw, 1, col_mix(L, 0xFFB080, 0.2f), alpha, &a->tip, &a->base, &head);
			if (a->st != ES_DYING && ((int)(g.time * 60) % 3) == 0) {
				// Glut steigt aus den Lavaadern
				float ang = g.time * 7.3f;
				V3 ep = v3add(pos, v3(cosf(ang) * 0.9f, 2.0f + fmodf(g.time * 3.1f, 3.0f), sinf(ang) * 0.6f));
				fx_part(ep, v3(cosf(ang) * 0.3f, 1.6f, sinf(ang) * 0.3f), 0xFF8030, 0.12f, 0.9f, 1, -0.5f);
			}
			if (a->aux > 0 || a->st == ES_STAGGER) {
				V3 core = v3add(pos, v3(sinf(a->yaw) * 0.75f, (a->st == ES_STAGGER ? 2.4f : 3.6f), cosf(a->yaw) * 0.75f));
				billboard(core, 1.5f + 0.3f * sinf(g.time * 10), 0xFF8020, 0.85f);
				billboard(core, 0.6f, 0xFFF0A0, 0.9f);
			}
		} break;
		case A_UMBRA: case A_SHADE: {
			unsigned dark = a->type == A_SHADE ? 0x302040 : 0x1C1828;
			if (a->st == ES_S3 && a->t < 0.55f) break;
			hum_draw(HM_HERO, &ps, pos, a->yaw, HERO_SCALE, flashTint(dark, a->flash), alpha * (a->type == A_SHADE ? 0.8f : 1), &a->tip, &a->base, &head);
			// Schattenaura
			gfx_mode(GM_ADD);
			g_forceLod = 1;
			hum_draw(HM_HERO, &ps, v3add(pos, v3(0, -0.03f, 0)), a->yaw, HERO_SCALE * 1.07f, 0x8030FF, 0.35f * alpha, NULL, NULL, NULL);
			g_forceLod = -1;
			gfx_mode(alpha < 1 ? GM_ALPHA : GM_OPAQUE);
			// rote Augen
			V3 f = v3(sinf(a->yaw), 0, cosf(a->yaw)), r = v3(-cosf(a->yaw), 0, sinf(a->yaw));
			for (int sd = -1; sd <= 1; sd += 2) billboard(v3add(head, v3add(v3scale(f, 0.1f), v3scale(r, sd * 0.04f))), 0.07f, 0xFF2030, 0.95f * alpha);
			if (a->type == A_UMBRA) {
				billboard(v3add(pos, v3(0, 1.0f, 0)), 1.6f, 0x5010A0, 0.25f * alpha);
				// Schattenschwaden steigen auf
				if (((int)(g.time * 60) % 4) == 0) {
					float ang = g.time * 5.1f;
					fx_new(PT_SMOKE, v3add(pos, v3(cosf(ang) * 0.35f, 0.2f + fmodf(g.time * 2.3f, 1.4f), sinf(ang) * 0.35f)), v3(0, 0.8f, 0), 0x180828, 0.45f, 1.0f, 0, -0.2f);
				}
			}
		} break;
		case A_NPC: {
			int model = a->npc == 1 ? HM_MERCHANT : (a->npc >= 3 ? HM_SPIRIT : HM_MIRA);
			if (a->npc >= 3) gfx_mode(GM_ADD);
			hum_draw(model, &ps, pos, a->yaw, 1, a->npc >= 3 ? 0x6080C0 : L, a->npc >= 3 ? 0.6f : 1, &a->tip, NULL, &head);
			gfx_mode(GM_OPAQUE);
			if (a->npc == 0) billboard(a->tip, 0.6f + 0.06f * sinf(g.time * 7), 0xFFB050, 0.6f);
		} break;
		}
		gfx_mode(GM_OPAQUE);
		a->head = head;
		// Parade-Zustand: Sterne ueber dem Kopf
		if (a->st == ES_PARRIED || (a->st == ES_STAGGER && a->type >= A_STAG)) {
			for (int k = 0; k < 3; k++) {
				float ang = g.time * 5 + k * 2.09f;
				billboard(v3add(head, v3(cosf(ang) * 0.35f, 0.35f, sinf(ang) * 0.35f)), 0.09f, 0xFFE080, 0.95f);
			}
		}
	}
	flush(GM_ADD);
}

// --------------------------------------------------------------------- Geschosse und Partikel
static void drawProj(void) {
	for (int i = 0; i < MAX_PROJ; i++) {
		Proj* q = &g.pr[i];
		if (!q->alive || q->type == PR_HOOK) continue;
		switch (q->type) {
		case PR_ARROW: case PR_EARROW: {
			float yaw = atan2f(q->v.x, q->v.z), pitch = -atan2f(q->v.y, sqrtf(q->v.x * q->v.x + q->v.z * q->v.z));
			M4 a = m4trsY(q->p, yaw, 1); M4 r = m4rotX(pitch); M4 m = m4mul(&a, &r);
			gfx_draw(&g_om[OM_ARROW], &m, q->type == PR_EARROW ? 0xC08080 : 0xFFFFFF, 1, 0);
		} break;
		case PR_BOMB: {
			M4 m = m4trsY(v3sub(q->p, v3(0, 0.25f, 0)), q->t * 3, 1);
			float fl = q->life - q->t < 0.6f && ((int)(q->t * 16) & 1) ? 1 : 0;
			gfx_draw(&g_om[OM_BOMB], &m, fl ? 0xFF8080 : 0xFFFFFF, 1, 1);
		} break;
		case PR_ORB: billboard(q->p, 0.45f, 0x80A0FF, 0.9f); break;
		case PR_BEAM: {
			// sichelfoermige Lichtwelle quer zur Flugrichtung
			V3 f = v3norm(q->v), sd = v3(-f.z, 0, f.x);
			for (int k = -3; k <= 3; k++) {
				float u = k / 3.0f;
				billboard(v3add(v3mad(q->p, sd, u * 0.9f), v3scale(f, -(u * u) * 0.35f)), 0.3f - fabsf(u) * 0.12f, 0xB0E0FF, 0.85f);
			}
			billboard(q->p, 0.5f, 0xFFFFFF, 0.6f);
		} break;
		case PR_FIRE: billboard(q->p, 0.9f, 0xFF8020, 0.9f); billboard(q->p, 0.45f, 0xFFE0A0, 0.9f); break;
		case PR_WAVE: {
			billboard(q->p, 0.8f, 0x8040FF, 0.9f);
			billboard(v3add(q->p, v3(0, 0.6f, 0)), 0.6f, 0x6020C0, 0.7f);
		} break;
		}
	}
	flush(GM_ADD);
}

static void drawParticles(void) {
	float u, v; tile_uv(TX_WHITE, 0.5f, 0.5f, &u, &v);
	// Rauch, Blaetter (transparent)
	for (int i = 0; i < MAX_PART; i++) {
		Part* q = &g.pt[i];
		if (q->life <= 0) continue;
		float k = q->life / q->max;
		if (q->type == PT_SMOKE) billboard(q->p, q->size * (1.6f - 0.8f * k), q->col, 0.45f * k * fminf(1, (1 - k) * 6));
		else if (q->type == PT_LEAF) {
			V3 a = v3scale(v3add(v3scale(s_right, cosf(q->rot)), v3scale(s_up, sinf(q->rot))), q->size);
			V3 b = v3scale(v3add(v3scale(s_right, -sinf(q->rot)), v3scale(s_up, cosf(q->rot))), q->size * 0.5f);
			dv(v3sub(q->p, a), q->col, k, u, v); dv(v3add(q->p, b), q->col, k, u, v); dv(v3add(q->p, a), q->col, k, u, v);
			dv(v3sub(q->p, a), q->col, k, u, v); dv(v3add(q->p, a), q->col, k, u, v); dv(v3sub(q->p, b), q->col, k, u, v);
		} else if (!q->add) billboard(q->p, q->size, q->col, k * 0.9f);
		if (s_ndyn > MAXDYN - 24) flush(GM_ALPHA);
	}
	flush(GM_ALPHA);
	// Leuchtendes (additiv): weiche Kugeln, Funken, Ringe, Glut
	for (int i = 0; i < MAX_PART; i++) {
		Part* q = &g.pt[i];
		if (q->life <= 0 || !q->add || q->type == PT_SMOKE || q->type == PT_LEAF) continue;
		float k = q->life / q->max;
		switch (q->type) {
		case PT_SPARK: {
			V3 d = q->v; float sp = v3len(d);
			if (sp < 0.01f) break;
			d = v3scale(d, 1 / sp);
			V3 tail = v3mad(q->p, d, -fminf(0.5f, sp * 0.035f));
			V3 side = v3scale(v3norm(v3cross(d, v3sub(s_eye, q->p))), q->size);
			dv(v3sub(tail, side), q->col, 0, u, v); dv(v3sub(q->p, side), q->col, k, u, v); dv(v3add(q->p, side), q->col, k, u, v);
			dv(v3sub(tail, side), q->col, 0, u, v); dv(v3add(q->p, side), q->col, k, u, v); dv(v3add(tail, side), q->col, 0, u, v);
		} break;
		case PT_RING: {
			float r = q->size * (1.15f - k), w = 0.25f + 0.25f * k;
			for (int j = 0; j < 20; j++) {
				float a0 = j * 2 * PI / 20, a1 = (j + 1) * 2 * PI / 20;
				V3 i0 = v3add(q->p, v3(cosf(a0) * r, 0, sinf(a0) * r)), i1 = v3add(q->p, v3(cosf(a1) * r, 0, sinf(a1) * r));
				V3 o0 = v3add(q->p, v3(cosf(a0) * (r + w), 0.05f, sinf(a0) * (r + w))), o1 = v3add(q->p, v3(cosf(a1) * (r + w), 0.05f, sinf(a1) * (r + w)));
				dv(i0, q->col, 0, u, v); dv(i1, q->col, 0, u, v); dv(o1, q->col, k * 0.9f, u, v);
				dv(i0, q->col, 0, u, v); dv(o1, q->col, k * 0.9f, u, v); dv(o0, q->col, k * 0.9f, u, v);
			}
		} break;
		case PT_GLUT:
			billboard(q->p, 0.22f, q->col, 0.55f * fminf(1, k * 3));
			billboard(q->p, 0.07f, 0xE0FFF0, fminf(1, k * 3));
			break;
		default:
			billboard(q->p, q->size * (0.5f + 0.5f * k), q->col, k);
			break;
		}
		if (s_ndyn > MAXDYN - 130) flush(GM_ADD);
	}
	flush(GM_ADD);
}

// Atmosphaere: Gluehwuermchen, Sporen, Blaetter, Staub, Asche je nach Gebiet (rein darstellend, um die Kamera)
static void drawAmbient(void) {
	int id = g_lv.id;
	V3 c = v3lerp(g.pl.p, s_eye, 0.3f);
	int n = id == MAP_OVER ? 34 : 28;
	for (int i = 0; i < n; i++) {
		float sd = i * 12.9898f, ph = sinf(sd) * 43758.5453f; ph -= floorf(ph);
		float speed = 0.25f + 0.2f * ph;
		float x = fmodf(sinf(sd) * 437.5f + g.time * speed * 0.6f, 26) - 13;
		float z = fmodf(cosf(sd * 1.3f) * 251.3f + g.time * speed * 0.4f, 26) - 13;
		if (x < -13) x += 26;
		if (z < -13) z += 26;
		float cyc = fmodf(g.time * speed * 0.35f + ph * 7, 1.0f);
		V3 p;
		unsigned col; float size, a;
		switch (id) {
		case MAP_OVER: // Gluehwuermchen: blinken, schweben tief
			p = v3add(c, v3(x, 0.5f + 1.5f * ph + 0.3f * sinf(g.time * 1.3f + sd), z));
			col = 0xC8FF80; size = 0.06f; a = fmaxf(0, sinf(g.time * (1.5f + ph) + sd)) * 0.9f;
			break;
		case MAP_FOREST: // Sporen steigen auf
			p = v3add(c, v3(x + 0.4f * sinf(g.time + sd), cyc * 6, z));
			col = 0xB0FF90; size = 0.05f; a = sinf(cyc * PI) * 0.8f;
			break;
		case MAP_CRYPT: // glitzernder Staub
			p = v3add(c, v3(x, 0.3f + 4 * ph + 0.2f * sinf(g.time * 0.7f + sd), z));
			col = 0x90C8FF; size = 0.045f; a = fmaxf(0, sinf(g.time * 2.3f + sd * 3)) * 0.85f;
			break;
		case MAP_ASH: // Glut steigt auf
			p = v3add(c, v3(x + 0.6f * sinf(g.time * 2 + sd), cyc * 7, z));
			col = cyc < 0.5f ? 0xFFB040 : 0xFF5010; size = 0.06f; a = sinf(cyc * PI);
			break;
		default: // violette Schwebeteilchen
			p = v3add(c, v3(x, 0.5f + 5 * ph + 0.4f * sinf(g.time * 0.8f + sd), z));
			col = 0xB070FF; size = 0.05f; a = 0.5f + 0.5f * sinf(g.time * 1.7f + sd);
			break;
		}
		billboard(p, size, col, a);
	}
	flush(GM_ADD);
	// fallende Blaetter im Hain, Ascheflocken in der Feste
	if (id == MAP_FOREST || id == MAP_ASH || id == MAP_OVER) {
		float uu, vv; tile_uv(TX_WHITE, 0.5f, 0.5f, &uu, &vv);
		int m = id == MAP_OVER ? 10 : 18;
		for (int i = 0; i < m; i++) {
			float sd = i * 7.77f + 3.1f;
			float cyc = fmodf(g.time * 0.09f + sinf(sd) * 0.5f + 0.5f, 1.0f);
			float x = fmodf(cosf(sd) * 311.7f, 22) - 11 + sinf(g.time * 1.1f + sd) * 0.8f;
			float z = fmodf(sinf(sd * 1.7f) * 197.3f, 22) - 11 + cosf(g.time * 0.9f + sd) * 0.8f;
			V3 p = v3add(c, v3(x, 7 - cyc * 7, z));
			float r = g.time * 2 + sd, sz = id == MAP_ASH ? 0.04f : 0.07f;
			unsigned col = id == MAP_ASH ? 0x8A8480 : (i & 1 ? 0x8A6A2A : 0x5A7A2A);
			float a = sinf(cyc * PI) * 0.9f;
			V3 A = v3scale(v3add(v3scale(s_right, cosf(r)), v3scale(s_up, sinf(r))), sz);
			V3 B = v3scale(v3add(v3scale(s_right, -sinf(r)), v3scale(s_up, cosf(r))), sz * 0.55f);
			dv(v3sub(p, A), col, a, uu, vv); dv(v3add(p, B), col, a, uu, vv); dv(v3add(p, A), col, a, uu, vv);
			dv(v3sub(p, A), col, a, uu, vv); dv(v3add(p, A), col, a, uu, vv); dv(v3sub(p, B), col, a, uu, vv);
		}
		flush(GM_ALPHA);
	}
}

// Dornen-/Lava-Warnung der Bosse
static void drawWarnings(void) {
	for (int i = 0; i < g.nact; i++) {
		Actor* a = &g.act[i];
		if (a->alive && a->erupt > 0) {
			float k = a->erupt / 0.8f, up = k > 0.75f ? (1 - k) / 0.25f : (k < 0.3f ? k / 0.3f : 1);
			for (int j = 0; j < 7; j++) {
				float ang = j * 0.9f + a->eruptP.x;
				float rr = j ? 0.6f + 0.35f * (j & 1) : 0;
				V3 bp = v3add(a->eruptP, v3(cosf(ang) * rr, -0.3f + up * 0.3f, sinf(ang) * rr));
				M4 m = m4trsY(bp, ang, (j ? 1.4f : 2.2f) * up);
				M4 tilt = m4rotX(j ? 0.35f : 0);
				M4 mm = m4mul(&m, &tilt);
				gfx_draw(&g_om[OM_SPIKE], &mm, a->type == A_STAG ? 0x5A7A2A : 0x6A3A20, 1, 1);
			}
			if (a->type == A_COLOSSUS) billboard(v3add(a->eruptP, v3(0, 0.6f, 0)), 1.6f * up, 0xFF6010, 0.6f * up);
		}
		if (!a->alive || !a->phase || (a->type != A_STAG && a->type != A_COLOSSUS) || a->tgt.y < -500) continue;
		M4 m = m4trsY(v3add(a->tgt, v3(0, 0.08f, 0)), g.time * 2, 1.7f);
		gfx_mode(GM_ADD);
		gfx_draw(&g_om[OM_RING], &m, a->type == A_STAG ? 0x60C030 : 0xFF5010, 0.6f + 0.4f * sinf(g.time * 20), 0);
		gfx_mode(GM_OPAQUE);
	}
}

// --------------------------------------------------------------------- Lumi
static void drawLumi(void) {
	V3 c = g.lumi.p;
	if (c.x == 0 && c.z == 0) return;
	float t = g.lumi.t;
	unsigned col = g.lumi.col ? g.lumi.col : 0xB8ECFF;
	int talking = (g.ui == UI_DIALOG && g.dlgI < g.dlgN && g.dlgSp[g.dlgI] == SPK_LUMI) || g.lumi.sayT > 0;
	float open = 0.55f + 0.25f * sinf(t * 3) + (talking ? 0.35f + 0.2f * sinf(t * 14) : 0);
	// Lichtbaender als Schweif
	for (int side = -1; side <= 1; side += 2) {
		V3 prev = c;
		for (int k = 1; k < 10; k++) {
			V3 q = g.lumi.trail[k];
			float w = 0.03f * (1 - k / 10.0f);
			V3 off = v3add(v3scale(s_right, side * (0.05f + 0.02f * sinf(t * 6 + k)) * (1 - k / 12.0f)), v3scale(s_up, 0.02f * sinf(t * 5 + k * 0.7f)));
			V3 a = v3add(prev, off), b = v3add(q, off);
			float a0 = 0.7f * (1 - (k - 1) / 10.0f), a1 = 0.7f * (1 - k / 10.0f);
			dquad(v3sub(a, v3scale(s_up, w)), v3sub(b, v3scale(s_up, w)), v3add(b, v3scale(s_up, w)), v3add(a, v3scale(s_up, w)), col, a0, a1, a1, a0);
			prev = q;
		}
	}
	billboard(c, 0.32f + 0.04f * sinf(t * 7), col, 0.3f);
	billboard(c, 0.09f, 0xFFFFFF, 0.95f);
	flush(GM_ADD);
	gfx_mode(GM_ADD);
	M4 core = m4trsY(c, t, 1 + 0.15f * sinf(t * 9));
	gfx_draw(&g_om[OM_LUMI], &core, 0xFFFFFF, 1, 0);
	for (int k = 0; k < 5; k++) {
		M4 base = m4trsY(v3sub(c, v3(0, 0.03f, 0)), t * 1.1f + k * 2 * PI / 5, 1.1f);
		M4 r = m4rotX(open);
		M4 m = m4mul(&base, &r);
		gfx_draw(&g_om[OM_LUMIWING], &m, col, 0.9f, 0);
		M4 base2 = m4trsY(v3sub(c, v3(0, 0.03f, 0)), -t * 0.8f + k * 2 * PI / 5 + 0.6f, 0.75f);
		M4 r2 = m4rotX(PI - open * 0.8f);
		M4 m2 = m4mul(&base2, &r2);
		gfx_draw(&g_om[OM_LUMIWING], &m2, col_mix(col, 0xFFFFFF, 0.4f), 0.6f, 0);
	}
	gfx_mode(GM_OPAQUE);
}

// --------------------------------------------------------------------- Hauptfunktion
#ifdef RENDER_STATS
extern long g_softVerts;
#include <stdio.h>
#define STAT(n) do { printf("  %-10s %6ld\n", n, g_softVerts - _sv); _sv = g_softVerts; } while (0)
#else
#define STAT(n)
#endif
void render_world(void) {
#ifdef RENDER_STATS
	long _sv = g_softVerts;
#endif
	const Theme* th = g_lv.th;
	Cam* c = &g.cam;
	V3 eye = c->eye;
	if (c->shake > 0) {
		float s = c->shake * 0.25f;
		eye = v3add(eye, v3(sinf(g.time * 71) * s, sinf(g.time * 53) * s, cosf(g.time * 67) * s));
	}
	s_eye = eye;
	g_lodEye = eye;
	g_heroSword = g.sv.curSword; g_heroShield = g.sv.curShield;
	s_view = m4lookAt(eye, c->target, v3(0, 1, 0));
	s_fwd = v3norm(v3sub(c->target, eye));
	s_right = v3norm(v3cross(s_fwd, v3(0, 1, 0)));
	s_up = v3cross(s_right, s_fwd);
	s_fov = c->fov > 0 ? c->fov : 58;
	gfx_begin3d(&s_view, s_fov, v3(th->sunX, th->sunY, th->sunZ));
	s_ndyn = 0;
	if (th->outdoor) { gfx_fog(th->fog, 0, 0); drawSky(th); }
	STAT("Himmel");
	gfx_fog(th->fog, th->fogStart, th->fogEnd);
	gfx_mode(GM_OPAQUE);
	// Level-Chunks
	for (int i = 0; i < NCH * NCH; i++) {
		Mesh* m = &g_lv.chunk[i];
		if (!m->n) continue;
		V3 ctr = v3scale(v3add(m->bmin, m->bmax), 0.5f);
		float r = v3len(v3sub(m->bmax, ctr));
		if (!visible(ctr, r, th->fogEnd)) continue;
		gfx_draw(m, NULL, 0xFFFFFF, 1, 0);
		Mesh* d = &g_lv.detail[i];
		if (d->n && distXZ(ctr, s_eye) < DETAIL_DIST + r) gfx_draw(d, NULL, 0xFFFFFF, 1, 0);
	}
	STAT("Level");
	drawObjects();
	STAT("Objekte");
	drawSconces();
	flush(GM_ADD);
	STAT("Fackeln");
	drawActors();
	STAT("Figuren");
	drawProj();
	drawWarnings();
	drawLumi();
	// Lava (selbstleuchtend, pulsierend) und Wasser (transparent)
	float pul = 0.85f + 0.15f * sinf(g.time * 2.2f);
	gfx_uv_offset(g.time * 0.02f, g.time * 0.011f);
	for (int i = 0; i < NCH * NCH; i++) {
		Mesh* m = &g_lv.lava[i];
		if (!m->n) continue;
		V3 ctr = v3scale(v3add(m->bmin, m->bmax), 0.5f);
		if (!visible(ctr, v3len(v3sub(m->bmax, ctr)), th->fogEnd)) continue;
		gfx_draw(m, NULL, col_rgb(pul, pul * 0.9f, pul * 0.8f), 1, 0);
	}
	gfx_mode(GM_ALPHA);
	gfx_uv_offset(g.time * 0.045f, g.time * 0.025f);
	for (int i = 0; i < NCH * NCH; i++) {
		Mesh* m = &g_lv.water[i];
		if (!m->n) continue;
		V3 ctr = v3scale(v3add(m->bmin, m->bmax), 0.5f);
		if (!visible(ctr, v3len(v3sub(m->bmax, ctr)), th->fogEnd)) continue;
		gfx_draw(m, NULL, 0xFFFFFF, 0.82f, 0);
	}
	gfx_mode(GM_OPAQUE);
	STAT("Rest");
	drawAmbient();
	drawParticles();
	STAT("Partikel");
	gfx_mode(GM_OPAQUE);
}
