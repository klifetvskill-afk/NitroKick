// 3D-Darstellung: Himmel, Level, Objekte, Figuren mit Posen, Geschosse, Partikel, Schwertspuren
#include "render.h"
#include "gfx.h"
#include <string.h>

static M4 s_view;
static V3 s_eye, s_right, s_up, s_fwd;
static float s_fov = 58;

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

// --------------------------------------------------------------------- Posen
static float kf(float t, float t0, float t1) { return smooth01((t - t0) / (t1 - t0)); }

// Schwungpose: u in [0,1] innerhalb der Aktivphase, wind: 1 = Ausholen
static void swingPose(Pose* ps, int kind, float wind, float u) {
	switch (kind) {
	case 0: // rechts nach links
		ps->armR[0] = -1.35f; ps->armR[2] = lerpf(1.3f, -1.2f, u) * (1 - 0) + 0;
		if (wind > 0) ps->armR[2] = lerpf(0.2f, 1.3f, wind);
		ps->twist = wind > 0 ? -0.6f * wind : lerpf(-0.6f, 0.7f, u);
		ps->wpn = PI / 2; ps->armR[1] = 0.25f;
		break;
	case 1: // von oben
		ps->armR[0] = wind > 0 ? lerpf(-0.6f, -2.9f, wind) : lerpf(-2.9f, -0.45f, u);
		ps->wpn = PI / 2; ps->armR[1] = 0.15f;
		ps->lean = wind > 0 ? -0.15f * wind : lerpf(-0.15f, 0.35f, u);
		break;
	case 2: // links nach rechts
		ps->armR[0] = -1.4f; ps->armR[2] = wind > 0 ? lerpf(0, -1.3f, wind) : lerpf(-1.3f, 1.4f, u);
		ps->twist = wind > 0 ? 0.7f * wind : lerpf(0.7f, -0.8f, u);
		ps->wpn = PI / 2; ps->armR[1] = 0.2f;
		break;
	case 3: // Stoss
		ps->armR[0] = wind > 0 ? lerpf(-0.6f, -1.2f, wind) : -1.55f;
		ps->armR[2] = wind > 0 ? 0.4f * wind : 0.05f;
		ps->wpn = PI / 2; ps->lean = wind > 0 ? -0.1f : 0.25f;
		ps->twist = wind > 0 ? -0.4f * wind : 0.1f;
		break;
	}
}

static void playerPose(const Player* p, Pose* ps) {
	pose_idle(ps, g.time);
	float t = p->t;
	switch (p->st) {
	case PS_MOVE: {
		float spd = p->sprint ? 1.25f : 1;
		float amt = 0;
		// Bewegung aus Phasenaenderung schaetzen
		static float lastPh; amt = clampf((p->walkPh - lastPh) * 7, 0, 1.3f); lastPh = p->walkPh;
		pose_walk(ps, p->walkPh * 1.1f, amt * spd);
		if (p->sprint) { ps->lean += 0.25f; ps->armR[0] = 0.5f; ps->wpn = 1.2f; }
		if (p->blocking) { ps->armL[0] = -1.35f; ps->armL[2] = -0.6f; ps->armL[1] = 0.1f; ps->shd = PI / 2 - 0.2f; }
	} break;
	case PS_ROLL: {
		float u = clampf(t / 0.5f, 0, 1);
		ps->lean = u * 2 * PI; ps->bob = -0.45f * sinf(u * PI);
		ps->armL[0] = ps->armR[0] = -1.0f; ps->legL = ps->legR = -1.2f * sinf(u * PI);
		ps->cape = 0.6f;
	} break;
	case PS_ATK: {
		static const float W[3] = { 0.15f, 0.13f, 0.2f }, A[3] = { 0.12f, 0.12f, 0.15f };
		int c = p->combo;
		static const int kinds[3] = { 0, 1, 2 };
		if (t < W[c]) swingPose(ps, kinds[c], t / W[c], 0);
		else swingPose(ps, kinds[c], 0, clampf((t - W[c]) / A[c], 0, 1));
		ps->legL = 0.35f; ps->legR = -0.3f;
	} break;
	case PS_CHARGE:
		ps->armR[0] = -0.5f; ps->armR[2] = 1.5f; ps->armR[1] = 0.3f; ps->wpn = PI / 2 + 0.2f; ps->twist = -0.9f;
		ps->bob = -0.1f; ps->legL = 0.5f; ps->legR = -0.4f;
		break;
	case PS_SPIN:
		ps->armR[0] = -1.5f; ps->armR[2] = 1.4f; ps->wpn = PI / 2; ps->armL[0] = -1.2f; ps->armL[2] = 1.0f;
		ps->bob = -0.12f; ps->legL = 0.4f; ps->legR = -0.4f;
		break;
	case PS_HEAVY:
		if (t < 0.42f) swingPose(ps, 1, t / 0.42f, 0);
		else swingPose(ps, 1, 0, clampf((t - 0.42f) / 0.14f, 0, 1));
		ps->armL[0] = ps->armR[0] * 0.8f; ps->legL = 0.5f; ps->legR = -0.4f;
		break;
	case PS_HURT: case PS_KNOCK:
		ps->lean = -0.45f * (1 - kf(t, 0.1f, p->st == PS_KNOCK ? 1.0f : 0.45f)); ps->armL[0] = -0.6f; ps->armR[0] = -0.4f; ps->headP = -0.3f;
		if (p->st == PS_KNOCK && t < 0.7f) { ps->lean = -1.3f * sinf(clampf(t / 0.7f, 0, 1) * PI); ps->bob = -0.5f * sinf(clampf(t / 0.7f, 0, 1) * PI); }
		break;
	case PS_DRINK:
		ps->armL[0] = -2.5f * kf(t, 0, 0.35f) * (1 - kf(t, 0.8f, 1.0f)); ps->armL[1] = 0.5f; ps->headP = -0.4f * kf(t, 0.2f, 0.4f);
		break;
	case PS_BOW:
		ps->hideWeapon = 1; ps->bowL = 1;
		ps->armL[0] = -1.5f - p->aimPitch; ps->armL[2] = -0.15f; ps->shd = PI / 2;
		ps->armR[0] = -1.45f - p->aimPitch; ps->armR[2] = -0.6f; ps->armR[1] = 0.6f * clampf(p->draw / 0.4f, 0, 1);
		ps->twist = 0.3f;
		break;
	case PS_THROW:
		ps->armR[0] = t < 0.22f ? lerpf(0, -2.8f, t / 0.22f) : lerpf(-2.8f, -0.9f, clampf((t - 0.22f) / 0.12f, 0, 1));
		ps->hideWeapon = 1;
		break;
	case PS_HOOKSHOT: case PS_HOOKFLY:
		ps->armR[0] = -1.55f; ps->hideWeapon = 1; ps->armL[0] = -0.6f;
		if (p->st == PS_HOOKFLY) { ps->legL = 0.6f; ps->legR = 0.3f; ps->cape = 0.9f; }
		break;
	case PS_RIPOSTE:
		if (t < 0.45f) swingPose(ps, 3, t / 0.45f, 0); else swingPose(ps, 3, 0, 1);
		ps->legL = 0.6f; ps->legR = -0.5f;
		break;
	case PS_FALL:
		ps->armL[0] = ps->armR[0] = -2.6f; ps->legL = 0.4f; ps->legR = -0.3f;
		break;
	case PS_OPEN:
		ps->armL[0] = ps->armR[0] = -1.4f * kf(t, 0, 0.4f); ps->lean = 0.3f * kf(t, 0, 0.3f);
		break;
	case PS_REST:
		ps->bob = -0.42f; ps->legL = -1.5f; ps->legR = 0.2f; ps->lean = 0.25f; ps->headP = 0.3f;
		ps->armR[0] = -0.9f; ps->wpn = 0.2f;
		break;
	case PS_DEAD: {
		float u = kf(t, 0, 0.9f);
		ps->lean = -1.45f * u; ps->bob = -0.75f * u; ps->armL[0] = -2.0f * u; ps->armR[0] = -2.2f * u; ps->legL = 0.2f; ps->legR = -0.2f;
	} break;
	}
}

static void enemyPose(const Actor* a, Pose* ps) {
	pose_idle(ps, g.time + a->home.x);
	static float last[MAX_ACT];
	int idx = (int)(a - g.act);
	float amt = clampf((a->walkPh - last[idx]) * 5, 0, 1.2f);
	last[idx] = a->walkPh;
	int wind = a->st == ES_WIND, act = a->st == ES_ACTIVE;
	float t = a->t;
	switch (a->type) {
	case A_HUSK: case A_BONE: case A_SHADE:
		pose_walk(ps, a->walkPh, amt);
		ps->lean += 0.25f; ps->headP = 0.2f; ps->armL[0] = 0.1f;
		if (wind) swingPose(ps, a->atk == 2 ? 2 : 1, clampf(t / 0.5f, 0, 1), 0);
		if (act) swingPose(ps, a->atk == 2 ? 2 : 1, 0, clampf(t / 0.18f, 0, 1));
		break;
	case A_ARCHER:
		pose_walk(ps, a->walkPh, amt);
		if (wind && a->atk == 0) {
			ps->armR[0] = -1.5f; ps->wpn = 0; ps->armL[0] = -1.45f; ps->armL[2] = 0.7f * clampf(t / 0.6f, 0, 1); ps->twist = -0.3f;
		}
		if ((wind || act) && a->atk == 1) swingPose(ps, 1, wind ? clampf(t / 0.45f, 0, 1) : 0, act ? clampf(t / 0.15f, 0, 1) : 0);
		break;
	case A_KNIGHT:
		pose_walk(ps, a->walkPh, amt * 0.8f);
		ps->armL[0] = -1.1f; ps->armL[2] = -0.5f; ps->shd = PI / 2 - 0.3f; // Schild vorn
		if (wind || act) {
			int k = a->atk == 0 ? 1 : (a->atk == 1 ? 0 : 3);
			static const float W[3] = { 0.85f, 0.7f, 0.65f }, A[3] = { 0.18f, 0.24f, 0.45f };
			swingPose(ps, k, wind ? clampf(t / W[a->atk], 0, 1) : 0, act ? clampf(t / A[a->atk], 0, 1) : 0);
		}
		if (a->st == ES_PARRIED || a->st == ES_STAGGER) { ps->lean = -0.35f; ps->armL[0] = -0.3f; ps->armR[0] = -0.3f; ps->headP = -0.4f; }
		break;
	case A_QUEEN:
		ps->armL[0] = -0.4f; ps->armR[0] = -0.9f; ps->wpn = -0.4f;
		if (wind || a->st == ES_S1) { ps->armR[0] = -2.6f; ps->armL[0] = -2.2f; ps->armL[1] = 0.6f; }
		if (a->st == ES_S2) { ps->armL[0] = ps->armR[0] = -1.5f; ps->armL[1] = 1.2f; ps->armR[1] = 1.2f; }
		if (a->st == ES_STAGGER) { ps->lean = 0.6f; ps->headP = 0.5f; ps->armR[0] = 0.2f; }
		ps->cape = 0.2f + 0.1f * sinf(g.time * 2);
		break;
	case A_COLOSSUS:
		pose_walk(ps, a->walkPh * 0.7f, amt);
		ps->armL[0] = -0.2f; ps->armR[0] = -0.2f; ps->armL[1] = ps->armR[1] = 0.25f;
		if (a->atk == 0 && (wind || act)) {
			float k = wind ? clampf(t / 1.1f, 0, 1) : 0;
			ps->armL[0] = ps->armR[0] = wind ? lerpf(-0.2f, -2.9f, k) : -1.0f;
			ps->lean = wind ? -0.25f * k : 0.6f;
		}
		if (a->atk == 1 && (wind || act)) swingPose(ps, 0, wind ? clampf(t / 0.9f, 0, 1) : 0, act ? clampf(t / 0.35f, 0, 1) : 0);
		if (a->st == ES_S1) { ps->armR[0] = lerpf(0, -2.8f, clampf(t / 0.8f, 0, 1)); }
		if (a->st == ES_STAGGER) { ps->bob = -0.5f; ps->lean = 0.7f; ps->armL[0] = ps->armR[0] = -0.6f; ps->legL = -1.2f; ps->legR = 0.3f; }
		break;
	case A_UMBRA:
		pose_walk(ps, a->walkPh, amt);
		if (wind) swingPose(ps, a->atk == 1 ? 1 : (a->atk == 2 ? 2 : 0), clampf(t / 0.3f, 0, 1), 0);
		if (act) swingPose(ps, a->atk == 1 ? 1 : (a->atk == 2 ? 2 : 0), 0, clampf(t / 0.14f, 0, 1));
		if (a->st == ES_S1) { float u = clampf(t / 0.45f, 0, 1); ps->lean = -u * 2 * PI; ps->bob = -0.45f * sinf(u * PI); }
		if (a->st == ES_S2) { ps->armR[0] = lerpf(-2.6f, -1.0f, clampf(t / 0.6f, 0, 1)); ps->wpn = PI / 2; }
		if (a->st == ES_PARRIED || a->st == ES_STAGGER) { ps->lean = -0.4f; ps->armR[0] = 0.4f; ps->headP = -0.4f; }
		break;
	default:
		break;
	}
	if (a->st == ES_DYING) { float u = clampf(t / 0.8f, 0, 1); ps->lean = -1.2f * u; ps->bob = -0.6f * u; }
}

// --------------------------------------------------------------------- Objekte
static unsigned objLight(V3 p) { return lvl_light_at(p); }

static int openSide(int cx, int cz) {
	const int dx[4] = { 0, 1, 0, -1 }, dz[4] = { 1, 0, -1, 0 };
	for (int k = 0; k < 4; k++) if (lvl_is_floorlike(lvl_cell(cx + dx[k], cz + dz[k])->type)) return k;
	return 0;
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
			M4 f = m4trsY(v3add(o->p, v3(0, 1.32f, 0)), g.time * 3, lit ? 1.4f + 0.15f * sinf(g.time * 9) : 0.5f);
			gfx_mode(GM_ADD); gfx_draw(&g_om[OM_FLAME], &f, lit ? 0xFFFFFF : 0x6060A0, 1, 0); gfx_mode(GM_OPAQUE);
			billboard(v3add(o->p, v3(0, 1.6f, 0)), lit ? 1.6f : 0.6f, 0xFFA040, lit ? 0.5f : 0.2f);
		} break;
		case O_POT: m = m4trsY(o->p, o->cx * 1.3f, 1); gfx_draw(&g_om[OM_POT], &m, L, 1, 1); break;
		case O_HOOK: m = m4trsY(o->p, 0, 1); gfx_draw(&g_om[OM_HOOKPOST], &m, L, 1, 1); billboard(v3add(o->p, v3(0, 2.4f, 0)), 0.45f, 0xFFD060, 0.35f + 0.2f * sinf(g.time * 3)); break;
		case O_BRAZIER: {
			m = m4trsY(o->p, 0, 1); gfx_draw(&g_om[OM_BRAZIER], &m, L, 1, 1);
			M4 f = m4trsY(v3add(o->p, v3(0, 1.3f, 0)), g.time * 2 + o->cx, 1.3f + 0.2f * sinf(g.time * 11 + o->cz));
			gfx_mode(GM_ADD); gfx_draw(&g_om[OM_FLAME], &f, 0xFFFFFF, 1, 0); gfx_mode(GM_OPAQUE);
			billboard(v3add(o->p, v3(0, 1.6f, 0)), 1.3f, 0xFF7020, 0.35f);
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

static void drawActors(void) {
	Player* p = &g.pl;
	gfx_light(0.55f, 0.65f);
	// Schatten zuerst (transparent, ohne Tiefe schreiben)
	gfx_mode(GM_ALPHA);
	shadowAt(p->p, 0.6f);
	for (int i = 0; i < g.nact; i++) {
		Actor* a = &g.act[i];
		if (!a->alive || a->type == A_WISP) continue;
		if (distXZ(a->p, s_eye) > 45) continue;
		shadowAt(a->p, actor_radius(a) * 1.3f + 0.15f);
	}
	gfx_mode(GM_OPAQUE);
	// Spieler
	{
		Pose ps; playerPose(p, &ps);
		static unsigned pl; static int plT;
		if (!pl || ++plT > 4) { pl = lvl_light_at(p->p); plT = 0; }
		unsigned L = flashTint(pl, p->flash);
		float yaw = p->yaw;
		hum_draw(HM_HERO, &ps, p->p, yaw, 1, L, 1, &p->tip, &p->base);
		// Schwertspur
		int swinging = (p->st == PS_ATK && p->t > 0.1f && p->t < 0.4f) || p->st == PS_SPIN || (p->st == PS_HEAVY && p->t > 0.38f && p->t < 0.6f) || (p->st == PS_RIPOSTE && p->t > 0.4f && p->t < 0.6f);
		if (swinging) {
			for (int k = 7; k > 0; k--) { p->trail[k][0] = p->trail[k - 1][0]; p->trail[k][1] = p->trail[k - 1][1]; }
			p->trail[0][0] = p->base; p->trail[0][1] = p->tip;
			if (p->ntrail < 8) p->ntrail++;
		} else p->ntrail = 0;
		if (p->ntrail > 1) {
			for (int k = 0; k + 1 < p->ntrail; k++) {
				float a0 = 0.55f * (1 - (float)k / p->ntrail), a1 = 0.55f * (1 - (float)(k + 1) / p->ntrail);
				dquad(p->trail[k][0], p->trail[k + 1][0], p->trail[k + 1][1], p->trail[k][1], p->st == PS_SPIN ? 0xA0D0FF : 0xE0E8FF, a0 * 0.2f, a1 * 0.2f, a1, a0);
			}
			flush(GM_ADD);
		}
		if (p->st == PS_CHARGE && p->t > 0.42f) { billboard(p->tip, 0.5f, 0xA0D0FF, 0.7f); flush(GM_ADD); }
		// Enterhaken-Kette
		if (p->st == PS_HOOKSHOT || p->st == PS_HOOKFLY) {
			V3 hand = v3add(p->p, v3(sinf(yaw) * 0.3f - cosf(yaw) * 0.25f, 1.35f, cosf(yaw) * 0.3f + sinf(yaw) * 0.25f));
			V3 d = v3sub(p->hookP, hand);
			V3 side = v3scale(v3norm(v3cross(d, v3(0, 1, 0))), 0.03f);
			dquad(v3sub(hand, side), v3add(hand, side), v3add(p->hookP, side), v3sub(p->hookP, side), 0xC0B080, 1, 1, 1, 1);
			dquad(v3sub(hand, v3(0, 0.03f, 0)), v3add(hand, v3(0, 0.03f, 0)), v3add(p->hookP, v3(0, 0.03f, 0)), v3sub(p->hookP, v3(0, 0.03f, 0)), 0xA09060, 1, 1, 1, 1);
			flush(GM_OPAQUE);
			M4 hm = m4trsY(p->hookP, yaw, 1);
			gfx_draw(&g_om[OM_HOOK], &hm, 0xFFFFFF, 1, 1);
		}
	}
	for (int i = 0; i < g.nact; i++) {
		Actor* a = &g.act[i];
		if (!a->alive) continue;
		float big = a->type == A_COLOSSUS ? 6 : (a->type == A_STAG ? 4 : 1.5f);
		if (!visible(v3add(a->p, v3(0, big * 0.5f, 0)), big + 1, g_lv.th->fogEnd + 6)) continue;
		a->lightT -= 1 / 30.0f;
		if (!a->light || a->lightT <= 0) { a->light = lvl_light_at(a->p) | 0x1000000; a->lightT = 0.25f + (i % 5) * 0.02f; }
		unsigned L = flashTint(a->light & 0xFFFFFF, a->flash);
		float alpha = 1;
		V3 pos = a->p;
		if (a->st == ES_DYING) { alpha = 1 - clampf(a->t / (a->type >= A_STAG && a->type <= A_UMBRA ? 2.5f : 1.0f), 0, 1); pos.y -= (1 - alpha) * 0.6f; }
		if (alpha < 1) gfx_mode(GM_ALPHA);
		Pose ps; enemyPose(a, &ps);
		switch (a->type) {
		case A_HUSK: hum_draw(HM_HUSK, &ps, pos, a->yaw, 1, L, alpha, &a->tip, &a->base); break;
		case A_BONE: hum_draw(HM_ARCHER, &ps, pos, a->yaw, 0.95f, col_mix(L, 0xC0D0FF, 0.3f), alpha, &a->tip, &a->base); break;
		case A_ARCHER: hum_draw(HM_ARCHER, &ps, pos, a->yaw, 1, L, alpha, &a->tip, &a->base); break;
		case A_KNIGHT: hum_draw(HM_KNIGHT, &ps, pos, a->yaw, 1, L, alpha, &a->tip, &a->base); break;
		case A_HOUND: {
			float lean = a->st == ES_WIND ? 0.25f : (a->st == ES_ACTIVE ? -0.35f : 0);
			quad_draw(QM_HOUND, a->walkPh * 1.4f, a->st == ES_WIND ? 0.4f : 0, lean, pos, a->yaw, 1, L, alpha, NULL);
		} break;
		case A_STAG: {
			float lean = a->st == ES_S3 ? -0.9f * sinf(clampf(a->t / 0.85f, 0, 1) * PI * 0.5f) * (a->done ? 0 : 1) : 0;
			float headP = (a->st == ES_S1 || a->st == ES_S2) ? 0.6f : (a->st == ES_WIND ? 0.5f : (a->st == ES_ACTIVE ? -0.4f : 0));
			if (a->st == ES_STAGGER) { headP = 0.8f; lean = 0.2f; }
			V3 hp;
			quad_draw(QM_STAG, a->walkPh * 0.9f, headP, lean, pos, a->yaw, 1, L, alpha, &hp);
			if (a->st == ES_S1 || a->st == ES_S2) billboard(hp, 0.6f, 0x80FF60, 0.8f);
			if (a->st == ES_S3 && a->done) {
				float r = 1.5f + (a->t - 0.85f) * 11;
				M4 rm = m4trsY(v3add(a->p, v3(0, 0.15f, 0)), 0, r);
				gfx_mode(GM_ADD); gfx_draw(&g_om[OM_RING], &rm, 0xC0A060, 0.8f, 0); gfx_mode(GM_OPAQUE);
			}
		} break;
		case A_WISP: {
			V3 c = v3add(pos, v3(0, 1.4f + 0.2f * sinf(g.time * 3 + a->home.x), 0));
			float s = a->st == ES_WIND ? 0.35f + a->t * 0.4f : 0.3f;
			unsigned col = a->st == ES_WIND && ((int)(a->t * 12) & 1) ? 0xFFFFFF : 0x60C0FF;
			M4 m = m4trsY(c, 0, s);
			gfx_mode(GM_ADD); gfx_draw(&g_om[OM_ORB], &m, col, alpha, 0); gfx_mode(GM_OPAQUE);
			billboard(c, s * 3.5f, 0x4090FF, 0.5f * alpha);
		} break;
		case A_QUEEN: {
			V3 fp = v3add(pos, v3(0, (a->st == ES_STAGGER ? 0.2f : 1.0f + 0.15f * sinf(g.time * 1.7f)), 0));
			hum_draw(HM_QUEEN, &ps, fp, a->yaw, 1, col_mix(L, 0xB0C0FF, 0.25f), alpha, &a->tip, &a->base);
			billboard(a->tip, 0.45f, 0x80C0FF, 0.7f);
			if (a->barrier > 0 && a->st != ES_DYING) {
				M4 bm = m4trsY(v3add(fp, v3(0, 1.4f, 0)), g.time, 1.6f);
				gfx_mode(GM_ADD);
				M4 sc = m4scale(1, 1.4f, 1); M4 bb = m4mul(&bm, &sc);
				gfx_draw(&g_om[OM_ORB], &bb, 0x3050A0, 0.25f + 0.08f * sinf(g.time * 5), 0);
				gfx_mode(GM_OPAQUE);
			}
		} break;
		case A_COLOSSUS: {
			hum_draw(HM_COLOSSUS, &ps, pos, a->yaw, 1, col_mix(L, 0xFFB080, 0.2f), alpha, &a->tip, &a->base);
			if (a->aux > 0 || a->st == ES_STAGGER) {
				V3 core = v3add(pos, v3(sinf(a->yaw) * 0.7f, (a->st == ES_STAGGER ? 2.6f : 3.6f), cosf(a->yaw) * 0.7f));
				billboard(core, 1.4f + 0.3f * sinf(g.time * 10), 0xFF8020, 0.8f);
			}
		} break;
		case A_UMBRA: case A_SHADE: {
			unsigned dark = a->type == A_SHADE ? 0x302040 : 0x1C1828;
			if (a->st == ES_S3 && a->t < 0.55f) break;
			hum_draw(HM_HERO, &ps, pos, a->yaw, 1, flashTint(dark, a->flash), alpha * (a->type == A_SHADE ? 0.8f : 1), &a->tip, &a->base);
			// Schattenaura
			gfx_mode(GM_ADD);
			hum_draw(HM_HERO, &ps, v3add(pos, v3(0, -0.03f, 0)), a->yaw, 1.07f, 0x8030FF, 0.35f * alpha, NULL, NULL);
			gfx_mode(alpha < 1 ? GM_ALPHA : GM_OPAQUE);
			// rote Augen
			V3 eye = v3add(pos, v3(sinf(a->yaw) * 0.14f, 1.62f + ps.bob, cosf(a->yaw) * 0.14f));
			billboard(eye, 0.18f, 0xFF2030, 0.95f * alpha);
			if (a->type == A_UMBRA) billboard(v3add(pos, v3(0, 1.0f, 0)), 1.6f, 0x5010A0, 0.25f * alpha);
		} break;
		case A_NPC: {
			int model = a->npc == 1 ? HM_MERCHANT : (a->npc >= 3 ? HM_SPIRIT : HM_MIRA);
			if (a->npc >= 3) gfx_mode(GM_ADD);
			hum_draw(model, &ps, pos, a->yaw, 1, a->npc >= 3 ? 0x6080C0 : L, a->npc >= 3 ? 0.6f : 1, NULL, NULL);
			gfx_mode(GM_OPAQUE);
		} break;
		}
		gfx_mode(GM_OPAQUE);
		// Parade-Zustand: Funken ueber dem Kopf
		if (a->st == ES_PARRIED && ((int)(g.time * 10) & 1)) billboard(v3add(a->p, v3(0, actor_height(a) + 0.2f, 0)), 0.3f, 0xFFE080, 0.9f);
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
	for (int pass = 0; pass < 2; pass++) {
		for (int i = 0; i < MAX_PART; i++) {
			Part* q = &g.pt[i];
			if (q->life <= 0 || q->add != pass) continue;
			float k = q->life / q->max;
			billboard(q->p, q->size * (pass ? (0.5f + 0.5f * k) : 1), q->col, pass ? k : k * 0.9f);
			if (s_ndyn > MAXDYN - 20) flush(pass ? GM_ADD : GM_ALPHA);
		}
		flush(pass ? GM_ADD : GM_ALPHA);
	}
}

// Dornen-/Lava-Warnung der Bosse
static void drawWarnings(void) {
	for (int i = 0; i < g.nact; i++) {
		Actor* a = &g.act[i];
		if (!a->alive || !a->phase || (a->type != A_STAG && a->type != A_COLOSSUS) || a->tgt.y < -500) continue;
		M4 m = m4trsY(v3add(a->tgt, v3(0, 0.08f, 0)), g.time * 2, 1.7f);
		gfx_mode(GM_ADD);
		gfx_draw(&g_om[OM_RING], &m, a->type == A_STAG ? 0x60C030 : 0xFF5010, 0.6f + 0.4f * sinf(g.time * 20), 0);
		gfx_mode(GM_OPAQUE);
	}
}

// --------------------------------------------------------------------- Hauptfunktion
void render_world(void) {
	const Theme* th = g_lv.th;
	Cam* c = &g.cam;
	V3 eye = c->eye;
	if (c->shake > 0) {
		float s = c->shake * 0.25f;
		eye = v3add(eye, v3(sinf(g.time * 71) * s, sinf(g.time * 53) * s, cosf(g.time * 67) * s));
	}
	s_eye = eye;
	s_view = m4lookAt(eye, c->target, v3(0, 1, 0));
	s_fwd = v3norm(v3sub(c->target, eye));
	s_right = v3norm(v3cross(s_fwd, v3(0, 1, 0)));
	s_up = v3cross(s_right, s_fwd);
	s_fov = c->fov > 0 ? c->fov : 58;
	gfx_begin3d(&s_view, s_fov, v3(th->sunX, th->sunY, th->sunZ));
	s_ndyn = 0;
	if (th->outdoor) { gfx_fog(th->fog, 0, 0); drawSky(th); }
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
	}
	drawObjects();
	drawActors();
	drawProj();
	drawWarnings();
	// Lava (selbstleuchtend, pulsierend) und Wasser (transparent)
	float pul = 0.85f + 0.15f * sinf(g.time * 2.2f);
	for (int i = 0; i < NCH * NCH; i++) {
		Mesh* m = &g_lv.lava[i];
		if (!m->n) continue;
		V3 ctr = v3scale(v3add(m->bmin, m->bmax), 0.5f);
		if (!visible(ctr, v3len(v3sub(m->bmax, ctr)), th->fogEnd)) continue;
		gfx_draw(m, NULL, col_rgb(pul, pul * 0.9f, pul * 0.8f), 1, 0);
	}
	gfx_mode(GM_ALPHA);
	for (int i = 0; i < NCH * NCH; i++) {
		Mesh* m = &g_lv.water[i];
		if (!m->n) continue;
		V3 ctr = v3scale(v3add(m->bmin, m->bmax), 0.5f);
		if (!visible(ctr, v3len(v3sub(m->bmax, ctr)), th->fogEnd)) continue;
		gfx_draw(m, NULL, 0xFFFFFF, 0.82f, 0);
	}
	gfx_mode(GM_OPAQUE);
	// Glut in der Luft (Atmosphaere)
	{
		unsigned ec = g_lv.id == MAP_ASH ? 0xFF6020 : (g_lv.id == MAP_CRYPT ? 0x6090FF : (g_lv.id == MAP_TOWER ? 0x9050FF : 0xFFA060));
		for (int i = 0; i < 26; i++) {
			float s = i * 12.9898f;
			float x = fmodf(sinf(s) * 437.5f + g.time * (0.3f + 0.1f * (i % 3)), 24) - 12;
			float z = fmodf(cosf(s * 1.3f) * 251.3f + g.time * 0.2f, 24) - 12;
			float y = fmodf(g.time * (0.4f + 0.05f * (i % 5)) + i * 0.7f, 6);
			V3 p = v3add(g.pl.p, v3(x, y, z));
			billboard(p, 0.06f, ec, 0.8f * sinf(y / 6 * PI));
		}
		flush(GM_ADD);
	}
	drawParticles();
	gfx_mode(GM_OPAQUE);
}
