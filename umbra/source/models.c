// Figuren: abgerundete Gelenkmodelle (Becken, Oberkoerper, Kopf, Haar, Ober-/Unterarm, Ober-/Unterschenkel)
#include "models.h"
#include "gfx.h"
#include <string.h>

typedef struct { Mesh m, g; } Part; // g: leuchtende Teile (additiv, unbeleuchtet)

typedef struct {
	Part pelvis, chest, head, hair, uarm[2], farm[2], thigh, shin, weapon, shield, cape, bow;
	float hipH, spineY, neckY, hairY, shX, shY, uaLen, faLen, hipX, thLen;
	int robe, shieldOn, capeOn, legsOn;
	V3 tip, base;
	unsigned glowCol;
} Hum;
static Hum s_humL[2][HM_COUNT];
static Hum* s_hum = s_humL[0];
V3 g_lodEye;
int g_forceLod = -1;

typedef struct {
	Part body, head, upper, lower, tail, tail2;
	float bodyY, legX, legZf, legZb, upLen, neckY, neckZ, tailZ;
	unsigned glowCol;
} Quad;
static Quad s_quadL[2][QM_COUNT];
static Quad* s_quad = s_quadL[0];

static void up(Mesh* m) { mesh_bounds(m); gfx_upload(m); }
static void upP(Part* p) { up(&p->m); up(&p->g); }
static void initP(Part* p) { mesh_init(&p->m); mesh_init(&p->g); }

// ----------------------------------------------------------- Posen
void pose_base(Pose* ps) {
	memset(ps, 0, sizeof(*ps));
	ps->armL[1] = 0.12f; ps->armR[1] = 0.12f;
	ps->elbowL = -0.25f; ps->elbowR = -0.35f;
	ps->wpn = 0.6f; ps->shd = 0.15f;
	ps->kneeL = ps->kneeR = 0.05f;
}
void pose_blend(Pose* cur, const Pose* t, float k) {
	float* a = (float*)cur; const float* b = (const float*)t;
	for (int i = 0; i < POSE_NF; i++) a[i] += (b[i] - a[i]) * k;
	cur->hideWeapon = t->hideWeapon; cur->bowL = t->bowL; cur->stowed = t->stowed;
}

// ----------------------------------------------------------- Bausteine
static float hsh(int a, int b) { unsigned h = a * 374761393u + b * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0f; }

// Klinge entlang +z mit Rautenquerschnitt, Parierstange, Griff, Knauf
void mdl_blade(Mesh* m, float len, float w, unsigned metal, unsigned hilt, int big) {
	int ot = g_meshTile;
	g_meshTile = TX_WHITE;
	float th = w * 0.28f, z0 = 0.07f;
	unsigned guard = big ? 0x505058 : 0xC09848;
	mesh_capsule(m, v3(0, 0, -0.15f * (big ? 1.4f : 1)), v3(0, 0, 0.03f), 0.021f * (big ? 1.3f : 1), 0.021f * (big ? 1.3f : 1), 6, hilt);
	mesh_ellipsoid(m, v3(0, 0, -0.17f * (big ? 1.4f : 1)), v3(0.032f, 0.032f, 0.03f), 6, 4, guard);
	float gw = big ? 0.2f : 0.13f;
	mesh_capsule(m, v3(-gw, 0, 0.045f), v3(gw, 0, 0.045f), 0.02f, 0.02f, 6, guard);
	mesh_ellipsoid(m, v3(-gw, 0, 0.055f), v3(0.028f, 0.028f, 0.028f), 6, 4, guard);
	mesh_ellipsoid(m, v3(gw, 0, 0.055f), v3(0.028f, 0.028f, 0.028f), 6, 4, guard);
	// Klinge: 4 Flaechen (Mittelgrat oben/unten, Schneiden links/rechts) + Spitze
	g_meshTile = TX_METAL; g_meshUVScale = 0.4f;
	float tip = len + w * 2.4f;
	V3 L0 = v3(-w, 0, z0), R0 = v3(w, 0, z0), U0 = v3(0, th, z0), D0 = v3(0, -th, z0);
	V3 L1 = v3(-w * 0.85f, 0, len), R1 = v3(w * 0.85f, 0, len), U1 = v3(0, th * 0.9f, len), D1 = v3(0, -th * 0.9f, len), T = v3(0, 0, tip);
	unsigned c1 = metal, c2 = col_mul(metal, 0.78f);
	mesh_quad(m, L0, U0, U1, L1, c1); mesh_quad(m, U0, R0, R1, U1, c2);
	mesh_quad(m, R0, D0, D1, R1, c1); mesh_quad(m, D0, L0, L1, D1, c2);
	mesh_tri(m, L1, U1, T, c1); mesh_tri(m, U1, R1, T, c2); mesh_tri(m, R1, D1, T, c1); mesh_tri(m, D1, L1, T, c2);
	// Hohlkehle (dunkler Streifen)
	g_meshTile = TX_WHITE; g_meshUVScale = 1;
	mesh_quad(m, v3(-w * 0.18f, th * 0.62f, z0 + 0.04f), v3(w * 0.18f, th * 0.62f, z0 + 0.04f), v3(w * 0.12f, th * 0.55f, len * 0.7f), v3(-w * 0.12f, th * 0.55f, len * 0.7f), col_mul(metal, 0.55f));
	g_meshTile = ot;
}

// Kopf mit Gesicht; dy = Hoehe der Kopfmitte ueber dem Halsgelenk
static void face(Mesh* m, float s, unsigned skin, unsigned iris, unsigned brow, int young) {
	V3 c = v3(0, 0.12f * s, 0);
	mesh_ellipsoid(m, c, v3(0.105f * s, 0.125f * s, 0.112f * s), 12, 8, skin);
	mesh_ellipsoid(m, v3(0, 0.065f * s, 0.022f * s), v3(0.084f * s, 0.072f * s, 0.088f * s), 10, 6, skin);
	mesh_ellipsoid(m, v3(0, 0.103f * s, 0.108f * s), v3(0.017f * s, 0.027f * s, 0.02f * s), 6, 4, col_mul(skin, 0.95f));
	for (int sd = -1; sd <= 1; sd += 2) {
		mesh_ellipsoid(m, v3(sd * 0.104f * s, 0.11f * s, -0.005f * s), v3(0.017f * s, 0.033f * s, 0.024f * s), 6, 4, col_mul(skin, 0.93f));
		float ex = sd * 0.041f * s, ey = 0.127f * s;
		mesh_ellipsoid(m, v3(ex, ey, 0.094f * s), v3(0.025f * s, (young ? 0.02f : 0.016f) * s, 0.012f * s), 6, 3, 0xF2EEE8);
		mesh_ellipsoid(m, v3(ex, ey - 0.001f * s, 0.103f * s), v3(0.013f * s, 0.015f * s, 0.006f * s), 5, 3, iris);
		mesh_ellipsoid(m, v3(ex, ey - 0.001f * s, 0.108f * s), v3(0.006f * s, 0.007f * s, 0.003f * s), 4, 2, 0x101018);
		mesh_capsule(m, v3(sd * 0.018f * s, 0.153f * s, 0.106f * s), v3(sd * 0.066f * s, 0.157f * s, 0.094f * s), 0.008f * s, 0.006f * s, 5, brow);
	}
	mesh_capsule(m, v3(-0.019f * s, 0.048f * s, 0.104f * s), v3(0.019f * s, 0.048f * s, 0.104f * s), 0.0045f * s, 0.0045f * s, 5, col_mul(skin, 0.62f));
}

// halblanges, abgerundetes Haar (eigenes Teil fuer Nachschwingen); Drehpunkt oben am Kopf
static void hairSemiLong(Mesh* m, float s, unsigned hair, float hy) {
	V3 o = v3(0, -hy, 0); // relativ zum Drehpunkt
	mesh_ellipsoid(m, v3add(o, v3(0, 0.175f * s, -0.02f * s)), v3(0.114f * s, 0.098f * s, 0.122f * s), 12, 7, hair);
	// Straehnen rundherum (hinten und seitlich), vorn frei
	for (int i = 0; i < 9; i++) {
		float a = (-150 + i * 37.5f) * PI / 180;
		if (fabsf(a) < 0.62f) continue;
		float jitter = (hsh(i, 3) - 0.5f) * 0.02f;
		V3 a0 = v3(sinf(a) * 0.098f * s, 0.2f * s, cosf(a) * 0.1f * s - 0.02f * s);
		float low = fabsf(a) > 2.2f ? -0.005f : 0.02f;
		V3 a1 = v3(sinf(a) * (0.128f + jitter) * s, (low + jitter) * s, cosf(a) * 0.118f * s - 0.03f * s);
		mesh_capsule(m, v3add(o, a0), v3add(o, a1), 0.042f * s, 0.018f * s, 5, col_mul(hair, 0.92f + 0.12f * hsh(i, 9)));
	}
	// Pony
	for (int i = 0; i < 5; i++) {
		float x = (-0.07f + i * 0.035f) * s;
		mesh_capsule(m, v3add(o, v3(x * 0.8f, 0.235f * s, 0.06f * s)), v3add(o, v3(x + 0.012f * s, 0.158f * s, 0.106f * s)), 0.027f * s, 0.011f * s, 6, col_mul(hair, 0.95f + 0.1f * hsh(i, 4)));
	}
}

// Rock mit leicht ausgefranstem Saum (Drehkoerper-Streifen mit Zickzack unten)
static void skirt(Mesh* m, float r0, float r1, float y0, float y1, float sz, int seg, float rag, unsigned col) {
	for (int k = 0; k < seg; k++) {
		float a0 = 2 * PI * k / seg, a1 = 2 * PI * (k + 1) / seg;
		float d0 = rag * hsh(k, 7), d1 = rag * hsh((k + 1) % seg, 7);
		V3 t0 = v3(cosf(a0) * r0, y0, sinf(a0) * r0 * sz), t1 = v3(cosf(a1) * r0, y0, sinf(a1) * r0 * sz);
		V3 b0 = v3(cosf(a0) * r1, y1 - d0, sinf(a0) * r1 * sz), b1 = v3(cosf(a1) * r1, y1 - d1, sinf(a1) * r1 * sz);
		float dr = r1 - r0, dy = y1 - y0, l = sqrtf(dr * dr + dy * dy);
		float nr = -dy / l, ny = dr / l;
		if (ny < 0) { nr = -nr; ny = -ny; }
		V3 n0 = v3norm(v3(cosf(a0) * nr, ny, sinf(a0) * nr / sz)), n1 = v3norm(v3(cosf(a1) * nr, ny, sinf(a1) * nr / sz));
		n0 = v3norm(v3(cosf(a0), 0.25f, sinf(a0))); n1 = v3norm(v3(cosf(a1), 0.25f, sinf(a1)));
		mesh_vst(m, t0, n0, col, 1, 0, 0); mesh_vst(m, b0, n0, col, 1, 0, 1); mesh_vst(m, b1, n1, col, 1, 1, 1);
		mesh_vst(m, t0, n0, col, 1, 0, 0); mesh_vst(m, b1, n1, col, 1, 1, 1); mesh_vst(m, t1, n1, col, 1, 1, 0);
	}
}

// Riemen ueber die Brust: folgt der Oberflaeche eines elliptischen Rumpfes (Radius r(y), Tiefe sz)
static float torsoR(const float* prof, int n, float y) {
	for (int i = 0; i + 1 < n; i++) {
		float y0 = prof[i * 2 + 1], y1 = prof[i * 2 + 3];
		if (y >= y0 && y <= y1) return lerpf(prof[i * 2], prof[i * 2 + 2], (y - y0) / (y1 - y0));
	}
	return prof[0];
}
static void strap(Mesh* m, const float* prof, int n, float sz, float x0, float y0, float x1, float y1, int back, float w, unsigned col) {
	V3 prev = v3(0, 0, 0);
	for (int i = 0; i <= 5; i++) {
		float t = i / 5.0f, x = lerpf(x0, x1, t), y = lerpf(y0, y1, t);
		float r = torsoR(prof, n, y) + 0.012f;
		float zz = sz * r * sqrtf(fmaxf(0.05f, 1 - (x / r) * (x / r)));
		V3 p = v3(x, y, back ? -zz : zz);
		if (i) mesh_capsule(m, prev, p, w, w, 4, col);
		prev = p;
	}
}

// Arm (Oberarm / Unterarm mit Hand)
static void armParts(Hum* h, float s, unsigned skin, unsigned sleeve, float sleeveLen, unsigned bracer, unsigned hand, float thick) {
	for (int sd = 0; sd < 2; sd++) {
		Mesh* ua = &h->uarm[sd].m; Mesh* fa = &h->farm[sd].m;
		mesh_capsule(ua, v3(0, 0, 0), v3(0, -h->uaLen, 0), 0.05f * s * thick, 0.043f * s * thick, 8, skin);
		if (sleeveLen > 0) {
			float p[] = { 0.07f * s * thick, 0.03f * s, 0.067f * s * thick, -0.04f * s, 0.062f * s * thick, -sleeveLen * s, 0.05f * s * thick, -sleeveLen * s - 0.015f * s };
			mesh_lathe(ua, v3(0, 0, 0), p, 4, 8, 1, 1, sleeve);
		}
		mesh_capsule(fa, v3(0, 0, 0), v3(0, -h->faLen + 0.02f * s, 0), 0.041f * s * thick, 0.033f * s * thick, 8, skin);
		if (bracer) {
			float p[] = { 0.038f * s * thick, -0.09f * s, 0.046f * s * thick, -0.11f * s, 0.044f * s * thick, -0.22f * s, 0.036f * s * thick, -0.24f * s };
			mesh_lathe(fa, v3(0, 0, 0), p, 4, 8, 1, 1, bracer);
		}
		mesh_ellipsoid(fa, v3(0, -h->faLen - 0.02f * s, 0.006f * s), v3(0.034f * s * thick, 0.046f * s * thick, 0.03f * s * thick), 8, 5, hand);
		mesh_capsule(fa, v3((sd ? 0.025f : -0.025f) * s, -h->faLen - 0.0f * s, 0.02f * s), v3((sd ? 0.03f : -0.03f) * s, -h->faLen - 0.04f * s, 0.035f * s), 0.011f * s, 0.009f * s, 5, hand);
	}
}

static void legParts(Hum* h, float s, unsigned pants, unsigned boot, float thick, int cuff) {
	Mesh* th = &h->thigh.m; Mesh* sh = &h->shin.m;
	mesh_capsule(th, v3(0, 0.02f * s, 0), v3(0, -h->thLen, 0), 0.076f * s * thick, 0.056f * s * thick, 8, pants);
	float L = h->hipH - h->thLen;
	mesh_capsule(sh, v3(0, 0, 0), v3(0, -L + 0.08f * s, 0), 0.054f * s * thick, 0.041f * s * thick, 8, pants);
	float b[] = { 0.058f * s * thick, -0.16f * s, 0.062f * s * thick, -0.18f * s, 0.055f * s * thick, -0.26f * s, 0.05f * s * thick, -L + 0.06f * s, 0.052f * s * thick, -L + 0.02f * s, 0.045f * s * thick, -L };
	mesh_lathe(sh, v3(0, 0, 0), b, 6, 8, 1, 1, boot);
	if (cuff) mesh_torus(sh, v3(0, -0.165f * s, 0), 0.06f * s * thick, 0.016f * s, 8, 3, col_mul(boot, 1.15f));
	mesh_ellipsoid(sh, v3(0, -L + 0.035f * s, 0.045f * s), v3(0.05f * s * thick, 0.038f * s, 0.102f * s), 8, 5, boot);
	mesh_ellipsoid(sh, v3(0, -L + 0.006f * s, 0.04f * s), v3(0.052f * s * thick, 0.01f * s, 0.106f * s), 8, 3, col_mul(boot, 0.6f));
}

static void initHum(Hum* h, float s) {
	memset(h, 0, sizeof(*h));
	Part* parts[] = { &h->pelvis, &h->chest, &h->head, &h->hair, &h->uarm[0], &h->uarm[1], &h->farm[0], &h->farm[1], &h->thigh, &h->shin, &h->weapon, &h->shield, &h->cape, &h->bow };
	for (unsigned i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) initP(parts[i]);
	h->hipH = 0.9f * s; h->thLen = 0.43f * s; h->spineY = 0.08f * s; h->neckY = 0.5f * s; h->hairY = 0.24f * s;
	h->shX = 0.2f * s; h->shY = 0.4f * s; h->uaLen = 0.28f * s; h->faLen = 0.27f * s; h->hipX = 0.095f * s;
	h->legsOn = 1;
	h->glowCol = 0xFFFFFF;
}

static void upHum(Hum* h) {
	Part* parts[] = { &h->pelvis, &h->chest, &h->head, &h->hair, &h->uarm[0], &h->uarm[1], &h->farm[0], &h->farm[1], &h->thigh, &h->shin, &h->weapon, &h->shield, &h->cape, &h->bow };
	for (unsigned i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) upP(parts[i]);
}

// Rundschild mit Metallrand und Emblem (Flaeche nach +z)
static void roundShieldT(Mesh* m, float s, unsigned wood, unsigned rim, unsigned emblem, int faceTile) {
	Mesh t; mesh_init(&t);
	float p[] = { 0, 0.045f * s, 0.12f * s, 0.04f * s, 0.21f * s, 0.026f * s, 0.27f * s, 0.008f * s, 0.28f * s, -0.008f * s, 0.25f * s, -0.02f * s, 0, -0.026f * s };
	g_meshTile = faceTile;
	mesh_lathe(&t, v3(0, 0, 0), p, 7, 12, 1, 1, wood);
	g_meshTile = TX_METAL;
	mesh_torus(&t, v3(0, 0, 0), 0.275f * s, 0.02f * s, 12, 4, rim);
	mesh_ellipsoid(&t, v3(0, 0.045f * s, 0), v3(0.06f * s, 0.03f * s, 0.06f * s), 8, 4, rim);
	g_meshTile = TX_WHITE;
	// Emblem: verfinsterte Sonne
	mesh_torus(&t, v3(0, 0.04f * s, 0), 0.13f * s, 0.016f * s, 12, 3, emblem);
	for (int i = 0; i < 6; i++) {
		float a = i * PI / 3;
		mesh_capsule(&t, v3(cosf(a) * 0.15f * s, 0.035f * s, sinf(a) * 0.15f * s), v3(cosf(a) * 0.2f * s, 0.028f * s, sinf(a) * 0.2f * s), 0.012f * s, 0.006f * s, 5, emblem);
	}
	M4 r = m4rotX(PI / 2);
	mesh_append(m, &t, &r, 0xFFFFFF);
	mesh_free(&t);
}

static void roundShield(Mesh* m, float s, unsigned wood, unsigned rim, unsigned emblem) { roundShieldT(m, s, wood, rim, emblem, TX_WOOD); }

// ----------------------------------------------------------- Kaufbare Ausruestung des Helden
#define HSW 4
#define HSH 4
static Part s_heroSw[2][HSW], s_heroSh[2][HSH];
static V3 s_heroTip[HSW];
static M4 s_sheathM, s_backM; // Scheide (Becken-Raum) und Schild auf dem Ruecken (Oberkoerper-Raum)
int g_heroSword, g_heroShield;

static void buildHeroGear(int lod) {
	for (int i = 0; i < HSW; i++) initP(&s_heroSw[lod][i]);
	for (int i = 0; i < HSH; i++) initP(&s_heroSh[lod][i]);
	Mesh* m; Mesh* gl;
	// 0 Wanderklinge
	mdl_blade(&s_heroSw[lod][0].m, 0.82f, 0.042f, 0xD8DCE4, 0x5A3418, 0);
	s_heroTip[0] = v3(0, 0, 0.92f);
	// 1 Dornenklinge: gruenlicher Stahl, Dornen am Ruecken, Ranke um den Griff
	m = &s_heroSw[lod][1].m;
	mdl_blade(m, 0.88f, 0.046f, 0xA8BC98, 0x3A2A18, 0);
	for (int i = 0; i < 5; i++) {
		float z = 0.22f + i * 0.13f, sd = (i & 1) ? 1.0f : -1.0f;
		mesh_capsule(m, v3(sd * 0.04f, 0, z), v3(sd * 0.085f, 0, z - 0.06f), 0.012f, 0.002f, 4, 0x4A6A2A);
	}
	for (int i = 0; i < 4; i++) {
		float a0 = i * 1.6f, a1 = a0 + 1.6f, z0 = -0.14f + i * 0.045f, z1 = z0 + 0.045f;
		mesh_capsule(m, v3(cosf(a0) * 0.026f, sinf(a0) * 0.026f, z0), v3(cosf(a1) * 0.026f, sinf(a1) * 0.026f, z1), 0.008f, 0.008f, 4, 0x3A5A22);
	}
	s_heroTip[1] = v3(0, 0, 0.98f);
	// 2 Kristallklinge: blaue Klinge mit leuchtendem Kern und Edelstein
	m = &s_heroSw[lod][2].m; gl = &s_heroSw[lod][2].g;
	mdl_blade(m, 0.95f, 0.04f, 0xB0D8FF, 0xC8C8D0, 0);
	g_meshTile = TX_CRYSTAL;
	mesh_capsule(gl, v3(0, 0, 0.12f), v3(0, 0, 0.95f), 0.012f, 0.004f, 4, 0x80D0FF);
	mesh_ellipsoid(gl, v3(0, 0.02f, 0.05f), v3(0.022f, 0.022f, 0.022f), 6, 4, 0xA0E8FF);
	g_meshTile = TX_WHITE;
	s_heroTip[2] = v3(0, 0, 1.06f);
	// 3 Glutbrecher: breite dunkle Klinge mit gluehender Ader
	m = &s_heroSw[lod][3].m; gl = &s_heroSw[lod][3].g;
	mdl_blade(m, 1.0f, 0.072f, 0x60606A, 0x201410, 1);
	g_meshTile = TX_LAVA;
	mesh_capsule(gl, v3(0, 0.014f, 0.14f), v3(0, 0.014f, 0.9f), 0.01f, 0.006f, 4, 0xFFFFFF);
	mesh_capsule(gl, v3(0, -0.014f, 0.14f), v3(0, -0.014f, 0.9f), 0.01f, 0.006f, 4, 0xFFFFFF);
	mesh_ellipsoid(gl, v3(0, 0, 0.05f), v3(0.03f, 0.03f, 0.03f), 6, 4, 0xFFFFFF);
	g_meshTile = TX_WHITE;
	s_heroTip[3] = v3(0, 0, 1.15f);
	// Schilde
	roundShield(&s_heroSh[lod][0].m, 1, 0xB08050, 0xA8A8B4, 0x1C1A24);
	roundShieldT(&s_heroSh[lod][1].m, 1, 0x9A9CA8, 0x6A6C78, 0xD0D0E0, TX_METAL);
	{
		// Spiegelschild: Drachen-/Tropfenform, polierte Flaeche, goldener Rand, leuchtender Stein
		Mesh* sm = &s_heroSh[lod][2].m;
		g_meshTile = TX_METAL;
		mesh_ellipsoid(sm, v3(0, 0, 0.03f), v3(0.22f, 0.34f, 0.035f), 10, 7, 0xF0F6FF);
		g_meshTile = TX_METAL;
		Mesh t; mesh_init(&t);
		mesh_torus(&t, v3(0, 0, 0), 0.25f, 0.018f, 14, 4, 0xE0C060);
		M4 r = m4rotX(PI / 2), sc = m4scale(0.9f, 1.36f, 1), tr = m4translate(0, 0, 0.03f);
		M4 x = m4mul3(&tr, &sc, &r);
		mesh_append(sm, &t, &x, 0xFFFFFF); mesh_free(&t);
		g_meshTile = TX_CRYSTAL;
		mesh_ellipsoid(&s_heroSh[lod][2].g, v3(0, 0.05f, 0.07f), v3(0.045f, 0.06f, 0.025f), 6, 4, 0xC0E8FF);
		g_meshTile = TX_WHITE;
	}
	{
		// Turmschild: hoch, dunkles Eisen, Baender
		Mesh* tm = &s_heroSh[lod][3].m;
		g_meshTile = TX_METAL;
		mesh_ellipsoid(tm, v3(0, 0.04f, 0.02f), v3(0.3f, 0.5f, 0.055f), 10, 7, 0x5A5C68);
		mesh_ellipsoid(tm, v3(0, 0.04f, 0.045f), v3(0.25f, 0.44f, 0.04f), 10, 7, 0x7A7C88);
		g_meshTile = TX_WHITE;
		for (int i = -1; i <= 1; i++) mesh_capsule(tm, v3(-0.24f, 0.04f + i * 0.25f, 0.075f), v3(0.24f, 0.04f + i * 0.25f, 0.075f), 0.018f, 0.018f, 5, 0x3A3A42);
		mesh_ellipsoid(tm, v3(0, 0.04f, 0.09f), v3(0.07f, 0.07f, 0.035f), 6, 4, 0xA0A0B0);
	}
	for (int i = 0; i < HSW; i++) upP(&s_heroSw[lod][i]);
	for (int i = 0; i < HSH; i++) upP(&s_heroSh[lod][i]);
}

// ----------------------------------------------------------- Held: Kael (Teenager, blaue Tunika, Ledergurte)
static void buildHero(void) {
	Hum* h = &s_hum[HM_HERO];
	float s = 1.0f;
	initHum(h, s);
	unsigned skin = 0xF2CBA8, tunic = 0x3060B8, tunicD = 0x244A90, pants = 0x404A66, leather = 0x7E4C2A, leatherD = 0x54321A, gold = 0xD8B050, hair = 0x6A3E1C, boot = 0x5E3A20;
	// Becken: Hose, Guertel, Tunika-Saum, Scheide, Tasche
	Mesh* m = &h->pelvis.m;
	float hp[] = { 0.12f, -0.1f, 0.15f, -0.05f, 0.158f, 0.02f, 0.15f, 0.09f };
	mesh_lathe(m, v3(0, 0, 0), hp, 4, 12, 1, 0.78f, pants);
	float sk[] = { 0.2f, -0.235f, 0.205f, -0.2f, 0.19f, -0.1f, 0.172f, 0.0f, 0.165f, 0.06f, 0.16f, 0.1f };
	mesh_lathe(m, v3(0, 0, 0), sk, 6, 14, 1, 0.85f, tunic);
	float bl[] = { 0.168f, 0.02f, 0.176f, 0.035f, 0.176f, 0.075f, 0.168f, 0.09f };
	mesh_lathe(m, v3(0, 0, 0), bl, 4, 14, 1, 0.86f, leather);
	mesh_ellipsoid(m, v3(0, 0.055f, 0.152f), v3(0.036f, 0.03f, 0.012f), 8, 4, gold);
	mesh_ellipsoid(m, v3(0, 0.055f, 0.16f), v3(0.018f, 0.015f, 0.006f), 6, 3, leatherD);
	{
		// Schwertscheide links an der Huefte: flaches Leder mit Metallbeschlaegen
		V3 mouth = v3(0.185f, 0.06f, 0.07f), d = v3norm(v3(0.07f, -0.62f, -0.78f));
		V3 xa = v3norm(v3cross(v3(0, 0, 1), d)), ya = v3cross(d, xa);
		M4 b = { { xa.x, ya.x, d.x, mouth.x, xa.y, ya.y, d.y, mouth.y, xa.z, ya.z, d.z, mouth.z, 0, 0, 0, 1 } };
		s_sheathM = b;
		Mesh t; mesh_init(&t);
		g_meshTile = TX_WHITE;
		mesh_box(&t, v3(-0.03f, -0.058f, 0.0f), v3(0.03f, 0.058f, 0.98f), leatherD);
		mesh_box(&t, v3(-0.036f, -0.064f, -0.03f), v3(0.036f, 0.064f, 0.05f), gold);
		mesh_box(&t, v3(-0.034f, -0.05f, 0.94f), v3(0.034f, 0.05f, 1.04f), gold);
		mesh_box(&t, v3(-0.033f, -0.062f, 0.4f), v3(0.033f, 0.062f, 0.44f), leather);
		mesh_append(m, &t, &b, 0xFFFFFF);
		mesh_free(&t);
	}
	mesh_ellipsoid(m, v3(-0.17f, -0.01f, 0.03f), v3(0.04f, 0.05f, 0.05f), 8, 5, leather);
	mesh_ellipsoid(m, v3(-0.175f, 0.025f, 0.035f), v3(0.042f, 0.015f, 0.052f), 8, 3, leatherD);
	// Oberkoerper
	m = &h->chest.m;
	float tp[] = { 0.15f, -0.02f, 0.155f, 0.08f, 0.172f, 0.2f, 0.186f, 0.3f, 0.18f, 0.37f, 0.15f, 0.425f, 0.095f, 0.46f, 0.06f, 0.475f };
	mesh_lathe(m, v3(0, 0, 0), tp, 8, 14, 1, 0.72f, tunic);
	float col[] = { 0.075f, 0.425f, 0.088f, 0.445f, 0.08f, 0.47f, 0.06f, 0.48f };
	mesh_lathe(m, v3(0, 0, 0), col, 4, 12, 1, 0.9f, tunicD);
	mesh_capsule(m, v3(0, 0.44f, 0.005f), v3(0, 0.53f, 0.01f), 0.046f, 0.044f, 8, skin);
	for (int sd = -1; sd <= 1; sd += 2) mesh_ellipsoid(m, v3(sd * 0.185f, 0.385f, 0), v3(0.075f, 0.065f, 0.072f), 8, 5, tunic);
	// Schraeggurt vorn/hinten, Schnalle, Schildhalter
	strap(m, tp, 8, 0.72f, -0.13f, 0.42f, 0.14f, 0.03f, 0, 0.017f, leather);
	strap(m, tp, 8, 0.72f, -0.13f, 0.42f, 0.14f, 0.03f, 1, 0.017f, leather);
	mesh_ellipsoid(m, v3(-0.005f, 0.235f, 0.152f), v3(0.028f, 0.03f, 0.012f), 8, 4, gold);
	mesh_ellipsoid(m, v3(0, 0.22f, -0.15f), v3(0.07f, 0.09f, 0.022f), 8, 4, leatherD);
	{ M4 t = m4translate(0, 0.24f, -0.19f), r = m4rotY(PI), r2 = m4rotX(-0.12f); s_backM = m4mul3(&t, &r, &r2); }
	// Kopf und Haar
	face(&h->head.m, s, skin, 0x3A6CC0, 0x5A3418, 1);
	hairSemiLong(&h->hair.m, s, hair, h->hairY);
	armParts(h, s, skin, tunic, 0.15f, leather, leather, 1.0f);
	legParts(h, s, pants, boot, 1.0f, 1);
	mdl_blade(&h->weapon.m, 0.82f, 0.042f, 0xD8DCE4, 0x5A3418, 0);
	h->tip = v3(0, 0, 0.92f); h->base = v3(0, 0, 0.12f);
	roundShield(&h->shield.m, s, 0xB08050, 0xA8A8B4, 0x1C1A24);
	// Bogen fuer die linke Hand
	for (int i = 0; i < 8; i++) {
		float a0 = -1.15f + i * 0.29f, a1 = a0 + 0.29f;
		mesh_capsule(&h->bow.m, v3(0, sinf(a0) * 0.56f, cosf(a0) * 0.18f), v3(0, sinf(a1) * 0.56f, cosf(a1) * 0.18f), 0.02f, 0.02f, 5, 0x7A5230);
	}
	mesh_capsule(&h->bow.m, v3(0, sinf(-1.15f) * 0.56f, cosf(-1.15f) * 0.18f), v3(0, sinf(1.17f) * 0.56f, cosf(1.17f) * 0.18f), 0.004f, 0.004f, 4, 0xE8E4DC);
	h->shieldOn = 1;
	upHum(h);
	buildHeroGear(g_meshLod);
}

// ----------------------------------------------------------- Hohlwicht (zerlumpte Kapuzengestalt)
static void buildHusk(void) {
	Hum* h = &s_hum[HM_HUSK];
	float s = 1.02f;
	initHum(h, s);
	unsigned cloth = 0x4E463C, clothD = 0x3A332B, skin = 0x8C8478, rust = 0x9A7A60;
	Mesh* m = &h->pelvis.m;
	skirt(m, 0.16f, 0.26f, 0.08f, -0.42f, 0.85f, 14, 0.12f, clothD);
	float hp[] = { 0.11f, -0.1f, 0.14f, -0.02f, 0.13f, 0.09f };
	mesh_lathe(m, v3(0, 0, 0), hp, 3, 10, 1, 0.8f, cloth);
	mesh_torus(m, v3(0, 0.05f, 0), 0.14f, 0.015f, 12, 4, 0x3A2A1C);
	m = &h->chest.m;
	float tp[] = { 0.13f, -0.02f, 0.14f, 0.1f, 0.16f, 0.25f, 0.17f, 0.34f, 0.13f, 0.42f, 0.07f, 0.47f };
	mesh_lathe(m, v3(0, 0, 0), tp, 6, 12, 1, 0.7f, cloth);
	mesh_capsule(m, v3(0, 0.44f, -0.01f), v3(0, 0.52f, 0.02f), 0.04f, 0.04f, 6, skin);
	for (int sd = -1; sd <= 1; sd += 2) mesh_ellipsoid(m, v3(sd * 0.17f, 0.38f, -0.01f), v3(0.07f, 0.06f, 0.07f), 8, 5, cloth);
	skirt(m, 0.2f, 0.25f, 0.42f, 0.18f, 0.75f, 12, 0.08f, clothD); // Umhangkragen
	// Kopf: dunkles Gesicht in der Kapuze, gluehende Augen
	m = &h->head.m;
	mesh_ellipsoid(m, v3(0, 0.12f, 0), v3(0.09f, 0.115f, 0.1f), 8, 6, 0x1C1814);
	Mesh* hood = &h->hair.m;
	float hy = h->hairY;
	mesh_ellipsoid(hood, v3(0, 0.15f - hy, -0.035f), v3(0.135f, 0.15f, 0.14f), 10, 7, cloth);
	mesh_capsule(hood, v3(0, 0.26f - hy, -0.1f), v3(0, 0.17f - hy, -0.22f), 0.05f, 0.015f, 6, cloth);
	mesh_torus(hood, v3(0, 0.1f - hy, 0.05f), 0.1f, 0.02f, 10, 4, clothD);
	for (int sd = -1; sd <= 1; sd += 2) mesh_ellipsoid(&h->head.g, v3(sd * 0.035f, 0.125f, 0.088f), v3(0.018f, 0.011f, 0.008f), 6, 3, 0xFFB040);
	h->glowCol = 0xFFA040;
	armParts(h, s, skin, cloth, 0.2f, 0x3A2A1C, skin, 0.8f);
	legParts(h, s, clothD, 0x3A2E24, 0.85f, 0);
	mdl_blade(&h->weapon.m, 0.78f, 0.05f, rust, 0x2A1C10, 0);
	h->tip = v3(0, 0, 0.88f); h->base = v3(0, 0, 0.12f);
	upHum(h);
}

// ----------------------------------------------------------- Skelett (Bogenschuetze / Diener)
static void buildSkeleton(int id) {
	Hum* h = &s_hum[id];
	float s = 1.0f;
	initHum(h, s);
	unsigned bone = 0xE2D8BE, boneD = 0xB8AC90, cloth = 0x4A2C22;
	Mesh* m = &h->pelvis.m;
	mesh_ellipsoid(m, v3(0, 0, 0), v3(0.14f, 0.07f, 0.09f), 10, 5, bone);
	skirt(m, 0.14f, 0.2f, 0.06f, -0.28f, 0.8f, 10, 0.1f, cloth);
	m = &h->chest.m;
	mesh_capsule(m, v3(0, -0.02f, -0.06f), v3(0, 0.5f, -0.03f), 0.028f, 0.024f, 6, boneD);
	for (int i = 0; i < 5; i++) {
		float y = 0.16f + i * 0.055f, r = 0.11f + 0.035f * sinf((float)i / 4 * PI * 0.8f + 0.4f);
		Mesh t; mesh_init(&t);
		mesh_torus(&t, v3(0, 0, 0), r, 0.014f, 12, 4, bone);
		M4 sc = m4scale(1, 1, 0.72f); M4 tr = m4translate(0, y, -0.005f); M4 x = m4mul(&tr, &sc);
		mesh_append(m, &t, &x, 0xFFFFFF); mesh_free(&t);
	}
	mesh_capsule(m, v3(0, 0.15f, 0.08f), v3(0, 0.38f, 0.09f), 0.02f, 0.02f, 5, bone);
	for (int sd = -1; sd <= 1; sd += 2) {
		mesh_capsule(m, v3(sd * 0.02f, 0.43f, 0.04f), v3(sd * 0.2f, 0.41f, 0), 0.016f, 0.014f, 5, bone);
		mesh_ellipsoid(m, v3(sd * 0.2f, 0.4f, 0), v3(0.04f, 0.035f, 0.04f), 6, 4, bone);
	}
	mesh_capsule(m, v3(0, 0.45f, 0), v3(0, 0.53f, 0.01f), 0.022f, 0.022f, 5, boneD);
	m = &h->head.m;
	mesh_ellipsoid(m, v3(0, 0.14f, -0.01f), v3(0.1f, 0.11f, 0.11f), 10, 7, bone);
	mesh_ellipsoid(m, v3(0, 0.06f, 0.035f), v3(0.065f, 0.05f, 0.07f), 8, 5, bone);
	for (int sd = -1; sd <= 1; sd += 2) {
		mesh_ellipsoid(m, v3(sd * 0.038f, 0.13f, 0.085f), v3(0.028f, 0.03f, 0.02f), 6, 4, 0x140E0A);
		mesh_ellipsoid(&h->head.g, v3(sd * 0.038f, 0.13f, 0.095f), v3(0.011f, 0.011f, 0.006f), 6, 3, 0xFF4030);
	}
	mesh_ellipsoid(m, v3(0, 0.085f, 0.1f), v3(0.012f, 0.018f, 0.01f), 4, 3, 0x140E0A);
	for (int i = 0; i < 6; i++) mesh_ellipsoid(m, v3(-0.03f + i * 0.012f, 0.045f, 0.098f), v3(0.006f, 0.01f, 0.005f), 4, 3, 0xF2EAD4);
	h->glowCol = 0xFF4030;
	for (int sd = 0; sd < 2; sd++) {
		mesh_capsule(&h->uarm[sd].m, v3(0, 0, 0), v3(0, -h->uaLen, 0), 0.022f, 0.018f, 5, bone);
		mesh_ellipsoid(&h->uarm[sd].m, v3(0, -h->uaLen, 0), v3(0.028f, 0.028f, 0.028f), 5, 4, bone);
		mesh_capsule(&h->farm[sd].m, v3(0.01f, 0, 0), v3(0.008f, -h->faLen, 0), 0.014f, 0.012f, 5, bone);
		mesh_capsule(&h->farm[sd].m, v3(-0.01f, 0, 0), v3(-0.008f, -h->faLen, 0), 0.012f, 0.01f, 5, boneD);
		mesh_ellipsoid(&h->farm[sd].m, v3(0, -h->faLen - 0.03f, 0.01f), v3(0.03f, 0.045f, 0.02f), 6, 4, bone);
	}
	mesh_capsule(&h->thigh.m, v3(0, 0, 0), v3(0, -h->thLen, 0), 0.026f, 0.022f, 5, bone);
	mesh_ellipsoid(&h->thigh.m, v3(0, -h->thLen, 0.01f), v3(0.035f, 0.035f, 0.035f), 6, 4, bone);
	float L = h->hipH - h->thLen;
	mesh_capsule(&h->shin.m, v3(0, 0, 0), v3(0, -L + 0.04f, 0), 0.022f, 0.018f, 5, bone);
	mesh_ellipsoid(&h->shin.m, v3(0, -L + 0.025f, 0.05f), v3(0.035f, 0.025f, 0.09f), 6, 4, bone);
	if (id == HM_ARCHER) {
		Mesh* b = &h->weapon.m;
		for (int i = 0; i < 8; i++) {
			float a0 = -1.15f + i * 0.29f, a1 = a0 + 0.29f;
			mesh_capsule(b, v3(0, sinf(a0) * 0.55f, cosf(a0) * 0.18f), v3(0, sinf(a1) * 0.55f, cosf(a1) * 0.18f), 0.02f, 0.02f, 5, 0x5A4030);
		}
		mesh_capsule(b, v3(0, sinf(-1.15f) * 0.55f, cosf(-1.15f) * 0.18f), v3(0, sinf(1.17f) * 0.55f, cosf(1.17f) * 0.18f), 0.004f, 0.004f, 4, 0xD8D0C0);
		h->tip = v3(0, 0, 0.3f);
		// Koecher auf dem Ruecken
		mesh_capsule(&h->chest.m, v3(0.06f, 0.12f, -0.12f), v3(-0.08f, 0.45f, -0.14f), 0.045f, 0.045f, 6, 0x4A3020);
		for (int i = 0; i < 4; i++) mesh_capsule(&h->chest.m, v3(-0.07f + i * 0.015f, 0.45f, -0.14f), v3(-0.09f + i * 0.015f, 0.55f, -0.15f), 0.008f, 0.008f, 4, 0xC0C0B8);
	} else {
		mdl_blade(&h->weapon.m, 0.7f, 0.045f, 0x8A8070, 0x2A1C10, 0);
		h->tip = v3(0, 0, 0.8f);
	}
	h->base = v3(0, 0, 0.12f);
	upHum(h);
}

// ----------------------------------------------------------- Steinwaechter (Ritter in Plattenruestung)
static void buildKnight(void) {
	Hum* h = &s_hum[HM_KNIGHT];
	float s = 1.25f;
	initHum(h, s);
	unsigned metal = 0x8A8C9A, metalD = 0x5A5C68, red = 0x7A1C1C, leather = 0x3A2A1C;
	g_meshTile = TX_METAL; g_meshUVScale = 0.5f;
	Mesh* m = &h->pelvis.m;
	float sk[] = { 0.25f, -0.3f, 0.24f, -0.2f, 0.2f, -0.05f, 0.18f, 0.06f, 0.17f, 0.11f };
	mesh_lathe(m, v3(0, 0, 0), sk, 5, 12, s, 0.85f * s, metalD);
	mesh_torus(m, v3(0, 0.05f * s, 0), 0.19f * s, 0.022f * s, 12, 4, leather);
	m = &h->chest.m;
	float tp[] = { 0.17f, -0.02f, 0.18f, 0.1f, 0.21f, 0.24f, 0.22f, 0.33f, 0.19f, 0.41f, 0.12f, 0.46f, 0.08f, 0.5f };
	for (int i = 0; i < 7; i++) { tp[i * 2] *= s; tp[i * 2 + 1] *= s; }
	mesh_lathe(m, v3(0, 0, 0), tp, 7, 14, 1, 0.75f, metal);
	mesh_capsule(m, v3(0, 0.08f * s, 0.155f * s), v3(0, 0.38f * s, 0.16f * s), 0.012f * s, 0.012f * s, 5, metalD);
	for (int sd = -1; sd <= 1; sd += 2) {
		mesh_ellipsoid(m, v3(sd * 0.24f * s, 0.42f * s, 0), v3(0.12f * s, 0.08f * s, 0.11f * s), 10, 6, metal);
		mesh_ellipsoid(m, v3(sd * 0.25f * s, 0.37f * s, 0), v3(0.115f * s, 0.06f * s, 0.105f * s), 10, 5, metalD);
	}
	mesh_torus(m, v3(0, 0.46f * s, 0), 0.085f * s, 0.025f * s, 12, 5, metalD);
	// Kopf: Helm mit Sehschlitz und Federbusch
	m = &h->head.m;
	mesh_ellipsoid(m, v3(0, 0.13f * s, 0), v3(0.12f * s, 0.14f * s, 0.13f * s), 12, 8, metal);
	mesh_ellipsoid(m, v3(0, 0.09f * s, 0.06f * s), v3(0.1f * s, 0.08f * s, 0.085f * s), 10, 6, metal);
	mesh_capsule(m, v3(0, 0.27f * s, 0.1f * s), v3(0, 0.05f * s, 0.14f * s), 0.012f * s, 0.012f * s, 5, metalD);
	mesh_capsule(m, v3(-0.08f * s, 0.13f * s, 0.115f * s), v3(0.08f * s, 0.13f * s, 0.115f * s), 0.014f * s, 0.014f * s, 6, 0x0C0C10);
	mesh_capsule(&h->head.g, v3(-0.06f * s, 0.13f * s, 0.122f * s), v3(0.06f * s, 0.13f * s, 0.122f * s), 0.008f * s, 0.008f * s, 5, 0xFF3020);
	h->glowCol = 0xFF3020;
	g_meshTile = TX_WHITE; g_meshUVScale = 1;
	Mesh* pl = &h->hair.m;
	float hy = h->hairY;
	for (int i = 0; i < 6; i++) {
		float z0 = (0.1f - i * 0.05f) * s, z1 = (0.05f - i * 0.065f) * s;
		mesh_capsule(pl, v3(0, 0.27f * s - hy + (i < 3 ? 0.01f : 0), z0), v3(0, (0.33f - i * 0.025f) * s - hy, z1 - 0.03f * s), 0.03f * s, 0.018f * s, 6, red);
	}
	g_meshTile = TX_METAL; g_meshUVScale = 0.5f;
	armParts(h, s, metalD, metal, 0.12f, metal, metalD, 1.3f);
	legParts(h, s, metalD, metal, 1.25f, 1);
	for (int sd = 0; sd < 2; sd++) mesh_ellipsoid(&h->uarm[sd].m, v3(0, -h->uaLen, 0.02f * s), v3(0.06f * s, 0.06f * s, 0.06f * s), 8, 5, metal);
	mesh_ellipsoid(&h->shin.m, v3(0, 0, 0.04f * s), v3(0.07f * s, 0.07f * s, 0.06f * s), 8, 5, metal);
	g_meshTile = TX_WHITE; g_meshUVScale = 1;
	mdl_blade(&h->weapon.m, 1.35f, 0.075f, 0xA0A4B0, 0x202020, 1);
	h->tip = v3(0, 0, 1.55f * s); h->base = v3(0, 0, 0.15f);
	// Turmschild
	g_meshTile = TX_METAL;
	{
		Mesh t; mesh_init(&t);
		mesh_ellipsoid(&t, v3(0, 0, 0), v3(0.3f * s, 0.46f * s, 0.06f * s), 12, 8, metalD);
		mesh_ellipsoid(&t, v3(0, 0, 0.03f * s), v3(0.25f * s, 0.4f * s, 0.045f * s), 12, 8, metal);
		g_meshTile = TX_WHITE;
		mesh_capsule(&t, v3(0, -0.3f * s, 0.075f * s), v3(0, 0.3f * s, 0.075f * s), 0.025f * s, 0.025f * s, 6, red);
		mesh_capsule(&t, v3(-0.18f * s, 0.1f * s, 0.07f * s), v3(0.18f * s, 0.1f * s, 0.07f * s), 0.025f * s, 0.025f * s, 6, red);
		M4 tr = m4translate(0, 0.05f * s, 0.02f);
		mesh_append(&h->shield.m, &t, &tr, 0xFFFFFF); mesh_free(&t);
	}
	// Umhang
	g_meshTile = TX_WHITE;
	{
		Mesh* c = &h->cape.m;
		for (int i = 0; i < 6; i++) {
			float x0 = (-0.24f + i * 0.08f) * s, x1 = x0 + 0.08f * s;
			float d0 = hsh(i, 2) * 0.08f * s, d1 = hsh(i + 1, 2) * 0.08f * s;
			V3 a = v3(x0, 0, 0), b = v3(x1, 0, 0), cc = v3(x1 * 1.35f, -1.05f * s - d1, -0.12f * s), d = v3(x0 * 1.35f, -1.05f * s - d0, -0.12f * s);
			mesh_quad(c, a, b, cc, d, red);
			mesh_quad(c, a, d, cc, b, col_mul(red, 0.6f));
		}
	}
	h->shieldOn = 1; h->capeOn = 1;
	upHum(h);
}

// ----------------------------------------------------------- Knochenkoenigin
static void buildQueen(void) {
	Hum* h = &s_hum[HM_QUEEN];
	float s = 1.5f;
	initHum(h, s);
	unsigned robe = 0x2E2448, robeD = 0x1C1630, trim = 0xC8A848, bone = 0xE0D6BE;
	h->robe = 1; h->legsOn = 0;
	Mesh* m = &h->pelvis.m;
	float rb[] = { 0.42f, -0.92f, 0.4f, -0.8f, 0.32f, -0.5f, 0.22f, -0.2f, 0.17f, 0.0f, 0.16f, 0.1f };
	for (int i = 0; i < 6; i++) { rb[i * 2] *= s; rb[i * 2 + 1] *= s; }
	mesh_lathe(m, v3(0, 0, 0), rb, 6, 16, 1, 0.85f, robe);
	skirt(m, 0.36f * s, 0.46f * s, -0.6f * s, -0.96f * s, 0.85f, 16, 0.08f * s, robeD);
	mesh_torus(m, v3(0, 0.03f * s, 0), 0.165f * s, 0.018f * s, 14, 4, trim);
	m = &h->chest.m;
	float tp[] = { 0.15f, -0.02f, 0.15f, 0.12f, 0.16f, 0.26f, 0.15f, 0.36f, 0.11f, 0.43f, 0.06f, 0.48f };
	for (int i = 0; i < 6; i++) { tp[i * 2] *= s; tp[i * 2 + 1] *= s; }
	mesh_lathe(m, v3(0, 0, 0), tp, 6, 14, 1, 0.7f, robe);
	// hoher Faecherkragen
	for (int i = 0; i < 9; i++) {
		float a = PI * 0.15f + i * PI * 0.7f / 8 + PI;
		mesh_capsule(m, v3(cosf(a) * 0.08f * s, 0.42f * s, sinf(a) * 0.05f * s - 0.02f * s), v3(cosf(a) * 0.17f * s, 0.62f * s, sinf(a) * 0.1f * s - 0.06f * s), 0.03f * s, 0.012f * s, 5, robeD);
	}
	mesh_torus(m, v3(0, 0.42f * s, 0), 0.1f * s, 0.016f * s, 12, 4, trim);
	mesh_capsule(m, v3(0, 0.44f * s, 0), v3(0, 0.53f * s, 0.01f * s), 0.03f * s, 0.03f * s, 6, bone);
	// Schaedel mit Krone und Schleier
	m = &h->head.m;
	mesh_ellipsoid(m, v3(0, 0.13f * s, -0.01f * s), v3(0.095f * s, 0.11f * s, 0.105f * s), 10, 7, bone);
	mesh_ellipsoid(m, v3(0, 0.06f * s, 0.03f * s), v3(0.062f * s, 0.05f * s, 0.065f * s), 8, 5, bone);
	for (int sd = -1; sd <= 1; sd += 2) {
		mesh_ellipsoid(m, v3(sd * 0.036f * s, 0.125f * s, 0.08f * s), v3(0.027f * s, 0.03f * s, 0.02f * s), 6, 4, 0x0C0A14);
		mesh_ellipsoid(&h->head.g, v3(sd * 0.036f * s, 0.125f * s, 0.09f * s), v3(0.012f * s, 0.012f * s, 0.006f * s), 6, 3, 0x70C0FF);
	}
	h->glowCol = 0x70C0FF;
	Mesh* cr = &h->hair.m;
	float hy = h->hairY;
	mesh_torus(cr, v3(0, 0.21f * s - hy, -0.01f * s), 0.09f * s, 0.014f * s, 14, 4, trim);
	for (int i = 0; i < 9; i++) {
		float a = i * 2 * PI / 9;
		float hgt = (i % 2 ? 0.1f : 0.16f) * s;
		mesh_cone_y(cr, v3(cosf(a) * 0.088f * s, 0.21f * s - hy, sinf(a) * 0.088f * s - 0.01f * s), 0.02f * s, hgt, 5, trim);
	}
	skirt(cr, 0.11f * s, 0.16f * s, 0.2f * s - hy, -0.12f * s - hy, 0.9f, 12, 0.05f * s, robeD);
	mesh_ellipsoid(&h->hair.g, v3(0, 0.25f * s - hy, 0.09f * s), v3(0.022f * s, 0.03f * s, 0.012f * s), 6, 4, 0x70C0FF);
	// lange Aermel, knoecherne Haende
	for (int sd = 0; sd < 2; sd++) {
		mesh_capsule(&h->uarm[sd].m, v3(0, 0, 0), v3(0, -h->uaLen, 0), 0.05f * s, 0.045f * s, 8, robe);
		float sl[] = { 0.045f * s, 0.0f, 0.06f * s, -0.12f * s, 0.11f * s, -0.24f * s, 0.12f * s, -0.27f * s };
		mesh_lathe(&h->farm[sd].m, v3(0, 0, 0), sl, 4, 10, 1, 1, robeD);
		mesh_capsule(&h->farm[sd].m, v3(0, -0.1f * s, 0), v3(0, -h->faLen, 0), 0.018f * s, 0.014f * s, 5, bone);
		for (int f = 0; f < 4; f++) mesh_capsule(&h->farm[sd].m, v3((-0.02f + f * 0.013f) * s, -h->faLen, 0), v3((-0.025f + f * 0.017f) * s, -h->faLen - 0.07f * s, 0.02f * s), 0.006f * s, 0.004f * s, 4, bone);
	}
	// Stab mit Kristall
	mesh_capsule(&h->weapon.m, v3(0, 0, -0.6f * s), v3(0, 0, 0.9f * s), 0.02f * s, 0.018f * s, 6, 0x3A2A3A);
	for (int i = 0; i < 4; i++) {
		float a = i * PI / 2;
		mesh_capsule(&h->weapon.m, v3(0, 0, 0.88f * s), v3(cosf(a) * 0.07f * s, sinf(a) * 0.07f * s, 1.02f * s), 0.012f * s, 0.008f * s, 4, trim);
	}
	g_meshTile = TX_CRYSTAL;
	mesh_ellipsoid(&h->weapon.g, v3(0, 0, 1.02f * s), v3(0.05f * s, 0.05f * s, 0.1f * s), 6, 5, 0xB0D8FF);
	g_meshTile = TX_WHITE;
	h->tip = v3(0, 0, 1.02f * s); h->base = v3(0, 0, 0.8f * s);
	// Schleppe
	{
		Mesh* c = &h->cape.m;
		for (int i = 0; i < 6; i++) {
			float x0 = (-0.2f + i * 0.067f) * s, x1 = x0 + 0.067f * s;
			V3 a = v3(x0, 0, 0), b = v3(x1, 0, 0), cc = v3(x1 * 2.0f, -1.45f * s, -0.32f * s), d = v3(x0 * 2.0f, -1.45f * s, -0.32f * s);
			mesh_quad(c, a, b, cc, d, 0x40306A); mesh_quad(c, a, d, cc, b, robeD);
		}
	}
	h->capeOn = 1;
	upHum(h);
}

// ----------------------------------------------------------- Glutkoloss (Felsbrocken mit Lavaadern)
static void rockChunk(Mesh* m, V3 c, V3 r, int seed, unsigned col) {
	Mesh t; mesh_init(&t);
	mesh_ellipsoid(&t, v3(0, 0, 0), r, 7, 5, col);
	// Beulen: Vertices leicht verschieben (deterministisch)
	for (int i = 0; i < t.n; i++) {
		Vtx* v = &t.v[i];
		float k = 0.85f + 0.3f * hsh((int)(v->x * 40) + seed * 7, (int)(v->y * 40 + v->z * 17));
		v->x *= k; v->y *= k; v->z *= k;
	}
	M4 tr = m4translate(c.x, c.y, c.z);
	mesh_append(m, &t, &tr, 0xFFFFFF);
	mesh_free(&t);
}
static void lavaSeam(Mesh* g, V3 a, V3 b, float w) { mesh_capsule(g, a, b, w, w * 0.7f, 5, 0xFFFFFF); }

static void buildColossus(void) {
	Hum* h = &s_hum[HM_COLOSSUS];
	float s = 3.0f;
	initHum(h, s);
	h->shX = 0.3f * s; h->uaLen = 0.3f * s; h->faLen = 0.3f * s; h->hipX = 0.13f * s;
	unsigned rock = 0x8A7A6A, rockD = 0x6A5A4C;
	g_meshTile = TX_ROCK;
	Mesh* m = &h->pelvis.m;
	rockChunk(m, v3(0, 0, 0), v3(0.25f * s, 0.14f * s, 0.18f * s), 1, rockD);
	m = &h->chest.m;
	rockChunk(m, v3(0, 0.22f * s, 0), v3(0.3f * s, 0.25f * s, 0.22f * s), 2, rock);
	rockChunk(m, v3(0, 0.38f * s, -0.04f * s), v3(0.36f * s, 0.14f * s, 0.2f * s), 3, rockD);
	for (int sd = -1; sd <= 1; sd += 2) {
		rockChunk(m, v3(sd * 0.32f * s, 0.42f * s, 0), v3(0.15f * s, 0.12f * s, 0.15f * s), 4 + sd, rock);
		rockChunk(m, v3(sd * 0.15f * s, 0.5f * s, -0.1f * s), v3(0.09f * s, 0.12f * s, 0.08f * s), 6 + sd, rockD);
	}
	g_meshTile = TX_LAVA;
	Mesh* gl = &h->chest.g;
	mesh_ellipsoid(gl, v3(0, 0.26f * s, 0.17f * s), v3(0.1f * s, 0.1f * s, 0.06f * s), 8, 6, 0xFFFFFF);
	lavaSeam(gl, v3(-0.2f * s, 0.12f * s, 0.16f * s), v3(-0.05f * s, 0.24f * s, 0.2f * s), 0.012f * s);
	lavaSeam(gl, v3(0.22f * s, 0.1f * s, 0.15f * s), v3(0.06f * s, 0.22f * s, 0.2f * s), 0.012f * s);
	lavaSeam(gl, v3(-0.12f * s, 0.42f * s, 0.14f * s), v3(0.0f * s, 0.32f * s, 0.2f * s), 0.01f * s);
	lavaSeam(gl, v3(0.18f * s, 0.4f * s, 0.14f * s), v3(0.25f * s, 0.25f * s, 0.12f * s), 0.01f * s);
	g_meshTile = TX_ROCK;
	m = &h->head.m;
	rockChunk(m, v3(0, 0.1f * s, 0.02f * s), v3(0.13f * s, 0.11f * s, 0.12f * s), 9, rock);
	g_meshTile = TX_LAVA;
	for (int sd = -1; sd <= 1; sd += 2) mesh_ellipsoid(&h->head.g, v3(sd * 0.05f * s, 0.11f * s, 0.12f * s), v3(0.025f * s, 0.014f * s, 0.01f * s), 6, 3, 0xFFFFFF);
	lavaSeam(&h->head.g, v3(-0.04f * s, 0.05f * s, 0.12f * s), v3(0.04f * s, 0.05f * s, 0.12f * s), 0.008f * s);
	h->glowCol = 0xFF8030;
	g_meshTile = TX_ROCK;
	for (int sd = 0; sd < 2; sd++) {
		rockChunk(&h->uarm[sd].m, v3(0, -0.12f * s, 0), v3(0.11f * s, 0.18f * s, 0.11f * s), 10 + sd, rock);
		rockChunk(&h->farm[sd].m, v3(0, -0.12f * s, 0), v3(0.1f * s, 0.17f * s, 0.1f * s), 12 + sd, rockD);
		rockChunk(&h->farm[sd].m, v3(0, -h->faLen - 0.02f * s, 0.02f * s), v3(0.15f * s, 0.13f * s, 0.15f * s), 14 + sd, rock);
		g_meshTile = TX_LAVA;
		lavaSeam(&h->farm[sd].g, v3(0, -0.02f * s, 0.09f * s), v3(0, -0.22f * s, 0.08f * s), 0.01f * s);
		lavaSeam(&h->farm[sd].g, v3(-0.06f * s, -h->faLen, 0.15f * s), v3(0.06f * s, -h->faLen + 0.02f * s, 0.15f * s), 0.012f * s);
		g_meshTile = TX_ROCK;
	}
	rockChunk(&h->thigh.m, v3(0, -0.2f * s, 0), v3(0.13f * s, 0.22f * s, 0.13f * s), 16, rockD);
	float L = h->hipH - h->thLen;
	rockChunk(&h->shin.m, v3(0, -L * 0.45f, 0), v3(0.11f * s, L * 0.5f, 0.12f * s), 17, rock);
	rockChunk(&h->shin.m, v3(0, -L + 0.06f * s, 0.06f * s), v3(0.13f * s, 0.07f * s, 0.17f * s), 18, rockD);
	g_meshTile = TX_WHITE;
	h->tip = v3(0, 0, 0.1f * s); h->base = v3(0, 0, 0);
	upHum(h);
}

// ----------------------------------------------------------- NPCs
static void buildRobed(int id, unsigned robe, unsigned robeD, unsigned skin, unsigned hood, float s, int lantern, int pack) {
	Hum* h = &s_hum[id];
	initHum(h, s);
	h->robe = 1; h->legsOn = 0;
	Mesh* m = &h->pelvis.m;
	float rb[] = { 0.3f, -0.9f, 0.29f, -0.75f, 0.24f, -0.45f, 0.19f, -0.15f, 0.16f, 0.05f, 0.15f, 0.1f };
	for (int i = 0; i < 6; i++) { rb[i * 2] *= s; rb[i * 2 + 1] *= s; }
	mesh_lathe(m, v3(0, 0, 0), rb, 6, 14, 1, 0.85f, robe);
	mesh_torus(m, v3(0, 0.04f * s, 0), 0.155f * s, 0.016f * s, 12, 4, robeD);
	m = &h->chest.m;
	float tp[] = { 0.15f, -0.02f, 0.155f, 0.12f, 0.17f, 0.26f, 0.16f, 0.36f, 0.12f, 0.43f, 0.06f, 0.48f };
	for (int i = 0; i < 6; i++) { tp[i * 2] *= s; tp[i * 2 + 1] *= s; }
	mesh_lathe(m, v3(0, 0, 0), tp, 6, 12, 1, 0.75f, robe);
	mesh_capsule(m, v3(0, 0.44f * s, 0), v3(0, 0.53f * s, 0.01f * s), 0.042f * s, 0.042f * s, 6, skin);
	if (pack) {
		mesh_ellipsoid(m, v3(0, 0.25f * s, -0.24f * s), v3(0.2f * s, 0.26f * s, 0.14f * s), 10, 7, 0x6A4A2A);
		mesh_capsule(m, v3(-0.22f * s, 0.5f * s, -0.24f * s), v3(0.22f * s, 0.52f * s, -0.24f * s), 0.06f * s, 0.06f * s, 8, 0x8A6A4A);
		mesh_ellipsoid(m, v3(0.15f * s, 0.06f * s, -0.24f * s), v3(0.07f * s, 0.08f * s, 0.07f * s), 6, 4, 0xC08060);
		mesh_ellipsoid(m, v3(-0.14f * s, 0.1f * s, -0.26f * s), v3(0.06f * s, 0.07f * s, 0.06f * s), 6, 4, 0x8A9060);
		for (int sd = -1; sd <= 1; sd += 2) mesh_capsule(m, v3(sd * 0.1f * s, 0.43f * s, 0.06f * s), v3(sd * 0.12f * s, 0.12f * s, 0.12f * s), 0.015f * s, 0.015f * s, 5, 0x4A3020);
	}
	face(&h->head.m, s, skin, id == HM_MIRA ? 0x6A5A8A : 0x4A3A2A, id == HM_MIRA ? 0xC8C0C0 : 0x3A2A1A, 0);
	Mesh* hd = &h->hair.m;
	float hy = h->hairY;
	if (id == HM_MIRA) {
		mesh_ellipsoid(hd, v3(0, 0.16f * s - hy, -0.03f * s), v3(0.13f * s, 0.14f * s, 0.14f * s), 12, 7, hood);
		mesh_torus(hd, v3(0, 0.1f * s - hy, 0.07f * s), 0.11f * s, 0.022f * s, 12, 5, col_mul(hood, 0.8f));
		skirt(hd, 0.13f * s, 0.22f * s, 0.06f * s - hy, -0.12f * s - hy, 0.85f, 12, 0.02f * s, hood);
		for (int i = 0; i < 4; i++) mesh_capsule(hd, v3((-0.06f + i * 0.04f) * s, 0.2f * s - hy, 0.075f * s), v3((-0.07f + i * 0.045f) * s, 0.13f * s - hy, 0.1f * s), 0.018f * s, 0.01f * s, 5, 0xD0CCD0);
	} else {
		// breitkrempiger Hut
		mesh_lathe(hd, v3(0, 0.2f * s - hy, 0), (float[]){ 0.0f, 0.12f * s, 0.08f * s, 0.11f * s, 0.11f * s, 0.04f * s, 0.12f * s, 0.0f, 0.24f * s, -0.01f * s, 0.25f * s, -0.025f * s, 0.0f, -0.02f * s }, 7, 14, 1, 1, hood);
		mesh_torus(hd, v3(0, 0.21f * s - hy, 0), 0.118f * s, 0.012f * s, 12, 4, 0x8A3A2A);
		mesh_ellipsoid(hd, v3(0, 0.05f * s - hy, 0.08f * s), v3(0.07f * s, 0.05f * s, 0.04f * s), 8, 5, 0x6A5A4A);
	}
	armParts(h, s, skin, robe, 0.4f, 0, skin, 0.9f);
	if (lantern) {
		Mesh* w = &h->weapon.m;
		mesh_capsule(w, v3(0, 0, -0.6f * s), v3(0, 0, 0.5f * s), 0.018f * s, 0.016f * s, 6, 0x5A4030);
		mesh_capsule(w, v3(0, 0, 0.5f * s), v3(0, -0.1f * s, 0.62f * s), 0.012f * s, 0.012f * s, 5, 0x5A4030);
		g_meshTile = TX_METAL;
		float lp[] = { 0.0f, -0.25f * s, 0.05f * s, -0.24f * s, 0.06f * s, -0.18f * s, 0.05f * s, -0.12f * s, 0.02f * s, -0.1f * s };
		mesh_lathe(w, v3(0, 0, 0.62f * s), lp, 5, 8, 1, 1, 0x605848);
		g_meshTile = TX_WHITE;
		mesh_ellipsoid(&h->weapon.g, v3(0, -0.18f * s, 0.62f * s), v3(0.035f * s, 0.045f * s, 0.035f * s), 6, 4, 0xFFC060);
		h->tip = v3(0, -0.18f * s, 0.62f * s);
	}
	h->glowCol = 0xFFC060;
	upHum(h);
}

// ----------------------------------------------------------- Vierbeiner
static void buildQuad(int id) {
	Quad* q = &s_quad[id];
	memset(q, 0, sizeof(*q));
	Part* ps[] = { &q->body, &q->head, &q->upper, &q->lower, &q->tail, &q->tail2 };
	for (int i = 0; i < 6; i++) initP(ps[i]);
	if (id == QM_HOUND) {
		float s = 1.0f;
		unsigned fur = 0x3C3438, furD = 0x262024, eye = 0xFF3020;
		q->bodyY = 0.62f * s; q->legX = 0.11f * s; q->legZf = 0.28f * s; q->legZb = -0.3f * s; q->upLen = 0.28f * s;
		q->neckY = 0.1f * s; q->neckZ = 0.42f * s; q->tailZ = -0.45f * s;
		Mesh* b = &q->body.m;
		mesh_ellipsoid(b, v3(0, 0.02f, 0.22f), v3(0.18f, 0.22f, 0.26f), 10, 7, fur);
		mesh_ellipsoid(b, v3(0, -0.02f, -0.05f), v3(0.15f, 0.16f, 0.24f), 10, 6, fur);
		mesh_ellipsoid(b, v3(0, 0.02f, -0.3f), v3(0.15f, 0.17f, 0.18f), 10, 6, fur);
		for (int i = 0; i < 7; i++) {
			float z = 0.32f - i * 0.1f;
			mesh_capsule(b, v3(0, 0.17f, z), v3(0, 0.33f - i * 0.012f, z - 0.08f), 0.035f, 0.006f, 5, furD);
		}
		Mesh* h = &q->head.m;
		mesh_capsule(h, v3(0, -0.06f, -0.12f), v3(0, 0.04f, 0.05f), 0.1f, 0.09f, 8, fur);
		mesh_ellipsoid(h, v3(0, 0.06f, 0.1f), v3(0.11f, 0.1f, 0.12f), 10, 7, fur);
		mesh_capsule(h, v3(0, 0.03f, 0.16f), v3(0, 0.0f, 0.33f), 0.06f, 0.045f, 8, furD);
		mesh_capsule(h, v3(0, -0.04f, 0.15f), v3(0, -0.04f, 0.3f), 0.04f, 0.03f, 6, furD);
		mesh_ellipsoid(h, v3(0, 0.01f, 0.36f), v3(0.025f, 0.02f, 0.015f), 5, 3, 0x101010);
		for (int sd = -1; sd <= 1; sd += 2) {
			mesh_capsule(h, v3(sd * 0.06f, 0.13f, 0.06f), v3(sd * 0.1f, 0.26f, -0.02f), 0.03f, 0.008f, 5, furD);
			mesh_ellipsoid(&q->head.g, v3(sd * 0.055f, 0.09f, 0.2f), v3(0.02f, 0.013f, 0.01f), 5, 3, eye);
			for (int t = 0; t < 2; t++) mesh_capsule(h, v3(sd * (0.02f + t * 0.015f), -0.02f, 0.27f - t * 0.04f), v3(sd * (0.02f + t * 0.015f), -0.06f, 0.27f - t * 0.04f), 0.006f, 0.002f, 4, 0xE8E0D0);
		}
		q->glowCol = eye;
		mesh_capsule(&q->upper.m, v3(0, 0, 0), v3(0, -q->upLen, 0), 0.055f, 0.035f, 7, fur);
		mesh_capsule(&q->lower.m, v3(0, 0, 0), v3(0, -(q->bodyY - q->upLen) + 0.03f, 0), 0.03f, 0.022f, 6, furD);
		mesh_ellipsoid(&q->lower.m, v3(0, -(q->bodyY - q->upLen) + 0.02f, 0.03f), v3(0.035f, 0.022f, 0.05f), 6, 3, furD);
		mesh_capsule(&q->tail.m, v3(0, 0, 0), v3(0, 0.08f, -0.2f), 0.04f, 0.03f, 6, fur);
		mesh_capsule(&q->tail2.m, v3(0, 0, 0), v3(0, 0.0f, -0.22f), 0.03f, 0.012f, 6, furD);
	} else {
		float s = 2.6f;
		unsigned fur = 0x9A8064, furD = 0x5A4430, moss = 0x4A6A2A, thorn = 0x3A4A1C, ant = 0xD0C0A0, eye = 0x80FF60;
		q->bodyY = 0.66f * s; q->legX = 0.13f * s; q->legZf = 0.3f * s; q->legZb = -0.3f * s; q->upLen = 0.3f * s;
		q->neckY = 0.14f * s; q->neckZ = 0.42f * s; q->tailZ = -0.48f * s;
		Mesh* b = &q->body.m;
		g_meshTile = TX_BARK; g_meshUVScale = 0.5f;
		mesh_ellipsoid(b, v3(0, 0.03f * s, 0.2f * s), v3(0.2f * s, 0.24f * s, 0.28f * s), 12, 8, fur);
		mesh_ellipsoid(b, v3(0, -0.01f * s, -0.06f * s), v3(0.17f * s, 0.18f * s, 0.26f * s), 12, 7, fur);
		mesh_ellipsoid(b, v3(0, 0.03f * s, -0.3f * s), v3(0.17f * s, 0.19f * s, 0.19f * s), 12, 7, fur);
		g_meshTile = TX_MOSS; g_meshUVScale = 1;
		mesh_ellipsoid(b, v3(0, 0.15f * s, 0.25f * s), v3(0.16f * s, 0.13f * s, 0.2f * s), 10, 6, moss);
		g_meshTile = TX_WHITE;
		for (int i = 0; i < 12; i++) {
			float z = 0.38f - i * 0.065f, x = (i & 1 ? 0.06f : -0.06f) * (0.6f + hsh(i, 5));
			mesh_capsule(b, v3(x * s, 0.16f * s, z * s), v3(x * 1.6f * s, (0.34f - fabsf(z) * 0.15f) * s, (z - 0.05f) * s), 0.025f * s, 0.004f * s, 5, thorn);
		}
		// Dornenranken um den Leib
		for (int i = 0; i < 10; i++) {
			float a0 = i * 0.9f, a1 = a0 + 0.9f, z0 = 0.3f - i * 0.06f, z1 = z0 - 0.06f;
			mesh_capsule(b, v3(cosf(a0) * 0.19f * s, sinf(a0) * 0.2f * s, z0 * s), v3(cosf(a1) * 0.19f * s, sinf(a1) * 0.2f * s, z1 * s), 0.012f * s, 0.012f * s, 4, thorn);
		}
		Mesh* h = &q->head.m;
		g_meshTile = TX_BARK; g_meshUVScale = 0.5f;
		mesh_capsule(h, v3(0, -0.08f * s, -0.16f * s), v3(0, 0.05f * s, 0.04f * s), 0.11f * s, 0.09f * s, 10, fur);
		mesh_ellipsoid(h, v3(0, 0.08f * s, 0.08f * s), v3(0.1f * s, 0.1f * s, 0.12f * s), 10, 7, fur);
		mesh_capsule(h, v3(0, 0.05f * s, 0.14f * s), v3(0, 0.0f, 0.33f * s), 0.065f * s, 0.045f * s, 8, furD);
		g_meshTile = TX_WHITE; g_meshUVScale = 1;
		mesh_ellipsoid(h, v3(0, 0.005f * s, 0.36f * s), v3(0.03f * s, 0.022f * s, 0.016f * s), 5, 3, 0x141010);
		for (int sd = -1; sd <= 1; sd += 2) {
			mesh_capsule(h, v3(sd * 0.07f * s, 0.12f * s, 0.05f * s), v3(sd * 0.16f * s, 0.16f * s, -0.02f * s), 0.03f * s, 0.01f * s, 5, furD);
			mesh_ellipsoid(&q->head.g, v3(sd * 0.065f * s, 0.1f * s, 0.18f * s), v3(0.02f * s, 0.014f * s, 0.01f * s), 6, 3, eye);
			// Geweih mit Verzweigungen
			V3 b0 = v3(sd * 0.05f * s, 0.16f * s, 0.06f * s);
			V3 m1 = v3(sd * 0.2f * s, 0.42f * s, 0.0f), m2 = v3(sd * 0.36f * s, 0.7f * s, -0.12f * s), m3 = v3(sd * 0.42f * s, 0.95f * s, -0.05f * s);
			mesh_capsule(h, b0, m1, 0.035f * s, 0.028f * s, 6, ant);
			mesh_capsule(h, m1, m2, 0.028f * s, 0.022f * s, 6, ant);
			mesh_capsule(h, m2, m3, 0.022f * s, 0.01f * s, 6, ant);
			mesh_capsule(h, m1, v3(sd * 0.36f * s, 0.5f * s, 0.18f * s), 0.02f * s, 0.008f * s, 5, ant);
			mesh_capsule(h, m2, v3(sd * 0.58f * s, 0.78f * s, -0.05f * s), 0.018f * s, 0.007f * s, 5, ant);
			mesh_capsule(h, m2, v3(sd * 0.3f * s, 0.92f * s, -0.25f * s), 0.016f * s, 0.006f * s, 5, ant);
			// Dornenranke ums Geweih
			for (int k = 0; k < 6; k++) {
				float t0 = k / 6.0f, t1 = (k + 1) / 6.0f;
				V3 p0 = v3lerp(b0, m2, t0), p1 = v3lerp(b0, m2, t1);
				p0.x += cosf(k * 2.1f) * 0.035f * s; p0.z += sinf(k * 2.1f) * 0.035f * s;
				p1.x += cosf((k + 1) * 2.1f) * 0.035f * s; p1.z += sinf((k + 1) * 2.1f) * 0.035f * s;
				mesh_capsule(h, p0, p1, 0.01f * s, 0.01f * s, 4, thorn);
			}
		}
		q->glowCol = eye;
		g_meshTile = TX_BARK; g_meshUVScale = 0.5f;
		mesh_capsule(&q->upper.m, v3(0, 0.02f * s, 0), v3(0, -q->upLen, 0), 0.07f * s, 0.042f * s, 8, fur);
		float LL = q->bodyY - q->upLen;
		mesh_capsule(&q->lower.m, v3(0, 0, 0), v3(0, -LL + 0.05f * s, 0), 0.035f * s, 0.026f * s, 7, furD);
		g_meshTile = TX_WHITE; g_meshUVScale = 1;
		mesh_ellipsoid(&q->lower.m, v3(0, -LL + 0.035f * s, 0.01f * s), v3(0.04f * s, 0.04f * s, 0.05f * s), 6, 4, 0x201810);
		mesh_capsule(&q->tail.m, v3(0, 0, 0), v3(0, 0.06f * s, -0.12f * s), 0.05f * s, 0.035f * s, 6, fur);
		mesh_capsule(&q->tail2.m, v3(0, 0, 0), v3(0, -0.02f * s, -0.1f * s), 0.035f * s, 0.01f * s, 6, 0xE0D8C8);
	}
	for (int i = 0; i < 6; i++) upP(ps[i]);
}

// ----------------------------------------------------------- Zeichnen
static M4 rotYXZ(float yaw, float pitch, float roll) {
	M4 y = m4rotY(yaw), x = m4rotX(pitch), z = m4rotZ(roll);
	return m4mul3(&y, &x, &z);
}

static int s_glowN;
static struct { const Mesh* m; M4 x; unsigned col; float a; } s_glow[24];

static void drawP(const Part* p, const M4* x, unsigned tint, float alpha, unsigned glow) {
	gfx_draw(&p->m, x, tint, alpha, 1);
	if (p->g.n && s_glowN < 24) { s_glow[s_glowN].m = &p->g; s_glow[s_glowN].x = *x; s_glow[s_glowN].col = glow; s_glow[s_glowN].a = alpha; s_glowN++; }
}
static void flushGlow(void) {
	if (!s_glowN) return;
	int old = gfx_get_mode();
	gfx_mode(GM_ADD);
	for (int i = 0; i < s_glowN; i++) gfx_draw(s_glow[i].m, &s_glow[i].x, s_glow[i].col, s_glow[i].a, 0);
	gfx_mode(old);
	s_glowN = 0;
}

void hum_draw(int model, const Pose* ps, V3 pos, float yaw, float scale, unsigned tint, float alpha, V3* tip, V3* base, V3* headPos) {
	int lod = g_forceLod >= 0 ? g_forceLod : distXZ(pos, g_lodEye) / scale > 9.0f;
	Hum* h = &s_humL[lod][model];
	unsigned glow = h->glowCol;
	s_glowN = 0;
	M4 root = m4trsY(pos, yaw, scale);
	M4 t = m4translate(0, h->hipH + ps->bob + ps->piv, ps->pivZ);
	M4 r = rotYXZ(ps->twist * 0.5f, ps->lean, ps->roll);
	M4 pel = m4mul3(&root, &t, &r);
	if (ps->piv != 0 || ps->pivZ != 0) { M4 back = m4translate(0, -ps->piv, -ps->pivZ); pel = m4mul(&pel, &back); }
	drawP(&h->pelvis, &pel, tint, alpha, glow);
	t = m4translate(0, h->spineY, 0);
	r = rotYXZ(ps->chestT + ps->twist * 0.5f, ps->chestP, ps->chestR);
	M4 chest = m4mul3(&pel, &t, &r);
	drawP(&h->chest, &chest, tint, alpha, glow);
	t = m4translate(0, h->neckY, 0);
	r = rotYXZ(ps->headY, ps->headP, ps->headR);
	M4 head = m4mul3(&chest, &t, &r);
	drawP(&h->head, &head, tint, alpha, glow);
	if (headPos) *headPos = m4point(&head, v3(0, 0.12f, 0));
	if (h->hair.m.n) {
		M4 hp = m4translate(0, h->hairY, 0);
		M4 hr = rotYXZ(0, ps->hairX, ps->hairZ);
		M4 hm = m4mul3(&head, &hp, &hr);
		drawP(&h->hair, &hm, tint, alpha, glow);
	}
	if (h->capeOn) {
		M4 ct = m4translate(0, h->neckY - 0.02f, -0.15f * (model == HM_KNIGHT ? 1.25f : 1));
		M4 cr = m4rotX(ps->cape);
		M4 cm = m4mul3(&chest, &ct, &cr);
		drawP(&h->cape, &cm, tint, alpha, glow);
	}
	for (int side = 0; side < 2; side++) {
		float sg = side ? -1.0f : 1.0f; // 0 = links (+x), 1 = rechts (-x)
		const float* a = side ? ps->armR : ps->armL;
		M4 st = m4translate(sg * h->shX, h->shY, 0);
		M4 sr = rotYXZ(sg * a[2], a[0], sg * a[1]);
		M4 ua = m4mul3(&chest, &st, &sr);
		drawP(&h->uarm[side], &ua, tint, alpha, glow);
		M4 et = m4translate(0, -h->uaLen, 0);
		M4 er = m4rotX(side ? ps->elbowR : ps->elbowL);
		M4 fa = m4mul3(&ua, &et, &er);
		drawP(&h->farm[side], &fa, tint, alpha, glow);
		M4 ht = m4translate(0, -h->faLen - 0.02f, 0);
		M4 hand = m4mul(&fa, &ht);
		const Part* wpPart = &h->weapon;
		V3 wTip = h->tip;
		if (model == HM_HERO) { int sw = g_heroSword & 3; wpPart = &s_heroSw[lod][sw]; wTip = s_heroTip[sw]; }
		if (side && model == HM_HERO && ps->stowed) {
			// Schwert steckt in der Scheide
			M4 off = m4translate(0, 0, -0.07f);
			M4 wm = m4mul3(&pel, &s_sheathM, &off);
			drawP(wpPart, &wm, tint, alpha, g_heroSword == 3 ? 0xFFA050 : 0xFFFFFF);
			if (tip) *tip = m4point(&hand, v3(0, 0, 0));
			if (base) *base = *tip;
		} else if (side && !ps->hideWeapon && wpPart->m.n) {
			M4 wr = rotYXZ(0, ps->wpn, ps->wpnRoll);
			M4 wm = m4mul(&hand, &wr);
			drawP(wpPart, &wm, tint, alpha, model == HM_HERO ? (g_heroSword == 3 ? 0xFFA050 : 0xFFFFFF) : glow);
			if (tip) *tip = m4point(&wm, wTip);
			if (base) *base = m4point(&wm, h->base);
		} else if (side && tip) { *tip = m4point(&hand, v3(0, 0, 0)); if (base) *base = *tip; }
		if (!side) {
			if (h->shieldOn && model == HM_HERO && ps->stowed) {
				M4 sm = m4mul(&chest, &s_backM);
				drawP(&s_heroSh[lod][g_heroShield & 3], &sm, tint, alpha, glow);
			}
			if (ps->bowL && h->bow.m.n) {
				M4 br = m4rotX(ps->shd);
				M4 bm = m4mul(&hand, &br);
				drawP(&h->bow, &bm, tint, alpha, glow);
			} else if (h->shieldOn && !(model == HM_HERO && ps->stowed)) {
				M4 sr2 = m4rotX(ps->shd);
				M4 st2 = m4translate(0, 0.1f * (model == HM_KNIGHT ? 1.25f : 1), 0.045f);
				M4 sm = m4mul3(&hand, &sr2, &st2);
				drawP(model == HM_HERO ? &s_heroSh[lod][g_heroShield & 3] : &h->shield, &sm, tint, alpha, glow);
			}
		}
	}
	if (h->legsOn) {
		for (int side = 0; side < 2; side++) {
			float sg = side ? -1.0f : 1.0f;
			M4 lt = m4translate(sg * h->hipX, 0, 0);
			M4 lr = rotYXZ(0, side ? ps->legR : ps->legL, sg * (side ? ps->legOutR : ps->legOutL));
			M4 th = m4mul3(&pel, &lt, &lr);
			drawP(&h->thigh, &th, tint, alpha, glow);
			M4 kt = m4translate(0, -h->thLen, 0);
			M4 kr = m4rotX(side ? ps->kneeR : ps->kneeL);
			M4 sh = m4mul3(&th, &kt, &kr);
			drawP(&h->shin, &sh, tint, alpha, glow);
		}
	}
	flushGlow();
}

void quad_draw(int model, const QPose* q, V3 pos, float yaw, float scale, unsigned tint, float alpha, V3* headPos) {
	int lod = distXZ(pos, g_lodEye) / scale > (model == QM_STAG ? 16.0f : 9.0f);
	Quad* Q = &s_quadL[lod][model];
	s_glowN = 0;
	float sp = clampf(q->speed, 0, 1.5f);
	float bob = fabsf(sinf(q->phase)) * 0.04f * sp * (model == QM_STAG ? 2.5f : 1);
	M4 root = m4trsY(pos, yaw, scale);
	M4 t = m4translate(0, Q->bodyY - q->crouch + bob, 0);
	M4 r = rotYXZ(0, q->lean - q->rear, q->roll);
	M4 body = m4mul3(&root, &t, &r);
	drawP(&Q->body, &body, tint, alpha, Q->glowCol);
	{
		M4 ht = m4translate(0, Q->neckY, Q->neckZ);
		M4 hr = rotYXZ(q->headY, q->headP + q->rear * 0.6f, 0);
		M4 hm = m4mul3(&body, &ht, &hr);
		drawP(&Q->head, &hm, tint, alpha, Q->glowCol);
		if (headPos) *headPos = m4point(&hm, v3(0, 0.1f, 0.25f * (model == QM_STAG ? 2.6f : 1)));
	}
	{
		M4 tt = m4translate(0, 0.08f * Q->bodyY, Q->tailZ);
		M4 tr = rotYXZ(sinf(q->phase * 0.5f) * 0.3f * q->tail, -0.3f + sinf(q->phase) * 0.15f, 0);
		M4 tm = m4mul3(&body, &tt, &tr);
		drawP(&Q->tail, &tm, tint, alpha, Q->glowCol);
		M4 t2 = m4translate(0, 0.08f * Q->bodyY * (model == QM_STAG ? 1 : 1), -0.2f * (model == QM_STAG ? 0.6f : 1));
		M4 r2 = rotYXZ(sinf(q->phase * 0.5f + 0.8f) * 0.4f * q->tail, 0.3f, 0);
		M4 t2m = m4mul3(&tm, &t2, &r2);
		drawP(&Q->tail2, &t2m, tint, alpha, Q->glowCol);
	}
	for (int i = 0; i < 4; i++) {
		int front = i < 2, left = (i & 1) == 0;
		float ph = q->phase + ((i == 0 || i == 3) ? 0 : PI);
		float sw = sinf(ph) * 0.5f * fminf(1, sp);
		float lift = fmaxf(0, cosf(ph)) * fminf(1, sp);
		float up = sw + q->lean - (front ? q->rear * 1.2f : -q->rear * 0.3f);
		float kn = front ? -(0.15f + lift * 0.9f) : (0.25f + lift * 0.7f);
		if (front && q->rear > 0.2f) kn = -1.2f * q->rear;
		M4 lt = m4translate(left ? Q->legX : -Q->legX, -0.02f, front ? Q->legZf : Q->legZb);
		M4 lr = rotYXZ(0, up + (front ? 0 : -0.25f), 0);
		M4 ul = m4mul3(&body, &lt, &lr);
		drawP(&Q->upper, &ul, tint, alpha, Q->glowCol);
		M4 kt = m4translate(0, -Q->upLen, 0);
		M4 kr = m4rotX(kn - (front ? 0 : -0.25f) * 0);
		M4 ll = m4mul3(&ul, &kt, &kr);
		drawP(&Q->lower, &ll, tint, alpha, Q->glowCol);
	}
	flushGlow();
}

void models_init(void) {
	for (int lod = 1; lod >= 0; lod--) {
	s_hum = s_humL[lod]; s_quad = s_quadL[lod]; g_meshLod = lod;
	buildHero();
	buildHusk();
	buildSkeleton(HM_ARCHER);
	buildSkeleton(HM_BONE);
	buildKnight();
	buildQueen();
	buildColossus();
	buildRobed(HM_MIRA, 0x5A5070, 0x3E3650, 0xE8CCB4, 0x6A6080, 1.0f, 1, 0);
	buildRobed(HM_MERCHANT, 0x7A5A38, 0x5A3E22, 0xDAB090, 0x6A4A2A, 1.05f, 0, 1);
	buildRobed(HM_SPIRIT, 0x6080C0, 0x4060A0, 0xA0C0FF, 0x7090D0, 1.0f, 0, 0);
	buildQuad(QM_HOUND);
	buildQuad(QM_STAG);
	}
	g_meshLod = 0;
	models_build_objects();
	g_meshTile = TX_WHITE; g_meshUVScale = 1;
}

// Anzahl Vertices einer Figur (fuer Tests / Budget)
int hum_vert_count(int model) {
	Hum* h = &s_hum[model];
	Part* parts[] = { &h->pelvis, &h->chest, &h->head, &h->hair, &h->uarm[0], &h->uarm[1], &h->farm[0], &h->farm[1], &h->thigh, &h->shin, &h->thigh, &h->shin, &h->weapon, &h->shield, &h->cape };
	int n = 0;
	for (unsigned i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) n += parts[i]->m.n + parts[i]->g.n;
	return n;
}
int quad_vert_count(int model) {
	Quad* q = &s_quad[model];
	return q->body.m.n + q->head.m.n + q->head.g.n + 4 * (q->upper.m.n + q->lower.m.n) + q->tail.m.n + q->tail2.m.n;
}
void hum_debug_parts(int model, int* out) {
	Hum* h = &s_humL[model >> 8][model & 255];
	Part* parts[] = { &h->pelvis, &h->chest, &h->head, &h->hair, &h->uarm[0], &h->farm[0], &h->thigh, &h->shin, &h->weapon, &h->shield, &h->cape };
	for (unsigned i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) out[i] = parts[i]->m.n + parts[i]->g.n;
}

int hum_vert_count_lod(int model, int lod) {
	Hum* h = &s_humL[lod][model];
	Part* parts[] = { &h->pelvis, &h->chest, &h->head, &h->hair, &h->uarm[0], &h->uarm[1], &h->farm[0], &h->farm[1], &h->thigh, &h->shin, &h->thigh, &h->shin, &h->weapon, &h->shield, &h->cape };
	int n = 0;
	for (unsigned i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) n += parts[i]->m.n + parts[i]->g.n;
	return n;
}
