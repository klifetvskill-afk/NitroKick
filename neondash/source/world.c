// NeonDash 3D-Welt: prozedurale Low-Poly-Modelle und Zeichnen
// Koordinaten: x seitlich, y oben, vorwaerts = -z. Alles relativ zum Laeufer (z = -(s - p.s)).
#include "world.h"
#include "gfx.h"
#include <string.h>

const CharInfo g_chars[NUM_CHARS] = {
	{ "Nova", "Kapuzenpulli & Kopfhoerer", 0 },
	{ "Kito", "Schnell mit Schirmmuetze", 800 },
	{ "Byte", "Laufroboter mit Visier", 2000 },
	{ "Juna", "Neon-Jacke & Zopf", 4000 },
};

#define TILE 10.0f
#define NUM_BLD 6

typedef struct { Mesh head, torso, arm, leg; } CharMesh;

static Mesh s_tile, s_side, s_pole, s_bld[NUM_BLD], s_win[NUM_BLD];
static Mesh s_wagon[4], s_wagonLights, s_ramp, s_low, s_high, s_wall;
static Mesh s_coin, s_bubble, s_ring, s_pu[PU_COUNT], s_shadow, s_cube, s_sky, s_jet, s_beam;
static CharMesh s_char[NUM_CHARS];
static float s_bldH[NUM_BLD];
static unsigned s_skyKey = 0xFFFFFFFF;

static void up(Mesh* m) { gfx_upload(m); }
static unsigned hash(unsigned x) { x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; x ^= x >> 16; return x; }

// ---------------------------------------------------------------- Modelle
static void buildTrack(void) {
	Mesh* m = &s_tile; mesh_init(m);
	// Schotterbett (weiss, wird mit Zonenfarbe getoent)
	for (int i = 0; i < 5; i++) for (int j = 0; j < 4; j++) {
		float z0 = -i * 2.0f, z1 = z0 - 2.0f, x0 = -4.4f + j * 2.2f, x1 = x0 + 2.2f;
		mesh_quad(m, v3(x0, 0, z0), v3(x1, 0, z0), v3(x1, 0, z1), v3(x0, 0, z1), 0xFFFFFF);
	}
	for (int l = -1; l <= 1; l++) {
		float cx = l * LANE_W;
		// Schwellen
		for (int i = 0; i < 5; i++) {
			float z = -1.0f - i * 2.0f;
			mesh_box(m, v3(cx - 1.05f, 0.0f, z - 0.25f), v3(cx + 1.05f, 0.1f, z + 0.25f), 0x6A5A50);
		}
		// Schienen
		for (int k = -1; k <= 1; k += 2) {
			float rx = cx + k * 0.68f;
			mesh_box(m, v3(rx - 0.06f, 0.1f, -TILE), v3(rx + 0.06f, 0.22f, 0), 0xC8C8D0);
		}
	}
	up(m);

	// Bahnsteigkante + Gehweg links/rechts
	m = &s_side; mesh_init(m);
	for (int sd = -1; sd <= 1; sd += 2) {
		float x0 = sd * 4.4f, x1 = sd * 7.6f;
		mesh_box(m, v3(fminf(x0, x1), 0, -TILE), v3(fmaxf(x0, x1), 0.5f, 0), 0xB8B0A8);
		mesh_box(m, v3(sd > 0 ? 4.4f : -4.65f, 0.5f, -TILE), v3(sd > 0 ? 4.65f : -4.4f, 0.56f, 0), 0xFFD23F); // Warnlinie
		mesh_box(m, v3(fminf(sd * 7.6f, sd * 30.0f), 0, -TILE), v3(fmaxf(sd * 7.6f, sd * 30.0f), 0.3f, 0), 0x8C8478);
	}
	up(m);

	// Mast mit Querbalken und Lampe
	m = &s_pole; mesh_init(m);
	for (int sd = -1; sd <= 1; sd += 2) {
		mesh_box(m, v3(sd * 5.2f - 0.12f, 0.5f, -0.12f), v3(sd * 5.2f + 0.12f, 6.6f, 0.12f), 0x707884);
		mesh_box(m, v3(sd * 5.2f - (sd > 0 ? 1.6f : -0.0f) - 0.0f, 6.3f, -0.08f), v3(sd * 5.2f + (sd > 0 ? 0 : 1.6f), 6.45f, 0.08f), 0x707884);
	}
	mesh_box(m, v3(-5.2f, 6.45f, -0.04f), v3(5.2f, 6.5f, 0.04f), 0x404650); // Oberleitung quer
	up(m);
	mesh_init(&s_beam); // Lampen (unbeleuchtet gezeichnet)
	for (int sd = -1; sd <= 1; sd += 2) mesh_box(&s_beam, v3(sd * 3.8f - 0.25f, 6.1f, -0.2f), v3(sd * 3.8f + 0.25f, 6.3f, 0.2f), 0xFFFFFF);
	up(&s_beam);

	// Haeuser: Koerper (getoent) + Fenster (leuchtend)
	for (int b = 0; b < NUM_BLD; b++) {
		unsigned rs = 77 + b * 13;
		float h = 9 + (hash(rs) % 100) / 100.0f * 16;
		if (b == 2) h = 28;
		if (b == 4) h = 7;
		s_bldH[b] = h;
		float w = 8.6f, d = 8.5f; // x: 0..d (vom Gleis weg), z: 0..-w
		Mesh* bm = &s_bld[b]; mesh_init(bm);
		unsigned c = (b & 1) ? 0xFFFFFF : 0xE4E4E4;
		mesh_box(bm, v3(0, 0, -w), v3(d, h, -0.4f), c);
		mesh_box(bm, v3(-0.2f, h, -w - 0.1f), v3(d + 0.2f, h + 0.5f, -0.3f), col_mul(c, 0.75f)); // Dachkante
		if (b == 1 || b == 3) mesh_box(bm, v3(1.5f, h + 0.5f, -w + 2), v3(4, h + 2.2f, -w + 4.5f), col_mul(c, 0.8f)); // Aufbau
		if (b == 5) { mesh_box(bm, v3(0, 0, -w), v3(d * 0.5f, h + 6, -w * 0.5f), c); }
		mesh_box(bm, v3(-0.3f, 0, -w + 0.5f), v3(0, 3.2f, -0.9f), col_mul(c, 0.6f)); // Erdgeschoss
		up(bm);
		Mesh* wm = &s_win[b]; mesh_init(wm);
		int floors = (int)((h - 4) / 2.6f);
		for (int f = 0; f < floors; f++) {
			float y = 4.2f + f * 2.6f;
			for (int k = 0; k < 3; k++) {
				if (hash(rs * 31 + f * 7 + k) % 5 == 0) continue;
				float z = -1.4f - k * 2.6f;
				mesh_quad(wm, v3(-0.02f, y, z), v3(-0.02f, y, z - 1.3f), v3(-0.02f, y + 1.4f, z - 1.3f), v3(-0.02f, y + 1.4f, z), 0xFFFFFF);
			}
		}
		// Schaufenster
		mesh_quad(wm, v3(-0.32f, 0.6f, -1.2f), v3(-0.32f, 0.6f, -w + 1.2f), v3(-0.32f, 2.6f, -w + 1.2f), v3(-0.32f, 2.6f, -1.2f), 0xFFFFFF);
		up(wm);
	}
}

static void buildWagon(Mesh* m, unsigned body, unsigned stripe) {
	mesh_init(m);
	float hw = WAGON_W * 0.5f, L = WAGON_LEN;
	// vorne = z 0, hinten = z -L
	mesh_box(m, v3(-hw, 0.55f, -L + 0.2f), v3(hw, 2.75f, -0.2f), body);
	mesh_box(m, v3(-hw + 0.08f, 2.75f, -L + 0.3f), v3(hw - 0.08f, WAGON_H, -0.3f), col_mul(body, 0.88f)); // Dach
	mesh_box(m, v3(-0.5f, WAGON_H, -L + 2), v3(0.5f, WAGON_H + 0.08f, -L + 5), col_mul(body, 0.7f));
	// Bugschraegen vorne/hinten
	mesh_box(m, v3(-hw + 0.05f, 0.6f, -0.25f), v3(hw - 0.05f, 2.95f, 0.0f), col_mul(body, 0.95f));
	mesh_box(m, v3(-hw + 0.05f, 0.6f, -L), v3(hw - 0.05f, 2.95f, -L + 0.25f), col_mul(body, 0.95f));
	// Streifen
	mesh_box(m, v3(-hw - 0.02f, 1.05f, -L + 0.3f), v3(hw + 0.02f, 1.35f, -0.3f), stripe);
	// Fahrwerk
	mesh_box(m, v3(-hw + 0.25f, 0.2f, -L + 1.0f), v3(hw - 0.25f, 0.55f, -1.0f), 0x2A2C34);
	for (int k = 0; k < 2; k++) {
		float z = k ? -L + 2.2f : -2.2f;
		for (int sd = -1; sd <= 1; sd += 2) mesh_cyl_y(m, v3(sd * 0.68f, 0.12f, z), 0.32f, 0.1f, 8, 0x1A1A20, 0x3A3A44);
	}
	// Front: Scheibe, Scheinwerfer
	mesh_quad(m, v3(-hw + 0.2f, 1.75f, 0.02f), v3(hw - 0.2f, 1.75f, 0.02f), v3(hw - 0.25f, 2.7f, 0.02f), v3(-hw + 0.25f, 2.7f, 0.02f), 0x1C2A3C);
	mesh_quad(m, v3(-hw + 0.2f, 1.75f, -L - 0.02f), v3(hw - 0.2f, 1.75f, -L - 0.02f), v3(hw - 0.25f, 2.7f, -L - 0.02f), v3(-hw + 0.25f, 2.7f, -L - 0.02f), 0x1C2A3C);
	// Seitenfenster
	for (int i = 0; i < 4; i++) {
		float z0 = -1.4f - i * 2.75f, z1 = z0 - 2.0f;
		for (int sd = -1; sd <= 1; sd += 2) {
			float x = sd * (hw + 0.015f);
			mesh_quad(m, v3(x, 1.65f, z0), v3(x, 1.65f, z1), v3(x, 2.5f, z1), v3(x, 2.5f, z0), 0x22324A);
		}
	}
	up(m);
}

static void buildObstacles(void) {
	const unsigned bodies[4] = { 0xE8ECF0, 0x2E7DDC, 0xE25A3C, 0x3CB46E };
	const unsigned stripes[4] = { 0x29E6FF, 0xFFD23F, 0xFFFFFF, 0xFFD23F };
	for (int i = 0; i < 4; i++) buildWagon(&s_wagon[i], bodies[i], stripes[i]);
	Mesh* m = &s_wagonLights; mesh_init(m);
	for (int sd = -1; sd <= 1; sd += 2) mesh_box(m, v3(sd * 0.75f - 0.18f, 0.8f, -0.02f), v3(sd * 0.75f + 0.18f, 1.05f, 0.05f), 0xFFFFFF);
	mesh_box(m, v3(-0.5f, 2.78f, -0.02f), v3(0.5f, 2.9f, 0.05f), 0xFFFFFF);
	up(m);

	// Rampe: Keil von 0 (vorne, z=0) auf WAGON_H (hinten, z=-RAMP_LEN)
	m = &s_ramp; mesh_init(m);
	{
		float hw = WAGON_W * 0.5f, L = RAMP_LEN, H = WAGON_H;
		unsigned c = 0x8A8E98, cs = 0x5C606A;
		mesh_quad(m, v3(-hw, 0.02f, 0), v3(hw, 0.02f, 0), v3(hw, H, -L), v3(-hw, H, -L), c);
		mesh_quad(m, v3(-hw, 0, 0), v3(-hw, 0, -L), v3(-hw, H, -L), v3(-hw, 0, -L), cs);
		mesh_tri(m, v3(-hw, 0, 0), v3(-hw, 0, -L), v3(-hw, H, -L), cs);
		mesh_tri(m, v3(hw, 0, 0), v3(hw, 0, -L), v3(hw, H, -L), cs);
		for (int i = 1; i < 8; i++) { // Querstreben
			float t = i / 8.0f;
			float z = -L * t, y = H * t;
			mesh_box(m, v3(-hw, y, z - 0.08f), v3(hw, y + 0.07f, z + 0.08f), 0xFFD23F);
		}
	}
	up(m);

	// Tiefe Absperrung (drueberspringen)
	m = &s_low; mesh_init(m);
	for (int sd = -1; sd <= 1; sd += 2) mesh_box(m, v3(sd * 1.0f - 0.08f, 0, -0.35f), v3(sd * 1.0f + 0.08f, 0.95f, -0.15f), 0x3A3A42);
	for (int i = 0; i < 6; i++) {
		float x0 = -1.15f + i * (2.3f / 6), x1 = x0 + 2.3f / 6;
		mesh_box(m, v3(x0, 0.45f, -0.3f), v3(x1, 1.0f, -0.2f), (i & 1) ? 0xFFFFFF : 0xE53935);
	}
	up(m);

	// Hohe Schranke (drunter rutschen)
	m = &s_high; mesh_init(m);
	for (int sd = -1; sd <= 1; sd += 2) mesh_box(m, v3(sd * 1.1f - 0.1f, 0, -0.35f), v3(sd * 1.1f + 0.1f, 2.75f, -0.15f), 0x3A3A42);
	for (int i = 0; i < 6; i++) {
		float x0 = -1.2f + i * 0.4f, x1 = x0 + 0.4f;
		mesh_box(m, v3(x0, 1.25f, -0.32f), v3(x1, 1.95f, -0.18f), (i & 1) ? 0x1A1A1A : 0xFFD23F);
	}
	mesh_box(m, v3(-0.45f, 2.0f, -0.3f), v3(0.45f, 2.65f, -0.2f), 0x2E7DDC); // Schild
	mesh_box(m, v3(-0.25f, 2.15f, -0.33f), v3(0.25f, 2.25f, -0.31f), 0xFFFFFF);
	up(m);

	// Wand (Spur wechseln)
	m = &s_wall; mesh_init(m);
	mesh_box(m, v3(-1.2f, 0, -0.7f), v3(1.2f, 3.3f, 0), 0x70747E);
	for (int i = 0; i < 5; i++) {
		float x0 = -1.2f + i * 0.48f;
		mesh_tri(m, v3(x0, 2.4f, 0.02f), v3(x0 + 0.24f, 2.4f, 0.02f), v3(x0 + 0.48f, 3.0f, 0.02f), 0xFFD23F);
		mesh_tri(m, v3(x0, 2.4f, 0.02f), v3(x0 + 0.48f, 3.0f, 0.02f), v3(x0 + 0.24f, 3.0f, 0.02f), 0xFFD23F);
	}
	mesh_box(m, v3(-0.6f, 0.9f, 0.0f), v3(0.6f, 1.7f, 0.04f), 0xE53935);
	mesh_box(m, v3(-0.4f, 1.2f, 0.04f), v3(0.4f, 1.4f, 0.06f), 0xFFFFFF);
	up(m);
}

static void buildPickups(void) {
	Mesh* m = &s_coin; mesh_init(m);
	mesh_cyl_z(m, v3(0, 0, 0), 0.38f, 0.06f, 14, 0xE8A81E, 0xFFD23F);
	mesh_box(m, v3(-0.08f, -0.2f, -0.08f), v3(0.08f, 0.2f, 0.08f), 0xFFF0A0);
	up(m);
	mesh_init(&s_bubble); mesh_sphere(&s_bubble, v3(0, 0, 0), 0.75f, 12, 8, 0xFFFFFF, 0xFFFFFF, 0); up(&s_bubble);
	mesh_init(&s_ring); mesh_ring_y(&s_ring, v3(0, 0, 0), 0.6f, 0.85f, 16, 0xFFFFFF); up(&s_ring);
	mesh_init(&s_shadow); mesh_disc_y(&s_shadow, v3(0, 0, 0), 0.5f, 12, 0x000000); up(&s_shadow);
	mesh_init(&s_cube); mesh_box(&s_cube, v3(-0.5f, -0.5f, -0.5f), v3(0.5f, 0.5f, 0.5f), 0xFFFFFF); up(&s_cube);

	// Magnet: U-Form
	m = &s_pu[PU_MAGNET]; mesh_init(m);
	mesh_box(m, v3(-0.4f, -0.35f, -0.1f), v3(0.4f, -0.15f, 0.1f), 0xE53935);
	mesh_box(m, v3(-0.4f, -0.35f, -0.1f), v3(-0.2f, 0.35f, 0.1f), 0xE53935);
	mesh_box(m, v3(0.2f, -0.35f, -0.1f), v3(0.4f, 0.35f, 0.1f), 0xE53935);
	mesh_box(m, v3(-0.4f, 0.35f, -0.1f), v3(-0.2f, 0.5f, 0.1f), 0xE8ECF0);
	mesh_box(m, v3(0.2f, 0.35f, -0.1f), v3(0.4f, 0.5f, 0.1f), 0xE8ECF0);
	up(m);
	// Jetpack: zwei Tanks
	m = &s_pu[PU_JET]; mesh_init(m);
	for (int sd = -1; sd <= 1; sd += 2) {
		mesh_cyl_y(m, v3(sd * 0.18f, -0.35f, 0), 0.16f, 0.7f, 8, 0xC8CCD4, 0xE8ECF0);
		mesh_cone_y(m, v3(sd * 0.18f, 0.35f, 0), 0.16f, 0.18f, 8, 0xE53935);
	}
	mesh_box(m, v3(-0.1f, -0.2f, -0.1f), v3(0.1f, 0.2f, 0.1f), 0x404450);
	up(m);
	// Sprungfedern
	m = &s_pu[PU_SPRING]; mesh_init(m);
	for (int i = 0; i < 4; i++) mesh_ring_y(m, v3(0, -0.3f + i * 0.17f, 0), 0.15f, 0.3f, 10, 0x3CB46E);
	mesh_box(m, v3(-0.35f, 0.38f, -0.2f), v3(0.35f, 0.5f, 0.2f), 0x1E8A4A);
	up(m);
	// x2: Stern
	m = &s_pu[PU_X2]; mesh_init(m);
	for (int i = 0; i < 5; i++) {
		float a0 = i * 2 * PI / 5 + PI / 2, a1 = a0 + PI / 5, a2 = a0 - PI / 5;
		V3 tip = v3(cosf(a0) * 0.5f, sinf(a0) * 0.5f, 0);
		V3 l = v3(cosf(a1) * 0.2f, sinf(a1) * 0.2f, 0), r = v3(cosf(a2) * 0.2f, sinf(a2) * 0.2f, 0);
		mesh_tri(m, tip, l, v3(0, 0, 0.12f), 0xFFD23F);
		mesh_tri(m, tip, r, v3(0, 0, 0.12f), 0xF2B01E);
		mesh_tri(m, tip, l, v3(0, 0, -0.12f), 0xF2B01E);
		mesh_tri(m, tip, r, v3(0, 0, -0.12f), 0xFFD23F);
	}
	up(m);
	// Schild
	m = &s_pu[PU_SHIELD]; mesh_init(m);
	mesh_sphere(m, v3(0, 0, 0), 0.38f, 10, 6, 0x29E6FF, 0x2E7DDC, 2);
	up(m);
	// Jetpack am Ruecken
	m = &s_jet; mesh_init(m);
	for (int sd = -1; sd <= 1; sd += 2) {
		mesh_cyl_y(m, v3(sd * 0.15f, 0.9f, 0.3f), 0.13f, 0.55f, 8, 0xC8CCD4, 0xE8ECF0);
		mesh_cone_y(m, v3(sd * 0.15f, 1.45f, 0.3f), 0.13f, 0.14f, 8, 0xE53935);
	}
	up(m);
}

// Figuren: Pivot von Arm/Bein oben, zeigen nach -y. Gesicht Richtung -z.
static void buildChar(int c) {
	CharMesh* cm = &s_char[c];
	unsigned skin = 0xE8B48C, top, pants, shoe, hair, acc;
	switch (c) {
	default: top = 0x1FB5A8; pants = 0x2A2F45; shoe = 0xFFFFFF; hair = 0x3A2418; acc = 0xFF7A1E; break;
	case 1: top = 0xE53935; pants = 0x3A4A6A; shoe = 0xFFD23F; hair = 0x1A1210; acc = 0x2E7DDC; skin = 0xB07850; break;
	case 2: top = 0xB8C0CC; pants = 0x5A6270; shoe = 0x404650; hair = 0x8A929E; acc = 0x29E6FF; skin = 0xC8D0DA; break;
	case 3: top = 0x8E5CFF; pants = 0x1E1E2A; shoe = 0xFF4FD8; hair = 0xE8C060; acc = 0xB6FF3A; skin = 0xF0C8A8; break;
	}
	Mesh* m = &cm->torso; mesh_init(m);
	mesh_box(m, v3(-0.25f, 0.85f, -0.14f), v3(0.25f, 1.42f, 0.14f), top);
	mesh_box(m, v3(-0.26f, 0.82f, -0.15f), v3(0.26f, 0.95f, 0.15f), col_mul(top, 0.7f));
	if (c == 0) mesh_box(m, v3(-0.2f, 1.25f, 0.12f), v3(0.2f, 1.45f, 0.24f), col_mul(top, 0.8f)); // Kapuze
	if (c == 2) mesh_box(m, v3(-0.12f, 1.05f, -0.16f), v3(0.12f, 1.25f, -0.14f), acc); // Brustlicht
	if (c == 3) mesh_box(m, v3(-0.26f, 1.1f, -0.15f), v3(0.26f, 1.16f, 0.15f), acc);
	up(m);

	m = &cm->head; mesh_init(m);
	mesh_box(m, v3(-0.07f, 1.4f, -0.06f), v3(0.07f, 1.48f, 0.06f), skin); // Hals
	mesh_box(m, v3(-0.18f, 1.46f, -0.18f), v3(0.18f, 1.82f, 0.17f), skin);
	if (c == 2) {
		mesh_box(m, v3(-0.16f, 1.58f, -0.2f), v3(0.16f, 1.7f, -0.17f), acc); // Visier
		mesh_box(m, v3(-0.02f, 1.82f, -0.02f), v3(0.02f, 2.0f, 0.02f), 0x606874);
		mesh_box(m, v3(-0.05f, 1.98f, -0.05f), v3(0.05f, 2.06f, 0.05f), acc);
	} else {
		mesh_box(m, v3(-0.1f, 1.62f, -0.19f), v3(-0.05f, 1.68f, -0.18f), 0x1A1A1A); // Augen
		mesh_box(m, v3(0.05f, 1.62f, -0.19f), v3(0.1f, 1.68f, -0.18f), 0x1A1A1A);
		mesh_box(m, v3(-0.19f, 1.72f, -0.19f), v3(0.19f, 1.86f, 0.18f), hair);
		mesh_box(m, v3(-0.19f, 1.5f, 0.05f), v3(0.19f, 1.8f, 0.19f), hair);
	}
	if (c == 0) { // Kopfhoerer
		mesh_box(m, v3(-0.23f, 1.55f, -0.06f), v3(-0.17f, 1.72f, 0.07f), acc);
		mesh_box(m, v3(0.17f, 1.55f, -0.06f), v3(0.23f, 1.72f, 0.07f), acc);
		mesh_box(m, v3(-0.21f, 1.84f, -0.03f), v3(0.21f, 1.89f, 0.03f), 0x2A2A30);
	}
	if (c == 1) { // Schirmmuetze
		mesh_box(m, v3(-0.2f, 1.8f, -0.19f), v3(0.2f, 1.92f, 0.19f), acc);
		mesh_box(m, v3(-0.17f, 1.8f, -0.36f), v3(0.17f, 1.84f, -0.18f), acc);
	}
	if (c == 3) { // Zopf
		mesh_box(m, v3(-0.06f, 1.45f, 0.18f), v3(0.06f, 1.78f, 0.3f), hair);
		mesh_box(m, v3(-0.07f, 1.7f, 0.17f), v3(0.07f, 1.76f, 0.24f), acc);
	}
	up(m);

	m = &cm->arm; mesh_init(m);
	mesh_box(m, v3(-0.07f, -0.42f, -0.07f), v3(0.07f, 0.02f, 0.07f), top);
	mesh_box(m, v3(-0.06f, -0.58f, -0.06f), v3(0.06f, -0.42f, 0.06f), skin);
	up(m);
	m = &cm->leg; mesh_init(m);
	mesh_box(m, v3(-0.1f, -0.72f, -0.1f), v3(0.1f, 0.02f, 0.1f), pants);
	mesh_box(m, v3(-0.11f, -0.86f, -0.2f), v3(0.11f, -0.72f, 0.1f), shoe);
	up(m);
}

void world_init(void) {
	buildTrack();
	buildObstacles();
	buildPickups();
	for (int c = 0; c < NUM_CHARS; c++) buildChar(c);
	mesh_init(&s_sky);
}

// ---------------------------------------------------------------- Farben
typedef struct { unsigned sky, skyTop, fog, ground, rail, wall, bldA, bldB, window, light; float night; } ZoneCol;
static ZoneCol zoneColors(const Run* r) {
	int za, zb;
	float t = run_zoneBlend(r, &za, &zb);
	const Zone* a = &g_zones[za]; const Zone* b = &g_zones[zb];
	ZoneCol z;
	z.sky = col_mix(a->sky, b->sky, t); z.skyTop = col_mix(a->skyTop, b->skyTop, t); z.fog = col_mix(a->fog, b->fog, t);
	z.ground = col_mix(a->ground, b->ground, t); z.rail = col_mix(a->rail, b->rail, t); z.wall = col_mix(a->wall, b->wall, t);
	z.bldA = col_mix(a->bldA, b->bldA, t); z.bldB = col_mix(a->bldB, b->bldB, t);
	z.window = col_mix(a->window, b->window, t); z.light = col_mix(a->light, b->light, t);
	z.night = lerpf(a->night, b->night, t);
	return z;
}
unsigned world_sky_color(const Run* r) { return zoneColors(r).fog; }

static void updateSky(const ZoneCol* z) {
	unsigned key = z->sky ^ (z->skyTop * 31u);
	if (key == s_skyKey && s_sky.n) return;
	s_skyKey = key;
	mesh_clear(&s_sky);
	float D = 230, W = 420;
	mesh_quad_grad(&s_sky, v3(-W, -20, -D), v3(W, -20, -D), v3(W, 60, -D), v3(-W, 60, -D), z->fog, z->sky);
	mesh_quad_grad(&s_sky, v3(-W, 60, -D), v3(W, 60, -D), v3(W, 200, -D), v3(-W, 200, -D), z->sky, z->skyTop);
	// Sonne / Mond
	unsigned sun = z->night > 0.5f ? 0xE8E8FF : 0xFFF2C0;
	for (int i = 0; i < 16; i++) {
		float a0 = i * 2 * PI / 16, a1 = (i + 1) * 2 * PI / 16;
		V3 c = v3(-60, 48, -D + 1);
		mesh_tri(&s_sky, c, v3(c.x + cosf(a0) * 9, c.y + sinf(a0) * 9, c.z), v3(c.x + cosf(a1) * 9, c.y + sinf(a1) * 9, c.z), sun);
	}
	// Ferne Skyline
	unsigned sil = col_mix(z->fog, z->skyTop, 0.35f);
	unsigned rs = 5;
	for (float x = -W; x < W; ) {
		float w = 10 + (hash(rs++) % 100) * 0.25f, h = 8 + (hash(rs++) % 100) * 0.4f;
		mesh_quad(&s_sky, v3(x, -20, -D + 2), v3(x + w, -20, -D + 2), v3(x + w, h, -D + 2), v3(x, h, -D + 2), sil);
		x += w + 1;
	}
	gfx_upload(&s_sky);
}

// ---------------------------------------------------------------- Zeichnen
static M4 at(float x, float y, float z) { return m4translate(x, y, z); }

static void drawChar(int c, M4 base, const Run* r, int pose, float t) {
	const CharMesh* cm = &s_char[c % NUM_CHARS];
	const Runner* p = r ? &r->p : NULL;
	float ph = p ? p->anim * 2 * PI : t * 2;
	float swing = 0.9f;
	float legL = sinf(ph) * swing, legR = -legL, armL = -legL * 0.9f, armR = legL * 0.9f;
	float bodyY = fabsf(cosf(ph)) * 0.08f;
	float bodyPitch = -0.18f; // nach vorne gelehnt
	M4 body = base;
	if (pose == 1) { // Idle
		legL = legR = 0; armL = 0.1f * sinf(t * 2); armR = -armL; bodyY = 0.02f * sinf(t * 3); bodyPitch = 0;
	} else if (p && !p->grounded && r->puTime[PU_JET] <= 0) { // Sprung
		legL = 0.9f; legR = -0.3f; armL = -2.4f; armR = -2.2f; bodyY = 0;
	} else if (p && r->puTime[PU_JET] > 0) {
		legL = 0.2f + sinf(t * 6) * 0.1f; legR = 0.1f; armL = armR = 0.4f; bodyPitch = -0.35f; bodyY = 0;
	}
	if (p && p->slide > 0) { // Rutschen: nach hinten gelehnt, Beine vorne
		float k = clampf(p->slide / 0.1f, 0, 1) * clampf((0.62f - p->slide) / 0.08f + 0.3f, 0, 1);
		M4 rot = m4rotX(1.25f * k);
		M4 tr = at(0, -0.45f * k, 0);
		body = m4mul(&base, &tr);
		M4 pv = at(0, 0.85f, 0); M4 pvi = at(0, -0.85f, 0);
		body = m4mul(&body, &pv); body = m4mul(&body, &rot); body = m4mul(&body, &pvi);
		legL = -1.3f * k; legR = -1.1f * k; armL = armR = 0.6f;
		bodyY = 0; bodyPitch = 0;
	} else {
		M4 b = at(0, bodyY, 0); body = m4mul(&base, &b);
		M4 pv = at(0, 0.85f, 0), rot = m4rotX(bodyPitch), pvi = at(0, -0.85f, 0);
		body = m4mul(&body, &pv); body = m4mul(&body, &rot); body = m4mul(&body, &pvi);
	}
	// Beine haengen am Becken, das nicht kippt (ausser beim Rutschen)
	M4 hipBase;
	if (p && p->slide > 0) hipBase = body;
	else { M4 by = at(0, bodyY, 0); hipBase = m4mul(&base, &by); }
	for (int sd = -1; sd <= 1; sd += 2) {
		M4 h = at(sd * 0.12f, 0.86f, 0), rx = m4rotX(sd < 0 ? legL : legR);
		M4 m = m4mul(&hipBase, &h); m = m4mul(&m, &rx);
		gfx_draw(&cm->leg, &m, 0xFFFFFF, 1, 1);
	}
	gfx_draw(&cm->torso, &body, 0xFFFFFF, 1, 1);
	gfx_draw(&cm->head, &body, 0xFFFFFF, 1, 1);
	for (int sd = -1; sd <= 1; sd += 2) {
		M4 s = at(sd * 0.32f, 1.38f, 0), rx = m4rotX(sd < 0 ? armL : armR), rz = m4rotZ(sd * 0.12f);
		M4 m = m4mul(&body, &s); m = m4mul(&m, &rz); m = m4mul(&m, &rx);
		gfx_draw(&cm->arm, &m, 0xFFFFFF, 1, 1);
	}
	if (r && r->puTime[PU_JET] > 0) gfx_draw(&s_jet, &body, 0xFFFFFF, 1, 1);
}

static void drawWorldStatic(float baseS, float camX, const ZoneCol* z, float range) {
	(void)camX;
	int k0 = (int)floorf((baseS - 20) / TILE), k1 = (int)floorf((baseS + range) / TILE);
	unsigned winTint = col_mix(0x3A5068, z->window, z->night);
	for (int k = k0; k <= k1; k++) {
		float zz = -(k * TILE - baseS);
		M4 m = at(0, 0, zz);
		gfx_draw(&s_tile, &m, z->ground, 1, 1);
		gfx_draw(&s_side, &m, z->wall, 1, 1);
		if ((k & 1) == 0) {
			gfx_draw(&s_pole, &m, 0xFFFFFF, 1, 1);
			gfx_draw(&s_beam, &m, z->light, 1, 0);
		}
		for (int sd = -1; sd <= 1; sd += 2) {
			unsigned h = hash((unsigned)k * 2 + (sd > 0));
			int b = h % NUM_BLD;
			float xo = sd * (8.6f + (h >> 8) % 3 * 0.6f);
			M4 bm = at(xo, 0.3f, zz);
			if (sd < 0) { M4 fl = m4scale(-1, 1, 1); bm = m4mul(&bm, &fl); }
			unsigned tint = ((h >> 4) & 1) ? z->bldA : z->bldB;
			gfx_draw(&s_bld[b], &bm, tint, 1, 1);
			gfx_draw(&s_win[b], &bm, winTint, 1, 0);
		}
	}
}

static void drawObstacles(const Run* r, float baseS, float range) {
	for (int i = 0; i < MAX_OBS; i++) {
		const Obstacle* o = &r->obs[i];
		if (!o->active) continue;
		float rel = o->s - baseS;
		if (rel > range || rel + o->len < -15) continue;
		M4 m = at(lane_x(o->lane), 0, -rel);
		switch (o->type) {
		case OB_WAGON:
			gfx_draw(&s_wagon[o->color & 3], &m, 0xFFFFFF, 1, 1);
			gfx_draw(&s_wagonLights, &m, o->speed > 0 ? 0xFFF2B0 : 0x707070, 1, 0);
			break;
		case OB_RAMP: gfx_draw(&s_ramp, &m, 0xFFFFFF, 1, 1); break;
		case OB_LOW: gfx_draw(&s_low, &m, 0xFFFFFF, 1, 1); break;
		case OB_HIGH: gfx_draw(&s_high, &m, 0xFFFFFF, 1, 1); break;
		case OB_WALL: gfx_draw(&s_wall, &m, 0xFFFFFF, 1, 1); break;
		}
	}
}

static const unsigned puColors[PU_COUNT] = { 0xFFD23F, 0xE53935, 0xFFB01E, 0x3CB46E, 0xFFD23F, 0x29E6FF };

static void drawPickups(const Run* r, float baseS, float range, int pass) {
	for (int i = 0; i < MAX_PICK; i++) {
		const Pickup* k = &r->picks[i];
		if (!k->active) continue;
		float rel = k->s - baseS;
		if (rel > range * 0.8f || rel < -10) continue;
		float bob = k->taken ? k->t * 4 : 0;
		float sc = k->taken ? 1 - k->t / 0.3f : 1;
		if (sc <= 0) continue;
		M4 m = at(k->x, k->y + bob, -rel);
		M4 rot = m4rotY(r->t * 3.0f + k->s * 0.3f), s = m4scale(sc, sc, sc);
		m = m4mul(&m, &rot); m = m4mul(&m, &s);
		if (k->kind == PU_COIN) { if (pass == 0) gfx_draw(&s_coin, &m, 0xFFFFFF, 1, 1); continue; }
		if (pass == 0) {
			float b = 1 + 0.1f * sinf(r->t * 5);
			M4 bs = m4scale(b, b, b), mm = m4mul(&m, &bs);
			gfx_draw(&s_pu[k->kind], &mm, 0xFFFFFF, 1, 1);
			M4 rm = at(k->x, 0.06f, -rel);
			gfx_draw(&s_ring, &rm, puColors[k->kind], 1, 0);
		} else {
			M4 bm = at(k->x, k->y + bob, -rel);
			gfx_draw(&s_bubble, &bm, puColors[k->kind], 0.28f, 0);
		}
	}
}

static void drawParts(const Run* r, float baseS) {
	for (int i = 0; i < MAX_PARTS; i++) {
		const Particle* q = &r->parts[i];
		if (!q->active) continue;
		float k = q->life / q->maxLife;
		float sz = q->size * (0.4f + 0.6f * k);
		M4 m = at(q->pos.x, q->pos.y, -(q->pos.z - baseS));
		M4 s = m4scale(sz, sz, sz);
		m = m4mul(&m, &s);
		gfx_draw(&s_cube, &m, q->color, k, 0);
	}
}

void world_cam_reset(Cam* c, const Run* r) { c->y = r->p.y; c->x = r->p.x; c->shake = 0; }

void world_cam_update(Cam* c, const Run* r, float dt) {
	float ty = r->puTime[PU_JET] > 0 ? r->p.y - 1.0f : fmaxf(r->p.floorY, r->p.y * 0.6f);
	if (r->state == RS_CRASH || r->state == RS_OVER) ty = c->y;
	c->y += (ty - c->y) * clampf(dt * 5, 0, 1);
	c->x += (r->p.x - c->x) * clampf(dt * 9, 0, 1);
	if (r->events & (EV_CRASH | EV_STUMBLE)) c->shake = 0.35f;
	c->shake *= expf(-dt * 6);
}

static void beginScene(const ZoneCol* z, M4 view) {
	gfx_begin3d(&view, 62, v3norm(v3(-0.4f, 0.85f, 0.3f)));
	updateSky(z);
	gfx_fog(0, 0, 0);
	gfx_draw(&s_sky, NULL, 0xFFFFFF, 1, 0);
	gfx_fog(z->fog, 70, 175);
}

void world_draw(const Run* r, const Cam* c) {
	ZoneCol z = zoneColors(r);
	const Runner* p = &r->p;
	float baseS = p->s;
	float sh = c->shake * sinf(r->t * 60);
	V3 eye = v3(c->x * 0.55f + sh * 0.3f, c->y + 3.4f + sh * 0.2f, 6.6f);
	V3 tgt = v3(c->x * 0.75f, c->y + 1.2f, -9.0f);
	if (r->puTime[PU_JET] > 0) { eye.y += 0.8f; eye.z += 1.0f; }
	M4 view = m4lookAt(eye, tgt, v3(0, 1, 0));
	// Sky relativ zur Kamera, damit er nie naeher kommt
	beginScene(&z, view);
	float range = 180;
	drawWorldStatic(baseS, c->x, &z, range);
	drawObstacles(r, baseS, range);
	drawPickups(r, baseS, range, 0);

	// Laeufer
	int blink = p->invuln > 0 && ((int)(r->t * 12) & 1);
	if (!blink) {
		M4 base = at(p->x, p->y, 0);
		M4 rz = m4rotZ(-p->tilt + p->lean * sinf(r->t * 20) * 0.3f);
		base = m4mul(&base, &rz);
		if (r->state == RS_CRASH || r->state == RS_OVER) {
			float k = clampf(r->stateT / 0.4f, 0, 1);
			M4 fall = m4rotX(-1.4f * k), tr = at(0, 0, 0.6f * k);
			base = m4mul(&base, &tr); base = m4mul(&base, &fall);
		}
		drawChar(r->setup.character, base, r, 0, r->t);
	}
	// Transparentes
	gfx_blend(1);
	M4 sm = at(p->x, p->floorY + 0.03f, 0);
	float ss = clampf(1 - (p->y - p->floorY) * 0.15f, 0.4f, 1);
	M4 sc = m4scale(ss, 1, ss * 1.2f); sm = m4mul(&sm, &sc);
	gfx_draw(&s_shadow, &sm, 0x000000, 0.35f, 0);
	drawPickups(r, baseS, range, 1);
	if (r->shield) {
		M4 bm = at(p->x, p->y + 0.95f, 0), bs = m4scale(1.45f, 1.6f, 1.45f);
		bm = m4mul(&bm, &bs);
		gfx_draw(&s_bubble, &bm, 0x29E6FF, 0.22f + 0.06f * sinf(r->t * 6), 0);
	}
	drawParts(r, baseS);
	gfx_blend(0);
}

void world_draw_menu(const Run* r, int character, float t) {
	ZoneCol z = zoneColors(r);
	// Figur schaut zur Kamera (dreht sich um), dahinter verlaeuft die Strecke in die Ferne
	float a = 0.35f * sinf(t * 0.3f);
	V3 eye = v3(1.2f + sinf(a) * 5.0f, 2.3f, 5.2f * cosf(a));
	M4 view = m4lookAt(eye, v3(-0.6f, 1.5f, -3.0f), v3(0, 1, 0));
	beginScene(&z, view);
	drawWorldStatic(r->p.s, 0, &z, 160);
	drawObstacles(r, r->p.s, 160);
	M4 base = at(0, 0, 0), ry = m4rotY(PI - 0.35f);
	base = m4mul(&base, &ry);
	drawChar(character, base, NULL, 1, t);
	gfx_blend(1);
	M4 sm = at(0, 0.03f, 0);
	gfx_draw(&s_shadow, &sm, 0x000000, 0.35f, 0);
	gfx_blend(0);
}

void world_draw_showcase(int character, float t, int pose) {
	V3 eye = v3(sinf(t * 0.8f) * 3.2f, 1.6f, -cosf(t * 0.8f) * 3.2f);
	M4 view = m4lookAt(eye, v3(0, 1.0f, 0), v3(0, 1, 0));
	gfx_begin3d(&view, 45, v3norm(v3(-0.4f, 0.85f, -0.5f)));
	gfx_fog(0, 0, 0);
	M4 base = at(0, 0, 0);
	if (pose == 0) {
		Run dummy; memset(&dummy, 0, sizeof dummy);
		dummy.p.anim = t * 1.4f; dummy.p.grounded = 1;
		drawChar(character, base, &dummy, 0, t);
	} else drawChar(character, base, NULL, 1, t);
	M4 rm = at(0, 0.0f, 0);
	gfx_draw(&s_ring, &rm, 0x29E6FF, 1, 0);
}
