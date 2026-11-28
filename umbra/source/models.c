#include "models.h"
#include "gfx.h"
#include <string.h>

Mesh g_om[OM_COUNT];

typedef struct {
	Mesh torso, head, armL, armR, leg, weapon, shield, cape;
	float hipH, shoulderY, shoulderX, armLen, legLen, hipX, neckY;
	int hasShield, hasCape, robe;
	V3 tipLocal, baseLocal;
} Hum;
static Hum s_hum[HM_COUNT];
static Mesh s_bow; // Bogen fuer den Helden (linke Hand)

typedef struct { Mesh body, head, leg, tail, extra; float legLen, bodyY, bodyLen; } Quad;
static Quad s_quad[QM_COUNT];

static void up(Mesh* m) { mesh_bounds(m); gfx_upload(m); }

// ----------------------------------------------------------- Bausteine
static void blade(Mesh* m, float len, float w, unsigned metal, unsigned hilt, int big) {
	// Griff entlang -z, Klinge entlang +z ab Parierstange
	g_meshTile = TX_WHITE;
	mesh_box(m, v3(-0.03f, -0.03f, -0.16f), v3(0.03f, 0.03f, 0.04f), hilt);
	mesh_box(m, v3(-0.14f * (big ? 1.4f : 1), -0.035f, 0.03f), v3(0.14f * (big ? 1.4f : 1), 0.035f, 0.08f), 0xB89040);
	g_meshTile = TX_METAL; g_meshUVScale = 0.5f;
	V3 p[8] = {
		{ -w, -0.012f, 0.08f }, { w, -0.012f, 0.08f }, { w, 0.012f, 0.08f }, { -w, 0.012f, 0.08f },
		{ -w * 0.8f, -0.01f, len }, { w * 0.8f, -0.01f, len }, { w * 0.8f, 0.01f, len }, { -w * 0.8f, 0.01f, len },
	};
	// Achsen: Hexa-Funktion erwartet unten/oben in y; hier eigene Flaechen
	mesh_quad(m, p[0], p[1], p[5], p[4], metal);
	mesh_quad(m, p[3], p[7], p[6], p[2], metal);
	mesh_quad(m, p[1], p[2], p[6], p[5], col_mul(metal, 0.8f));
	mesh_quad(m, p[0], p[4], p[7], p[3], col_mul(metal, 0.8f));
	mesh_tri(m, p[4], p[5], v3(0, 0, len + w * 2.2f), metal);
	mesh_tri(m, p[7], v3(0, 0, len + w * 2.2f), p[6], metal);
	g_meshTile = TX_WHITE; g_meshUVScale = 1;
}

static void buildHum(int id, float s, unsigned skin, unsigned tunic, unsigned pants, unsigned hair, unsigned metal, int headType, int weapon, int shield, int cape, unsigned capeCol, unsigned eye) {
	Hum* h = &s_hum[id];
	memset(h, 0, sizeof(*h));
	h->hipH = 0.9f * s; h->legLen = 0.9f * s; h->hipX = 0.12f * s;
	h->shoulderY = 0.5f * s; h->shoulderX = 0.27f * s; h->armLen = 0.62f * s; h->neckY = 0.56f * s;
	int skel = headType == 2, rock = id == HM_COLOSSUS;
	if (rock) g_meshTile = TX_ROCK;
	// Rumpf: verjuengt, Guertel
	mesh_init(&h->torso);
	mesh_taper(&h->torso, -0.2f * s, 0.2f * s, 0, 0.13f * s, -0.25f * s, 0.25f * s, 0.56f * s, 0.15f * s, tunic);
	if (!rock) {
		mesh_box(&h->torso, v3(-0.21f * s, 0.02f * s, -0.14f * s), v3(0.21f * s, 0.09f * s, 0.14f * s), 0x4A3020);
		mesh_box(&h->torso, v3(-0.04f * s, 0.02f * s, 0.135f * s), v3(0.04f * s, 0.09f * s, 0.15f * s), 0xC8A040);
	}
	if (id == HM_HERO) {
		unsigned leather = 0x6A4224, buckle = 0xC8A040;
		// Schraeggurt vorn und hinten (rechte Schulter -> linke Huefte)
		mesh_beam(&h->torso, v3(-0.2f * s, 0.54f * s, 0.12f * s), v3(0.2f * s, 0.08f * s, 0.155f * s), 0.024f * s, leather);
		mesh_beam(&h->torso, v3(-0.2f * s, 0.54f * s, -0.12f * s), v3(0.2f * s, 0.08f * s, -0.155f * s), 0.024f * s, leather);
		mesh_box(&h->torso, v3(-0.03f * s, 0.3f * s, 0.15f * s), v3(0.03f * s, 0.36f * s, 0.17f * s), buckle);
		// Schildhalter auf dem Ruecken
		mesh_box(&h->torso, v3(-0.07f * s, 0.25f * s, -0.18f * s), v3(0.07f * s, 0.4f * s, -0.15f * s), leather);
		// Schwertscheide links an der Huefte
		mesh_beam(&h->torso, v3(0.22f * s, 0.06f * s, 0.02f * s), v3(0.26f * s, -0.55f * s, -0.18f * s), 0.035f * s, 0x4A2C18);
		mesh_box(&h->torso, v3(0.2f * s, -0.01f * s, -0.02f * s), v3(0.29f * s, 0.07f * s, 0.06f * s), buckle);
		// Kragen und Saum der Tunika
		mesh_cyl_y2(&h->torso, v3(0, 0.5f * s, 0), 0.17f * s, 0.12f * s, 0.07f * s, 8, col_mul(tunic, 0.75f), 0);
		mesh_cyl_y2(&h->torso, v3(0, -0.16f * s, 0), 0.25f * s, 0.21f * s, 0.18f * s, 8, tunic, 0);
	}
	if (id == HM_KNIGHT || id == HM_COLOSSUS) {
		// Schulterpanzer
		mesh_ellipsoid(&h->torso, v3(-0.3f * s, 0.5f * s, 0), v3(0.16f * s, 0.1f * s, 0.16f * s), 6, 3, metal);
		mesh_ellipsoid(&h->torso, v3(0.3f * s, 0.5f * s, 0), v3(0.16f * s, 0.1f * s, 0.16f * s), 6, 3, metal);
	}
	if (id == HM_COLOSSUS) {
		g_meshTile = TX_LAVA;
		mesh_ellipsoid(&h->torso, v3(0, 0.3f * s, 0.12f * s), v3(0.12f * s, 0.12f * s, 0.06f * s), 6, 4, 0xFFFFFF);
		g_meshTile = TX_ROCK;
	}
	if (skel) {
		for (int i = 0; i < 3; i++) mesh_box(&h->torso, v3(-0.18f * s, (0.2f + i * 0.1f) * s, 0.12f * s), v3(0.18f * s, (0.23f + i * 0.1f) * s, 0.155f * s), 0xD8D0B8);
	}
	h->robe = (id == HM_QUEEN || id == HM_MIRA || id == HM_SPIRIT);
	if (h->robe) {
		mesh_cyl_y2(&h->torso, v3(0, -0.9f * s, 0), 0.42f * s, 0.2f * s, 0.95f * s, 10, pants, 0);
	}
	up(&h->torso);
	// Kopf
	mesh_init(&h->head);
	float hr = (id == HM_HERO ? 0.165f : 0.15f) * s;
	V3 hc = v3(0, 0.17f * s, 0);
	if (rock) {
		mesh_box(&h->head, v3(-0.16f * s, 0.02f * s, -0.14f * s), v3(0.16f * s, 0.3f * s, 0.16f * s), skin);
		g_meshTile = TX_LAVA;
		mesh_box(&h->head, v3(-0.11f * s, 0.15f * s, 0.155f * s), v3(-0.03f * s, 0.2f * s, 0.17f * s), 0xFFFFFF);
		mesh_box(&h->head, v3(0.03f * s, 0.15f * s, 0.155f * s), v3(0.11f * s, 0.2f * s, 0.17f * s), 0xFFFFFF);
		g_meshTile = TX_ROCK;
	} else {
		mesh_ellipsoid(&h->head, hc, v3(hr * 0.92f, hr * 1.05f, hr), 8, 6, skin);
		mesh_box(&h->head, v3(-0.05f * s, 0, -0.05f * s), v3(0.05f * s, 0.06f * s, 0.05f * s), skin);
		// Augen
		float ey = hc.y + 0.02f * s, ez = hr * 0.9f;
		mesh_box(&h->head, v3(-0.075f * s, ey - 0.018f * s, ez), v3(-0.03f * s, ey + 0.018f * s, ez + 0.02f * s), eye);
		mesh_box(&h->head, v3(0.03f * s, ey - 0.018f * s, ez), v3(0.075f * s, ey + 0.018f * s, ez + 0.02f * s), eye);
	}
	switch (headType) {
	case 0: // Haar
		mesh_ellipsoid(&h->head, v3(0, hc.y + 0.05f * s, -0.02f * s), v3(hr * 1.04f, hr * 0.88f, hr * 1.06f), 8, 4, hair);
		if (id == HM_HERO) {
			// halblang: runder Hinterkopf bis in den Nacken, Straehnen seitlich, Pony
			mesh_ellipsoid(&h->head, v3(0, hc.y - 0.04f * s, -0.035f * s), v3(hr * 1.08f, hr * 1.25f, hr * 0.98f), 8, 6, hair);
			for (int sd = -1; sd <= 1; sd += 2)
				mesh_ellipsoid(&h->head, v3(sd * hr * 0.86f, hc.y - 0.06f * s, 0.01f * s), v3(hr * 0.26f, hr * 0.85f, hr * 0.55f), 6, 4, hair);
			mesh_ellipsoid(&h->head, v3(0, hc.y + 0.1f * s, hr * 0.72f), v3(hr * 0.95f, hr * 0.32f, hr * 0.35f), 8, 4, hair);
		} else mesh_box(&h->head, v3(-hr, hc.y - 0.06f * s, -hr * 1.05f), v3(hr, hc.y + 0.06f * s, -hr * 0.4f), hair);
		break;
	case 1: // Helm mit Visier
		mesh_ellipsoid(&h->head, v3(0, hc.y + 0.02f * s, 0), v3(hr * 1.12f, hr * 1.12f, hr * 1.12f), 8, 5, metal);
		mesh_box(&h->head, v3(-0.1f * s, hc.y - 0.0f, hr * 1.0f), v3(0.1f * s, hc.y + 0.015f * s, hr * 1.18f), 0x101010);
		mesh_box(&h->head, v3(-0.015f * s, hc.y + 0.12f * s, -0.14f * s), v3(0.015f * s, hc.y + 0.22f * s, 0.12f * s), 0x902020);
		break;
	case 2: // Schaedel: dunkle Augenhoehlen
		mesh_box(&h->head, v3(-0.08f * s, hc.y - 0.02f * s, hr * 0.8f), v3(0.08f * s, hc.y + 0.04f * s, hr * 0.95f), 0x201810);
		break;
	case 3: // Kapuze
		mesh_ellipsoid(&h->head, v3(0, hc.y + 0.02f * s, -0.03f * s), v3(hr * 1.25f, hr * 1.25f, hr * 1.2f), 8, 5, hair);
		mesh_cone_y(&h->head, v3(0, hc.y + 0.12f * s, -0.06f * s), hr * 0.7f, 0.18f * s, 6, hair);
		break;
	case 4: // Krone
		for (int i = 0; i < 7; i++) {
			float a = i * 2 * PI / 7;
			mesh_cone_y(&h->head, v3(cosf(a) * hr * 0.85f, hc.y + 0.1f * s, sinf(a) * hr * 0.85f), 0.03f * s, 0.16f * s, 4, 0xD0B040);
		}
		mesh_ring_y(&h->head, v3(0, hc.y + 0.1f * s, 0), hr * 0.8f, hr * 1.0f, 10, 0xD0B040);
		mesh_ellipsoid(&h->head, v3(0, hc.y + 0.04f * s, -0.04f * s), v3(hr * 1.1f, hr * 1.1f, hr * 1.15f), 8, 4, hair);
		break;
	}
	up(&h->head);
	// Arme
	for (int side = 0; side < 2; side++) {
		Mesh* a = side ? &h->armR : &h->armL;
		mesh_init(a);
		float r = (rock ? 0.11f : 0.06f) * s;
		mesh_cyl_y2(a, v3(0, -0.32f * s, 0), r * 0.9f, r * 1.1f, 0.33f * s, 6, tunic, tunic);
		mesh_cyl_y2(a, v3(0, -0.6f * s, 0), r * 0.75f, r * 0.85f, 0.3f * s, 6, skel ? 0xD8D0B8 : (rock ? skin : (id == HM_KNIGHT ? metal : skin)), 0);
		mesh_ellipsoid(a, v3(0, -0.62f * s, 0), v3(r * 1.05f, r * 1.05f, r * 1.05f), 6, 4, rock ? skin : (id == HM_KNIGHT ? metal : 0x4A3020));
		if (id == HM_COLOSSUS && side) { g_meshTile = TX_LAVA; mesh_ellipsoid(a, v3(0, -0.68f * s, 0), v3(0.16f * s, 0.16f * s, 0.16f * s), 6, 4, 0xFFFFFF); g_meshTile = TX_ROCK; }
		up(a);
	}
	// Bein
	mesh_init(&h->leg);
	if (!h->robe) {
		float r = (rock ? 0.12f : 0.07f) * s;
		mesh_cyl_y2(&h->leg, v3(0, -0.48f * s, 0), r * 0.85f, r, 0.48f * s, 6, pants, pants);
		mesh_cyl_y2(&h->leg, v3(0, -0.86f * s, 0), r * 0.7f, r * 0.85f, 0.38f * s, 6, skel ? 0xD8D0B8 : (id == HM_KNIGHT ? metal : 0x3A2818), 0);
		mesh_box(&h->leg, v3(-r, -0.9f * s, -r), v3(r, -0.83f * s, r * 2.0f), id == HM_KNIGHT ? metal : 0x2A1C10);
	}
	up(&h->leg);
	g_meshTile = TX_WHITE;
	// Waffe
	mesh_init(&h->weapon);
	switch (weapon) {
	case 1: blade(&h->weapon, 0.95f * s, 0.045f * s, metal, 0x3A2010, 0); h->tipLocal = v3(0, 0, 1.0f * s); break;
	case 2: // Bogen
		for (int i = 0; i < 6; i++) {
			float a0 = -1.1f + i * 0.37f, a1 = a0 + 0.37f;
			mesh_beam(&h->weapon, v3(0, sinf(a0) * 0.55f * s, cosf(a0) * 0.2f * s), v3(0, sinf(a1) * 0.55f * s, cosf(a1) * 0.2f * s), 0.02f * s, 0x5A4030);
		}
		mesh_beam(&h->weapon, v3(0, sinf(-1.1f) * 0.55f * s, cosf(-1.1f) * 0.2f * s), v3(0, sinf(1.12f) * 0.55f * s, cosf(1.12f) * 0.2f * s), 0.004f * s, 0xE0E0E0);
		h->tipLocal = v3(0, 0, 0.3f * s);
		break;
	case 3: // Zweihaender
		blade(&h->weapon, 1.5f * s, 0.08f * s, metal, 0x202020, 1); h->tipLocal = v3(0, 0, 1.6f * s); break;
	case 4: // Stab mit Kristall
		mesh_beam(&h->weapon, v3(0, 0, -0.5f * s), v3(0, 0, 1.0f * s), 0.025f * s, 0x3A2A3A);
		g_meshTile = TX_CRYSTAL;
		mesh_ellipsoid(&h->weapon, v3(0, 0, 1.1f * s), v3(0.07f * s, 0.07f * s, 0.14f * s), 6, 4, 0xC0E0FF);
		g_meshTile = TX_WHITE;
		h->tipLocal = v3(0, 0, 1.1f * s);
		break;
	case 5: // Steinfaust: nichts, Treffer an der Hand
		h->tipLocal = v3(0, 0, 0.1f * s);
		break;
	}
	h->baseLocal = v3(0, 0, 0.1f * s);
	up(&h->weapon);
	mesh_init(&h->shield);
	h->hasShield = shield;
	if (shield) {
		g_meshTile = TX_WOOD;
		// Rundschild, Flaeche normal +z
		for (int i = 0; i < 10; i++) {
			float a0 = i * 2 * PI / 10, a1 = (i + 1) * 2 * PI / 10, r = 0.3f * s;
			V3 c0 = v3(0, 0, 0.06f * s), p0 = v3(cosf(a0) * r, sinf(a0) * r, 0.04f * s), p1 = v3(cosf(a1) * r, sinf(a1) * r, 0.04f * s);
			mesh_tri(&h->shield, c0, p1, p0, shield == 2 ? 0x606070 : 0xC0A080);
			mesh_tri(&h->shield, v3(0, 0, 0.02f * s), p0, p1, 0x806040);
			mesh_quad(&h->shield, p0, p1, v3(p1.x, p1.y, 0.02f * s), v3(p0.x, p0.y, 0.02f * s), 0x909098);
		}
		g_meshTile = TX_METAL;
		mesh_ellipsoid(&h->shield, v3(0, 0, 0.07f * s), v3(0.07f * s, 0.07f * s, 0.04f * s), 6, 3, 0xC8C8D0);
		g_meshTile = TX_WHITE;
	}
	up(&h->shield);
	mesh_init(&h->cape);
	h->hasCape = cape;
	if (cape) {
		// Umhang haengt vom Nacken nach unten (-y), hinter dem Ruecken (-z)
		V3 a = v3(-0.24f * s, 0, 0), b = v3(0.24f * s, 0, 0), c = v3(0.34f * s, -1.05f * s, -0.12f * s), d = v3(-0.34f * s, -1.05f * s, -0.12f * s);
		mesh_quad(&h->cape, a, b, c, d, capeCol);
		mesh_quad(&h->cape, a, d, c, b, col_mul(capeCol, 0.7f));
	}
	up(&h->cape);
}

static void buildQuad(int id, float s, unsigned body, unsigned dark, unsigned eye) {
	Quad* q = &s_quad[id];
	memset(q, 0, sizeof(*q));
	q->legLen = 0.55f * s; q->bodyY = 0.62f * s; q->bodyLen = 0.6f * s;
	mesh_init(&q->body); mesh_init(&q->head); mesh_init(&q->leg); mesh_init(&q->tail); mesh_init(&q->extra);
	g_meshTile = id == QM_STAG ? TX_BARK : TX_WHITE;
	mesh_ellipsoid(&q->body, v3(0, 0, 0), v3(0.26f * s, 0.24f * s, 0.62f * s), 8, 6, body);
	if (id == QM_HOUND) {
		// Rueckenstacheln
		for (int i = 0; i < 5; i++) mesh_cone_y(&q->body, v3(0, 0.18f * s, (-0.35f + i * 0.17f) * s), 0.05f * s, 0.16f * s, 4, dark);
	} else {
		// Dornen auf dem Ruecken
		for (int i = 0; i < 7; i++) mesh_cone_y(&q->body, v3((i & 1 ? 0.1f : -0.1f) * s, 0.16f * s, (-0.45f + i * 0.14f) * s), 0.04f * s, 0.22f * s, 4, 0x405020);
	}
	// Kopf an Halsgelenk (0, 0.1, 0.55), schaut +z
	mesh_ellipsoid(&q->head, v3(0, 0.08f * s, 0.16f * s), v3(0.14f * s, 0.15f * s, 0.2f * s), 7, 5, body);
	mesh_box(&q->head, v3(-0.08f * s, -0.02f * s, 0.25f * s), v3(0.08f * s, 0.1f * s, 0.46f * s), dark);
	mesh_box(&q->head, v3(-0.1f * s, 0.12f * s, 0.25f * s), v3(-0.04f * s, 0.16f * s, 0.29f * s), eye);
	mesh_box(&q->head, v3(0.04f * s, 0.12f * s, 0.25f * s), v3(0.1f * s, 0.16f * s, 0.29f * s), eye);
	if (id == QM_STAG) {
		// Geweih
		for (int side = -1; side <= 1; side += 2) {
			V3 b = v3(side * 0.08f * s, 0.2f * s, 0.1f * s);
			V3 m1 = v3(side * 0.3f * s, 0.55f * s, 0.0f), m2 = v3(side * 0.45f * s, 0.85f * s, -0.15f * s);
			mesh_beam(&q->head, b, m1, 0.03f * s, 0xC8B898);
			mesh_beam(&q->head, m1, m2, 0.025f * s, 0xC8B898);
			mesh_beam(&q->head, m1, v3(side * 0.42f * s, 0.6f * s, 0.2f * s), 0.02f * s, 0xC8B898);
			mesh_beam(&q->head, m2, v3(side * 0.62f * s, 0.95f * s, 0.0f), 0.018f * s, 0xC8B898);
			mesh_beam(&q->head, m2, v3(side * 0.35f * s, 1.05f * s, -0.2f * s), 0.018f * s, 0xC8B898);
		}
	} else {
		mesh_cone_y(&q->head, v3(-0.08f * s, 0.18f * s, 0.08f * s), 0.04f * s, 0.12f * s, 4, dark);
		mesh_cone_y(&q->head, v3(0.08f * s, 0.18f * s, 0.08f * s), 0.04f * s, 0.12f * s, 4, dark);
	}
	mesh_cyl_y2(&q->leg, v3(0, -0.55f * s, 0), 0.035f * s, 0.07f * s, 0.55f * s, 5, dark, dark);
	mesh_beam(&q->tail, v3(0, 0, 0), v3(0, 0.1f * s, -0.4f * s), 0.03f * s, dark);
	g_meshTile = TX_WHITE;
	up(&q->body); up(&q->head); up(&q->leg); up(&q->tail);
}

static M4 rot3(float pitch, float roll, float yaw) {
	M4 y = m4rotY(yaw), x = m4rotX(pitch), z = m4rotZ(roll);
	return m4mul3(&y, &x, &z);
}

void hum_draw(int model, const Pose* ps, V3 pos, float yaw, float scale, unsigned tint, float alpha, V3* tip, V3* base) {
	Hum* h = &s_hum[model];
	M4 root = m4trsY(pos, yaw, scale);
	M4 hipT = m4translate(0, h->hipH + ps->bob, 0);
	M4 hip = m4mul(&root, &hipT);
	M4 tw = rot3(ps->lean, 0, ps->twist);
	M4 torso = m4mul(&hip, &tw);
	gfx_draw(&h->torso, &torso, tint, alpha, 1);
	{ M4 t = m4translate(0, h->neckY, 0); M4 r = m4rotX(ps->headP); M4 hm = m4mul3(&torso, &t, &r); gfx_draw(&h->head, &hm, tint, alpha, 1); }
	if (h->hasCape) { M4 t = m4translate(0, h->neckY - 0.02f, -0.15f); M4 r = m4rotX(ps->cape); M4 cm = m4mul3(&torso, &t, &r); gfx_draw(&h->cape, &cm, tint, alpha, 1); }
	if (!h->robe)
		for (int side = 0; side < 2; side++) {
			M4 t = m4translate(side ? h->hipX : -h->hipX, 0, 0);
			M4 r = m4rotX(side ? ps->legR : ps->legL);
			M4 lm = m4mul3(&hip, &t, &r);
			gfx_draw(&h->leg, &lm, tint, alpha, 1);
		}
	for (int side = 0; side < 2; side++) {
		const float* a = side ? ps->armR : ps->armL;
		M4 t = m4translate(side ? -h->shoulderX : h->shoulderX, h->shoulderY, 0);
		M4 r = rot3(a[0], side ? -a[1] : a[1], side ? -a[2] : a[2]);
		M4 am = m4mul3(&torso, &t, &r);
		gfx_draw(side ? &h->armR : &h->armL, &am, tint, alpha, 1);
		M4 ht = m4translate(0, -h->armLen, 0);
		M4 hand = m4mul(&am, &ht);
		if (side && !ps->hideWeapon && h->weapon.n) {
			M4 wr = m4rotX(ps->wpn);
			M4 wm = m4mul(&hand, &wr);
			gfx_draw(&h->weapon, &wm, tint, alpha, 1);
			if (tip) *tip = m4point(&wm, h->tipLocal);
			if (base) *base = m4point(&wm, h->baseLocal);
		} else if (side && tip) { *tip = m4point(&hand, v3(0, 0, 0)); if (base) *base = *tip; }
		if (!side && ps->bowL) {
			M4 br = m4rotX(ps->shd);
			M4 bm = m4mul(&hand, &br);
			gfx_draw(&s_bow, &bm, tint, alpha, 1);
		} else if (!side && h->hasShield) {
			M4 sr = m4rotX(ps->shd);
			M4 st = m4translate(0, 0.12f, 0.02f);
			M4 sm = m4mul3(&hand, &sr, &st);
			gfx_draw(&h->shield, &sm, tint, alpha, 1);
		}
	}
}

void quad_draw(int model, float phase, float headP, float lean, V3 pos, float yaw, float scale, unsigned tint, float alpha, V3* headPos) {
	Quad* q = &s_quad[model];
	M4 root = m4trsY(pos, yaw, scale);
	float bob = fabsf(sinf(phase)) * 0.05f;
	M4 bt = m4translate(0, q->bodyY + bob, 0);
	M4 lr = m4rotX(lean);
	M4 body = m4mul3(&root, &bt, &lr);
	gfx_draw(&q->body, &body, tint, alpha, 1);
	{ M4 t = m4translate(0, 0.12f * q->bodyLen / 0.6f, q->bodyLen * 0.85f); M4 r = m4rotX(headP); M4 hm = m4mul3(&body, &t, &r); gfx_draw(&q->head, &hm, tint, alpha, 1); if (headPos) *headPos = m4point(&hm, v3(0, 0.1f, 0.3f)); }
	{ M4 t = m4translate(0, 0.05f, -q->bodyLen * 0.95f); M4 r = m4rotX(sinf(phase * 2) * 0.3f); M4 tm = m4mul3(&body, &t, &r); gfx_draw(&q->tail, &tm, tint, alpha, 1); }
	for (int i = 0; i < 4; i++) {
		float fx = (i & 1) ? 0.16f : -0.16f, fz = (i < 2 ? 0.4f : -0.4f) * q->bodyLen / 0.6f;
		float sw = sinf(phase + ((i == 0 || i == 3) ? 0 : PI)) * 0.55f;
		M4 t = m4translate(fx * q->bodyLen / 0.6f, -0.05f, fz);
		M4 r = m4rotX(sw - lean);
		M4 lm = m4mul3(&body, &t, &r);
		gfx_draw(&q->leg, &lm, tint, alpha, 1);
	}
}

void pose_idle(Pose* ps, float t) {
	memset(ps, 0, sizeof(*ps));
	float b = sinf(t * 2.2f);
	ps->bob = b * 0.012f;
	ps->armL[0] = 0.15f; ps->armL[1] = 0.12f;
	ps->armR[0] = -0.25f + b * 0.03f; ps->armR[1] = 0.15f;
	ps->wpn = 0.5f; ps->shd = 0.1f;
	ps->legL = 0.05f; ps->legR = -0.05f;
	ps->cape = 0.08f + b * 0.03f;
}

void pose_walk(Pose* ps, float phase, float amt) {
	float s = sinf(phase), c = cosf(phase);
	ps->legL = s * 0.7f * amt; ps->legR = -s * 0.7f * amt;
	ps->armL[0] += -s * 0.45f * amt; ps->armR[0] += s * 0.35f * amt;
	ps->bob = fabsf(c) * 0.06f * amt - 0.02f * amt;
	ps->lean += 0.08f * amt;
	ps->cape += 0.25f * amt + fabsf(s) * 0.08f;
}

// ----------------------------------------------------------- Objekte
static void buildObjects(void) {
	for (int i = 0; i < OM_COUNT; i++) mesh_init(&g_om[i]);
	Mesh* m;
	// Truhe (Unterteil + Deckel mit Scharnier hinten, Hoehe 0.55)
	m = &g_om[OM_CHEST]; g_meshTile = TX_WOOD;
	mesh_box(m, v3(-0.55f, 0, -0.38f), v3(0.55f, 0.5f, 0.38f), 0xC09060);
	g_meshTile = TX_METAL;
	mesh_box(m, v3(-0.58f, 0, -0.4f), v3(-0.48f, 0.52f, 0.4f), 0xB0A070);
	mesh_box(m, v3(0.48f, 0, -0.4f), v3(0.58f, 0.52f, 0.4f), 0xB0A070);
	m = &g_om[OM_LID]; g_meshTile = TX_WOOD;
	mesh_box(m, v3(-0.55f, 0, 0), v3(0.55f, 0.22f, 0.76f), 0xC09060);
	g_meshTile = TX_METAL;
	mesh_box(m, v3(-0.08f, -0.08f, 0.74f), v3(0.08f, 0.1f, 0.8f), 0xE0C050);
	// Tuer (Zelle 2 m, Flaeche quer zu z)
	m = &g_om[OM_DOOR]; g_meshTile = TX_WOOD;
	mesh_box(m, v3(-1.0f, 0, -0.18f), v3(1.0f, 3.2f, 0.18f), 0xB08060);
	g_meshTile = TX_METAL;
	for (int i = 0; i < 3; i++) mesh_box(m, v3(-1.02f, 0.5f + i * 1.0f, -0.22f), v3(1.02f, 0.65f + i * 1.0f, 0.22f), 0x707078);
	mesh_ellipsoid(m, v3(0, 1.5f, 0.22f), v3(0.18f, 0.22f, 0.06f), 6, 4, 0xC0A040);
	mesh_box(m, v3(-0.08f, 1.2f, 0.2f), v3(0.08f, 1.45f, 0.26f), 0x101010);
	m = &g_om[OM_BOSSDOOR]; g_meshTile = TX_METAL;
	mesh_box(m, v3(-1.0f, 0, -0.2f), v3(1.0f, 4.0f, 0.2f), 0x585060);
	g_meshTile = TX_WHITE;
	mesh_ellipsoid(m, v3(0, 2.2f, 0.22f), v3(0.45f, 0.45f, 0.08f), 8, 4, 0x701818);
	for (int i = 0; i < 4; i++) { float a = i * PI / 2 + PI / 4; mesh_beam(m, v3(cosf(a) * 0.4f, 2.2f + sinf(a) * 0.4f, 0.24f), v3(cosf(a) * 0.9f, 2.2f + sinf(a) * 0.9f, 0.24f), 0.05f, 0xA08030); }
	m = &g_om[OM_GATE]; g_meshTile = TX_METAL;
	for (int i = 0; i < 6; i++) mesh_cyl_y(m, v3(-0.83f + i * 0.33f, 0, 0), 0.05f, 3.2f, 5, 0x707080, 0x707080);
	mesh_box(m, v3(-1, 2.6f, -0.06f), v3(1, 2.75f, 0.06f), 0x606070);
	mesh_box(m, v3(-1, 0.9f, -0.06f), v3(1, 1.0f, 0.06f), 0x606070);
	for (int i = 0; i < 6; i++) mesh_cone_y(m, v3(-0.83f + i * 0.33f, 3.2f, 0), 0.07f, 0.2f, 4, 0x808090);
	m = &g_om[OM_SEALGATE]; g_meshTile = TX_OBSID;
	mesh_box(m, v3(-1.0f, 0, -0.3f), v3(1.0f, 5.0f, 0.3f), 0xFFFFFF);
	m = &g_om[OM_CRACK]; g_meshTile = TX_BRICK;
	mesh_box(m, v3(-1, 0, -1), v3(1, 4.5f, 1), 0xA09890);
	g_meshTile = TX_WHITE;
	for (int i = 0; i < 4; i++) {
		float y = 0.8f + i * 0.55f, x = (i & 1 ? 0.2f : -0.25f);
		mesh_box(m, v3(x - 0.35f, y, -1.02f), v3(x + 0.35f, y + 0.06f, 1.02f), 0x181410);
		mesh_box(m, v3(-1.02f, y, x - 0.35f), v3(1.02f, y + 0.06f, x + 0.35f), 0x181410);
	}
	m = &g_om[OM_BLOCK]; g_meshTile = TX_BRICK;
	mesh_box(m, v3(-0.98f, 0, -0.98f), v3(0.98f, 1.9f, 0.98f), 0xC8B8A0);
	g_meshTile = TX_WHITE;
	mesh_box(m, v3(-0.3f, 0.7f, -1.0f), v3(0.3f, 1.2f, 1.0f), 0x8090A0);
	mesh_box(m, v3(-1.0f, 0.7f, -0.3f), v3(1.0f, 1.2f, 0.3f), 0x8090A0);
	m = &g_om[OM_CRYSTAL]; g_meshTile = TX_FLAG;
	mesh_cyl_y(m, v3(0, 0, 0), 0.4f, 0.5f, 6, 0xA0A0A0, 0xA0A0A0);
	g_meshTile = TX_CRYSTAL;
	mesh_cyl_y2(m, v3(0, 0.5f, 0), 0.05f, 0.35f, 0.5f, 6, 0xFFFFFF, 0);
	mesh_cyl_y2(m, v3(0, 1.0f, 0), 0.35f, 0.02f, 0.6f, 6, 0xFFFFFF, 0);
	m = &g_om[OM_EYE]; g_meshTile = TX_BRICK;
	mesh_cyl_y2(m, v3(0, 0, 0), 0.6f, 0.4f, 2.6f, 6, 0xB0A898, 0xB0A898);
	g_meshTile = TX_WHITE;
	mesh_ellipsoid(m, v3(0, 2.95f, 0), v3(0.45f, 0.45f, 0.45f), 8, 6, 0xE8E0D0);
	mesh_ellipsoid(m, v3(0, 2.95f, 0.36f), v3(0.18f, 0.18f, 0.12f), 8, 4, 0xD02020);
	mesh_ellipsoid(m, v3(0, 2.95f, 0.45f), v3(0.08f, 0.08f, 0.05f), 6, 3, 0x101010);
	m = &g_om[OM_PLATE]; g_meshTile = TX_METAL;
	mesh_box(m, v3(-0.8f, 0, -0.8f), v3(0.8f, 0.12f, 0.8f), 0xC0B080);
	g_meshTile = TX_WHITE;
	mesh_box(m, v3(-0.4f, 0.12f, -0.1f), v3(0.4f, 0.14f, 0.1f), 0x403020);
	// Lichtschrein: Steinsockel mit Schale und Schwert
	m = &g_om[OM_SHRINE]; g_meshTile = TX_FLAG;
	mesh_cyl_y(m, v3(0, 0, 0), 1.1f, 0.25f, 8, 0xB0A898, 0xB0A898);
	mesh_cyl_y(m, v3(0, 0.25f, 0), 0.8f, 0.2f, 8, 0xC0B8A8, 0xC0B8A8);
	g_meshTile = TX_BRICK;
	mesh_cyl_y2(m, v3(0, 0.45f, 0), 0.25f, 0.18f, 0.7f, 6, 0xB0A898, 0);
	mesh_cyl_y2(m, v3(0, 1.15f, 0), 0.2f, 0.5f, 0.2f, 8, 0xA09080, 0x302010);
	g_meshTile = TX_WHITE;
	{ Mesh sw; mesh_init(&sw); blade(&sw, 0.9f, 0.045f, 0xC8C8D0, 0x3A2010, 0); M4 r = m4rotX(PI / 2 + 0.15f); M4 t = m4translate(0.0f, 1.9f, 0.0f); M4 x = m4mul(&t, &r); mesh_append(m, &sw, &x, 0xFFFFFF); mesh_free(&sw); }
	m = &g_om[OM_POT]; g_meshTile = TX_DIRT;
	mesh_cyl_y2(m, v3(0, 0, 0), 0.22f, 0.38f, 0.3f, 8, 0xE0B090, 0xE0B090);
	mesh_cyl_y2(m, v3(0, 0.3f, 0), 0.38f, 0.18f, 0.3f, 8, 0xE0B090, 0);
	mesh_cyl_y2(m, v3(0, 0.6f, 0), 0.16f, 0.2f, 0.1f, 8, 0xC09070, 0x201008);
	m = &g_om[OM_HOOKPOST]; g_meshTile = TX_WOOD;
	mesh_cyl_y(m, v3(0, 0, 0), 0.25f, 3.0f, 6, 0xA08060, 0xA08060);
	g_meshTile = TX_METAL;
	mesh_ring_y(m, v3(0, 3.0f, 0), 0.0f, 0.4f, 8, 0xE0C060);
	mesh_ellipsoid(m, v3(0, 3.1f, 0), v3(0.35f, 0.15f, 0.35f), 8, 3, 0xE0C060);
	mesh_ellipsoid(m, v3(0, 2.4f, 0), v3(0.3f, 0.3f, 0.3f), 6, 4, 0xC8A040);
	m = &g_om[OM_BRAZIER]; g_meshTile = TX_METAL;
	mesh_cyl_y2(m, v3(0, 0, 0), 0.3f, 0.12f, 1.0f, 6, 0x606060, 0);
	mesh_cyl_y2(m, v3(0, 1.0f, 0), 0.15f, 0.45f, 0.35f, 8, 0x707070, 0x302010);
	g_meshTile = TX_WHITE;
	m = &g_om[OM_ARROW];
	mesh_beam(m, v3(0, 0, -0.45f), v3(0, 0, 0.4f), 0.015f, 0x8A6A40);
	{ V3 a = v3(0, 0, 0.4f); mesh_tri(m, v3(-0.05f, 0, a.z), v3(0.05f, 0, a.z), v3(0, 0, a.z + 0.14f), 0xC0C0C8); mesh_tri(m, v3(0, -0.05f, a.z), v3(0, 0.05f, a.z), v3(0, 0, a.z + 0.14f), 0xC0C0C8); }
	mesh_tri(m, v3(0, 0, -0.45f), v3(0, 0.08f, -0.3f), v3(0, 0, -0.25f), 0xE0E0E0);
	mesh_tri(m, v3(0, 0, -0.45f), v3(0.08f, 0, -0.3f), v3(0, 0, -0.25f), 0xE0E0E0);
	m = &g_om[OM_BOMB];
	mesh_ellipsoid(m, v3(0, 0.25f, 0), v3(0.25f, 0.25f, 0.25f), 8, 6, 0x303848);
	mesh_cyl_y(m, v3(0, 0.45f, 0), 0.07f, 0.1f, 5, 0x806040, 0x806040);
	m = &g_om[OM_SEAL]; g_meshTile = TX_CRYSTAL;
	mesh_cyl_y2(m, v3(0, -0.5f, 0), 0.0f, 0.4f, 0.5f, 6, 0xFFE8A0, 0);
	mesh_cyl_y2(m, v3(0, 0, 0), 0.4f, 0.0f, 0.5f, 6, 0xFFE8A0, 0);
	m = &g_om[OM_FLAME]; g_meshTile = TX_WHITE;
	for (int k = 0; k < 3; k++) {
		float a = k * PI / 3;
		V3 p0 = v3(-cosf(a) * 0.25f, 0, -sinf(a) * 0.25f), p1 = v3(cosf(a) * 0.25f, 0, sinf(a) * 0.25f);
		mesh_vert(m, p0, v3(0, 1, 0), 0xFF8020, 1); mesh_vert(m, p1, v3(0, 1, 0), 0xFF8020, 1); mesh_vert(m, v3(0, 0.75f, 0), v3(0, 1, 0), 0xFFE080, 0);
	}
	m = &g_om[OM_ORB];
	mesh_ellipsoid(m, v3(0, 0, 0), v3(1, 1, 1), 8, 6, 0xFFFFFF);
	m = &g_om[OM_RING];
	mesh_ring_y(m, v3(0, 0, 0), 0.8f, 1.0f, 16, 0xFFFFFF);
	m = &g_om[OM_PORTAL];
	for (int i = 0; i < 16; i++) {
		float a0 = i * 2 * PI / 16, a1 = (i + 1) * 2 * PI / 16;
		mesh_vert(m, v3(0, 1.3f, 0), v3(0, 0, 1), 0xFFFFFF, 0.9f);
		mesh_vert(m, v3(cosf(a0) * 0.9f, 1.3f + sinf(a0) * 1.3f, 0), v3(0, 0, 1), 0x6040C0, 0);
		mesh_vert(m, v3(cosf(a1) * 0.9f, 1.3f + sinf(a1) * 1.3f, 0), v3(0, 0, 1), 0x6040C0, 0);
	}
	// Himmelskuppel mit Farbverlauf (Farben per Vertex: weiss = oben, wird ueber Tint/zweite Farbe gemischt)
	m = &g_om[OM_SKY];
	for (int j = 0; j < 6; j++) {
		float t0 = -0.3f + j * 0.3f, t1 = t0 + 0.3f;
		for (int i = 0; i < 16; i++) {
			float a0 = i * 2 * PI / 16, a1 = (i + 1) * 2 * PI / 16;
			float y0 = sinf(t0), y1 = sinf(fminf(t1, PI / 2)), r0 = cosf(t0), r1 = cosf(fminf(t1, PI / 2));
			float k0 = clampf((y0 + 0.1f) / 1.0f, 0, 1), k1 = clampf((y1 + 0.1f) / 1.0f, 0, 1);
			V3 p00 = v3(cosf(a0) * r0, y0, sinf(a0) * r0), p10 = v3(cosf(a1) * r0, y0, sinf(a1) * r0);
			V3 p01 = v3(cosf(a0) * r1, y1, sinf(a0) * r1), p11 = v3(cosf(a1) * r1, y1, sinf(a1) * r1);
			unsigned c0 = col_rgb(k0, k0, k0), c1 = col_rgb(k1, k1, k1);
			mesh_vert(m, p00, v3(0, 1, 0), c0, 1); mesh_vert(m, p10, v3(0, 1, 0), c0, 1); mesh_vert(m, p11, v3(0, 1, 0), c1, 1);
			mesh_vert(m, p00, v3(0, 1, 0), c0, 1); mesh_vert(m, p11, v3(0, 1, 0), c1, 1); mesh_vert(m, p01, v3(0, 1, 0), c1, 1);
		}
	}
	// Finsternis-Sonne: schwarze Scheibe + Korona (Korona separat additiv)
	m = &g_om[OM_SUN];
	for (int i = 0; i < 20; i++) {
		float a0 = i * 2 * PI / 20, a1 = (i + 1) * 2 * PI / 20;
		mesh_vert(m, v3(0, 0, 0), v3(0, 0, 1), 0xFFFFFF, 1);
		mesh_vert(m, v3(cosf(a0), sinf(a0), 0), v3(0, 0, 1), 0xFFFFFF, 1);
		mesh_vert(m, v3(cosf(a1), sinf(a1), 0), v3(0, 0, 1), 0xFFFFFF, 1);
	}
	m = &g_om[OM_HOOK]; g_meshTile = TX_METAL;
	mesh_cone_y(m, v3(0, 0, 0), 0.12f, 0.3f, 5, 0xC0C0C8);
	m = &g_om[OM_SHADOW]; g_meshTile = TX_WHITE;
	for (int i = 0; i < 12; i++) {
		float a0 = i * 2 * PI / 12, a1 = (i + 1) * 2 * PI / 12;
		mesh_vert(m, v3(0, 0, 0), v3(0, 1, 0), 0x000000, 0.55f);
		mesh_vert(m, v3(cosf(a1), 0, sinf(a1)), v3(0, 1, 0), 0x000000, 0);
		mesh_vert(m, v3(cosf(a0), 0, sinf(a0)), v3(0, 1, 0), 0x000000, 0);
	}
	m = &g_om[OM_KEY]; g_meshTile = TX_METAL;
	mesh_ring_y(m, v3(0, 0, 0), 0.08f, 0.15f, 8, 0xE0C050);
	mesh_box(m, v3(-0.025f, -0.02f, 0.12f), v3(0.025f, 0.02f, 0.5f), 0xE0C050);
	mesh_box(m, v3(0.0f, -0.02f, 0.38f), v3(0.1f, 0.02f, 0.43f), 0xE0C050);
	mesh_box(m, v3(0.0f, -0.02f, 0.45f), v3(0.1f, 0.02f, 0.5f), 0xE0C050);
	m = &g_om[OM_DROP]; g_meshTile = TX_WHITE;
	mesh_ellipsoid(m, v3(0, 0, 0), v3(0.35f, 0.35f, 0.35f), 8, 6, 0xFFFFFF);
	m = &g_om[OM_MIRROR]; g_meshTile = TX_OBSID;
	mesh_box(m, v3(-1.1f, 0, -0.25f), v3(1.1f, 0.4f, 0.25f), 0xFFFFFF);
	mesh_box(m, v3(-1.0f, 0.4f, -0.2f), v3(-0.8f, 4.0f, 0.2f), 0xFFFFFF);
	mesh_box(m, v3(0.8f, 0.4f, -0.2f), v3(1.0f, 4.0f, 0.2f), 0xFFFFFF);
	mesh_box(m, v3(-1.0f, 4.0f, -0.2f), v3(1.0f, 4.3f, 0.2f), 0xFFFFFF);
	g_meshTile = TX_WATER;
	mesh_quad(m, v3(-0.8f, 0.4f, 0.05f), v3(0.8f, 0.4f, 0.05f), v3(0.8f, 4.0f, 0.05f), v3(-0.8f, 4.0f, 0.05f), 0x8090C0);
	mesh_quad(m, v3(-0.8f, 0.4f, -0.05f), v3(-0.8f, 4.0f, -0.05f), v3(0.8f, 4.0f, -0.05f), v3(0.8f, 0.4f, -0.05f), 0x8090C0);
	g_meshTile = TX_WHITE;
	for (int i = 0; i < OM_COUNT; i++) up(&g_om[i]);
}

void models_init(void) {
	//         id           scale skin      tunic     pants     hair      metal     head weap shld cape capeCol   eye
	buildHum(HM_HERO,     0.93f, 0xF0C8A8, 0x2A4E9A, 0x34405A, 0x4A2E1A, 0xD0D0D8, 0, 1, 1, 0, 0, 0x284060);
	buildHum(HM_HUSK,     1.0f, 0x8A8478, 0x4A4438, 0x3A342C, 0x2A2420, 0x8A8070, 3, 1, 0, 0, 0, 0xFFB040);
	buildHum(HM_ARCHER,   1.0f, 0xD8D0B8, 0x3A3028, 0x2A2420, 0x2A2420, 0x808080, 2, 2, 0, 0, 0, 0xFF4020);
	buildHum(HM_KNIGHT,   1.25f, 0x707078, 0x4A4A55, 0x3A3A44, 0x505058, 0x8A8A98, 1, 3, 2, 1, 0x501818, 0xFF3020);
	buildHum(HM_QUEEN,    1.5f, 0xD8D0B8, 0x30284A, 0x241C38, 0x1A1430, 0xA0A0C0, 4, 4, 0, 1, 0x40306A, 0x60C0FF);
	buildHum(HM_COLOSSUS, 3.0f, 0x8A7A6A, 0x6A5A4A, 0x5A4A3A, 0x5A4A3A, 0x6A5A4A, 5, 5, 0, 0, 0, 0xFF6010);
	buildHum(HM_MIRA,     1.0f, 0xE8C8B0, 0x5A5068, 0x484058, 0xC8C8D0, 0xC0C0C0, 3, 0, 0, 0, 0, 0x4060A0);
	buildHum(HM_MERCHANT, 1.05f, 0xD8B090, 0x6A4A30, 0x4A3A28, 0x3A2A18, 0x909090, 3, 0, 0, 1, 0x704830, 0x302010);
	buildHum(HM_SPIRIT,   1.0f, 0xA0C0FF, 0x6080C0, 0x5070B0, 0x6080C0, 0xA0C0FF, 1, 1, 0, 0, 0, 0xFFFFFF);
	mesh_init(&s_bow);
	for (int i = 0; i < 6; i++) {
		float a0 = -1.1f + i * 0.37f, a1 = a0 + 0.37f;
		mesh_beam(&s_bow, v3(0, sinf(a0) * 0.55f, cosf(a0) * 0.2f), v3(0, sinf(a1) * 0.55f, cosf(a1) * 0.2f), 0.022f, 0x6A4A30);
	}
	mesh_beam(&s_bow, v3(0, sinf(-1.1f) * 0.55f, cosf(-1.1f) * 0.2f), v3(0, sinf(1.12f) * 0.55f, cosf(1.12f) * 0.2f), 0.005f, 0xE0E0E0);
	up(&s_bow);
	buildQuad(QM_HOUND, 1.0f, 0x3A3438, 0x241E22, 0xFF3020);
	buildQuad(QM_STAG, 2.6f, 0x5A4A38, 0x3A2A1C, 0x80FF60);
	buildObjects();
	g_meshTile = TX_WHITE; g_meshUVScale = 1;
}
