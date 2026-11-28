// 3D-Szene: baut alle Meshes prozedural und zeichnet Spiel, Garage und Menue-Hintergrund
#include "scene.h"
#include "gfx.h"
#include <string.h>
#include <stdlib.h>

#define FOVY 45.0f

typedef struct {
	Mesh paint, accent, fixed;
	float wheelR, wfx, wbx, wz, wy;
	float topX, topY;
} CarModel;

static CarModel s_cars[NUM_BODIES];
static Mesh s_wheels[NUM_WHEELS];
static Mesh s_toppers[NUM_TOPPERS];
static Mesh s_ball, s_shadow, s_cube, s_flame, s_padBase, s_padOrb, s_turntable, s_garageBg;
static Mesh s_showBg, s_showLights; // Showroom im Hauptmenue
static Mesh s_arenaLit, s_arenaUnlit, s_arenaGlass, s_sky;
static int s_map = -1;
static V3 s_lightDir;

static const unsigned WHITE = 0xFFFFFF;
static const unsigned GLASS = 0x1A2433;
static const unsigned DARK = 0x202228;

// ---------------------------------------------------------------- Autos
static void buildCars(void) {
	for (int i = 0; i < NUM_BODIES; i++) {
		CarModel* c = &s_cars[i];
		mesh_init(&c->paint); mesh_init(&c->accent); mesh_init(&c->fixed);
	}
	CarModel* c;
	// 0: Falke - flacher Sportwagen
	c = &s_cars[0];
	c->wheelR = 0.33f; c->wfx = 0.78f; c->wbx = -0.78f; c->wz = 0.58f; c->wy = -CAR_HH + 0.33f;
	mesh_taper(&c->paint, -1.2f, 1.25f, -0.25f, 0.58f, -1.2f, 1.1f, 0.12f, 0.55f, WHITE);
	mesh_taper(&c->paint, 0.55f, 1.25f, 0.0f, 0.55f, 0.55f, 1.28f, 0.14f, 0.5f, WHITE);     // Motorhaube (Keil)
	mesh_taper(&c->fixed, -0.8f, 0.5f, 0.12f, 0.5f, -0.55f, 0.08f, 0.48f, 0.38f, GLASS);     // Kabine
	mesh_taper(&c->paint, -0.56f, 0.06f, 0.47f, 0.39f, -0.5f, 0.0f, 0.52f, 0.36f, WHITE);    // Dach
	mesh_box(&c->accent, v3(-1.27f, 0.42f, -0.62f), v3(-0.95f, 0.48f, 0.62f), WHITE);       // Spoiler
	mesh_box(&c->accent, v3(-1.13f, 0.12f, -0.4f), v3(-1.06f, 0.43f, -0.32f), WHITE);
	mesh_box(&c->accent, v3(-1.13f, 0.12f, 0.32f), v3(-1.06f, 0.43f, 0.4f), WHITE);
	mesh_box(&c->accent, v3(-1.0f, -0.08f, 0.575f), v3(1.1f, 0.02f, 0.6f), WHITE);          // Seitenstreifen
	mesh_box(&c->accent, v3(-1.0f, -0.08f, -0.6f), v3(1.1f, 0.02f, -0.575f), WHITE);
	mesh_box(&c->fixed, v3(1.2f, -0.06f, -0.5f), v3(1.28f, 0.04f, -0.28f), 0xFFF6C8);       // Scheinwerfer
	mesh_box(&c->fixed, v3(1.2f, -0.06f, 0.28f), v3(1.28f, 0.04f, 0.5f), 0xFFF6C8);
	mesh_box(&c->fixed, v3(-1.24f, 0.0f, -0.52f), v3(-1.18f, 0.1f, -0.3f), 0xFF2A2A);       // Ruecklichter
	mesh_box(&c->fixed, v3(-1.24f, 0.0f, 0.3f), v3(-1.18f, 0.1f, 0.52f), 0xFF2A2A);
	mesh_box(&c->fixed, v3(-1.15f, -0.32f, -0.5f), v3(1.2f, -0.24f, 0.5f), DARK);           // Unterboden
	c->topX = -0.25f; c->topY = 0.52f;

	// 1: Bulle - Truck
	c = &s_cars[1];
	c->wheelR = 0.4f; c->wfx = 0.8f; c->wbx = -0.8f; c->wz = 0.62f; c->wy = -CAR_HH + 0.4f;
	mesh_box(&c->paint, v3(-1.25f, -0.22f, -0.6f), v3(1.25f, 0.22f, 0.6f), WHITE);
	mesh_taper(&c->paint, -0.2f, 1.0f, 0.22f, 0.58f, -0.12f, 0.72f, 0.74f, 0.54f, WHITE);    // Fahrerhaus
	mesh_taper(&c->fixed, -0.1f, 0.85f, 0.38f, 0.6f, -0.05f, 0.7f, 0.66f, 0.56f, GLASS);     // Fenster
	mesh_box(&c->fixed, v3(-1.18f, 0.18f, -0.5f), v3(-0.3f, 0.24f, 0.5f), DARK);            // Ladeflaeche
	mesh_box(&c->accent, v3(-0.42f, 0.22f, -0.58f), v3(-0.32f, 0.82f, -0.48f), WHITE);      // Ueberrollbuegel
	mesh_box(&c->accent, v3(-0.42f, 0.22f, 0.48f), v3(-0.32f, 0.82f, 0.58f), WHITE);
	mesh_box(&c->accent, v3(-0.42f, 0.76f, -0.58f), v3(-0.32f, 0.84f, 0.58f), WHITE);
	mesh_box(&c->accent, v3(1.2f, -0.3f, -0.62f), v3(1.34f, -0.05f, 0.62f), WHITE);        // Stossstange
	mesh_box(&c->fixed, v3(0.05f, 0.74f, -0.35f), v3(0.4f, 0.82f, 0.35f), 0x2A2A2A);        // Lichtleiste
	for (int i = 0; i < 4; i++)
		mesh_box(&c->fixed, v3(0.32f, 0.76f, -0.3f + i * 0.16f), v3(0.42f, 0.84f, -0.2f + i * 0.16f), 0xFFF2A0);
	mesh_box(&c->fixed, v3(1.24f, 0.02f, -0.52f), v3(1.3f, 0.16f, -0.3f), 0xFFF6C8);
	mesh_box(&c->fixed, v3(1.24f, 0.02f, 0.3f), v3(1.3f, 0.16f, 0.52f), 0xFFF6C8);
	mesh_box(&c->fixed, v3(-1.29f, 0.0f, -0.55f), v3(-1.23f, 0.15f, -0.35f), 0xFF2A2A);
	mesh_box(&c->fixed, v3(-1.29f, 0.0f, 0.35f), v3(-1.23f, 0.15f, 0.55f), 0xFF2A2A);
	c->topX = 0.3f; c->topY = 0.76f;

	// 2: Kaefer - runder Buggy
	c = &s_cars[2];
	c->wheelR = 0.36f; c->wfx = 0.8f; c->wbx = -0.82f; c->wz = 0.68f; c->wy = -CAR_HH + 0.36f;
	mesh_taper(&c->paint, -1.15f, 1.15f, -0.24f, 0.55f, -1.05f, 1.0f, 0.12f, 0.52f, WHITE);
	mesh_taper(&c->paint, -1.05f, 1.0f, 0.12f, 0.52f, -0.7f, 0.45f, 0.42f, 0.42f, WHITE);
	mesh_taper(&c->paint, -0.7f, 0.45f, 0.42f, 0.42f, -0.45f, 0.15f, 0.58f, 0.3f, WHITE);
	mesh_taper(&c->fixed, -0.62f, 0.42f, 0.2f, 0.49f, -0.45f, 0.28f, 0.47f, 0.43f, GLASS);
	mesh_beam(&c->accent, v3(0.55f, 0.1f, -0.5f), v3(0.15f, 0.7f, -0.38f), 0.04f, WHITE);  // Ueberrollkaefig
	mesh_beam(&c->accent, v3(0.55f, 0.1f, 0.5f), v3(0.15f, 0.7f, 0.38f), 0.04f, WHITE);
	mesh_beam(&c->accent, v3(0.15f, 0.7f, -0.38f), v3(-0.6f, 0.7f, -0.38f), 0.04f, WHITE);
	mesh_beam(&c->accent, v3(0.15f, 0.7f, 0.38f), v3(-0.6f, 0.7f, 0.38f), 0.04f, WHITE);
	mesh_beam(&c->accent, v3(-0.6f, 0.7f, -0.38f), v3(-0.95f, 0.1f, -0.5f), 0.04f, WHITE);
	mesh_beam(&c->accent, v3(-0.6f, 0.7f, 0.38f), v3(-0.95f, 0.1f, 0.5f), 0.04f, WHITE);
	mesh_beam(&c->accent, v3(0.15f, 0.7f, -0.38f), v3(0.15f, 0.7f, 0.38f), 0.04f, WHITE);
	mesh_beam(&c->accent, v3(-0.6f, 0.7f, -0.38f), v3(-0.6f, 0.7f, 0.38f), 0.04f, WHITE);
	mesh_box(&c->accent, v3(1.1f, -0.28f, -0.56f), v3(1.24f, -0.1f, 0.56f), WHITE);
	mesh_cyl_z(&c->fixed, v3(1.1f, 0.05f, -0.32f), 0.09f, 0.04f, 8, 0xFFF6C8, 0xFFF6C8);
	mesh_cyl_z(&c->fixed, v3(1.1f, 0.05f, 0.32f), 0.09f, 0.04f, 8, 0xFFF6C8, 0xFFF6C8);
	mesh_box(&c->fixed, v3(-1.2f, -0.1f, 0.2f), v3(-1.05f, -0.02f, 0.3f), 0x9A9AA0);        // Auspuff
	mesh_box(&c->fixed, v3(-1.16f, -0.02f, -0.5f), v3(-1.1f, 0.08f, -0.32f), 0xFF2A2A);
	mesh_box(&c->fixed, v3(-1.16f, -0.02f, 0.32f), v3(-1.1f, 0.08f, 0.5f), 0xFF2A2A);
	c->topX = -0.2f; c->topY = 0.72f;

	// 3: Pfeil - Formelwagen
	c = &s_cars[3];
	c->wheelR = 0.35f; c->wfx = 0.88f; c->wbx = -0.8f; c->wz = 0.68f; c->wy = -CAR_HH + 0.35f;
	mesh_taper(&c->paint, 0.2f, 1.32f, -0.24f, 0.28f, 0.2f, 1.32f, 0.12f, 0.14f, WHITE);    // Nase
	mesh_taper(&c->paint, -1.0f, 0.35f, -0.24f, 0.45f, -0.9f, 0.25f, 0.2f, 0.38f, WHITE);    // Seitenkaesten
	mesh_taper(&c->paint, -0.62f, -0.2f, 0.2f, 0.16f, -0.62f, -0.4f, 0.5f, 0.1f, WHITE);     // Airbox
	mesh_taper(&c->fixed, -0.25f, 0.3f, 0.18f, 0.2f, -0.2f, 0.12f, 0.36f, 0.15f, GLASS);     // Cockpit
	mesh_box(&c->fixed, v3(-0.15f, 0.3f, -0.08f), v3(0.0f, 0.44f, 0.08f), 0xF2F2F2);        // Helm
	mesh_box(&c->accent, v3(1.12f, -0.32f, -0.72f), v3(1.42f, -0.24f, 0.72f), WHITE);       // Frontfluegel
	mesh_box(&c->accent, v3(-1.28f, 0.42f, -0.64f), v3(-0.96f, 0.5f, 0.64f), WHITE);        // Heckfluegel
	mesh_box(&c->accent, v3(-1.28f, 0.0f, -0.66f), v3(-0.96f, 0.5f, -0.62f), WHITE);
	mesh_box(&c->accent, v3(-1.28f, 0.0f, 0.62f), v3(-0.96f, 0.5f, 0.66f), WHITE);
	mesh_box(&c->accent, v3(0.3f, 0.1f, -0.06f), v3(1.3f, 0.125f, 0.06f), WHITE);           // Nasenstreifen
	mesh_box(&c->fixed, v3(-1.1f, -0.1f, -0.1f), v3(-1.0f, 0.05f, 0.1f), 0xFF2A2A);
	c->topX = -0.42f; c->topY = 0.5f;

	// 4: Kasten - kurzer, hoher Kompaktwagen (eigenes Design)
	c = &s_cars[4];
	c->wheelR = 0.36f; c->wfx = 0.74f; c->wbx = -0.76f; c->wz = 0.6f; c->wy = -CAR_HH + 0.36f;
	mesh_taper(&c->paint, -1.18f, 1.2f, -0.24f, 0.6f, -1.16f, 1.12f, 0.18f, 0.6f, WHITE);    // Unterbau
	mesh_taper(&c->paint, 0.55f, 1.12f, 0.18f, 0.6f, 0.55f, 1.06f, 0.26f, 0.56f, WHITE);    // kurze Haube
	mesh_taper(&c->fixed, -1.12f, 0.6f, 0.18f, 0.57f, -1.08f, 0.32f, 0.62f, 0.52f, GLASS);   // Glashaus
	mesh_box(&c->paint, v3(-1.1f, 0.62f, -0.53f), v3(0.34f, 0.68f, 0.53f), WHITE);           // flaches Dach
	mesh_box(&c->paint, v3(-0.5f, 0.18f, 0.575f), v3(-0.38f, 0.62f, 0.6f), WHITE);           // B-Saeulen
	mesh_box(&c->paint, v3(-0.5f, 0.18f, -0.6f), v3(-0.38f, 0.62f, -0.575f), WHITE);
	mesh_box(&c->accent, v3(-1.2f, 0.6f, -0.55f), v3(-1.0f, 0.7f, 0.55f), WHITE);           // Dachspoiler
	mesh_box(&c->accent, v3(0.5f, -0.24f, 0.6f), v3(1.0f, 0.12f, 0.66f), WHITE);            // Kotfluegel (eckig)
	mesh_box(&c->accent, v3(0.5f, -0.24f, -0.66f), v3(1.0f, 0.12f, -0.6f), WHITE);
	mesh_box(&c->accent, v3(-1.02f, -0.24f, 0.6f), v3(-0.5f, 0.12f, 0.66f), WHITE);
	mesh_box(&c->accent, v3(-1.02f, -0.24f, -0.66f), v3(-0.5f, 0.12f, -0.6f), WHITE);
	mesh_box(&c->accent, v3(1.16f, -0.3f, -0.6f), v3(1.26f, -0.1f, 0.6f), WHITE);           // Stossstange
	mesh_box(&c->fixed, v3(1.18f, 0.0f, -0.52f), v3(1.24f, 0.14f, -0.3f), 0xFFF6C8);
	mesh_box(&c->fixed, v3(1.18f, 0.0f, 0.3f), v3(1.24f, 0.14f, 0.52f), 0xFFF6C8);
	mesh_box(&c->fixed, v3(1.17f, 0.02f, -0.22f), v3(1.22f, 0.12f, 0.22f), 0x2A2A30);        // Grill
	mesh_box(&c->fixed, v3(-1.22f, 0.04f, -0.56f), v3(-1.16f, 0.16f, -0.36f), 0xFF2A2A);
	mesh_box(&c->fixed, v3(-1.22f, 0.04f, 0.36f), v3(-1.16f, 0.16f, 0.56f), 0xFF2A2A);
	mesh_box(&c->fixed, v3(-1.12f, -0.32f, -0.5f), v3(1.12f, -0.24f, 0.5f), DARK);
	c->topX = -0.35f; c->topY = 0.68f;

	// Raeder
	for (int w = 0; w < NUM_WHEELS; w++) {
		Mesh* m = &s_wheels[w];
		mesh_init(m);
		unsigned rim = g_rimColors[w];
		mesh_cyl_z(m, v3(0, 0, 0), 1.0f, 0.16f, 12, 0x1E1E22, 0x2A2A30);
		mesh_cyl_z(m, v3(0, 0, 0), 0.62f, 0.18f, 10, rim, rim);
		for (int k = 0; k < 3; k++) {
			float a = k * 2 * PI / 3;
			mesh_beam(m, v3(0, 0, 0.19f), v3(cosf(a) * 0.85f, sinf(a) * 0.85f, 0.19f), 0.07f, col_mul(rim, 0.75f));
			mesh_beam(m, v3(0, 0, -0.19f), v3(cosf(a) * 0.85f, sinf(a) * 0.85f, -0.19f), 0.07f, col_mul(rim, 0.75f));
		}
	}

	// Aufsaetze (Ursprung = Dachmitte)
	for (int t = 0; t < NUM_TOPPERS; t++) mesh_init(&s_toppers[t]);
	mesh_box(&s_toppers[1], v3(-0.02f, 0, -0.02f), v3(0.02f, 0.65f, 0.02f), 0x333333);     // Antenne
	mesh_sphere(&s_toppers[1], v3(0, 0.72f, 0), 0.12f, 8, 6, 0xFFD23F, 0xE53935, 2);
	mesh_box(&s_toppers[2], v3(-0.2f, 0, -0.2f), v3(0.2f, 0.05f, 0.2f), 0xFF7A1A);           // Pylone
	mesh_cone_y(&s_toppers[2], v3(0, 0.05f, 0), 0.16f, 0.5f, 10, 0xFF7A1A);
	mesh_cyl_y(&s_toppers[2], v3(0, 0.2f, 0), 0.11f, 0.08f, 10, 0xFFFFFF, 0xFFFFFF);
	mesh_cyl_y(&s_toppers[3], v3(0, 0, 0), 0.22f, 0.12f, 12, 0xE6B422, 0xE6B422);           // Krone
	for (int k = 0; k < 6; k++) {
		float a = k * 2 * PI / 6;
		V3 b = v3(cosf(a) * 0.19f, 0.1f, sinf(a) * 0.19f);
		mesh_cone_y(&s_toppers[3], b, 0.06f, 0.2f, 5, 0xF5CC3A);
		mesh_sphere(&s_toppers[3], v3(b.x, 0.32f, b.z), 0.035f, 5, 4, 0xE53935, 0xE53935, 0);
	}
	for (int k = 0; k < 14; k++) {                                                             // Heiligenschein
		float a0 = k * 2 * PI / 14, a1 = (k + 1) * 2 * PI / 14;
		mesh_beam(&s_toppers[4], v3(cosf(a0) * 0.3f, 0.4f, sinf(a0) * 0.3f), v3(cosf(a1) * 0.3f, 0.4f, sinf(a1) * 0.3f), 0.035f, 0xFFF3A0);
	}
}

// ---------------------------------------------------------------- Kleinkram
static void buildMisc(void) {
	mesh_init(&s_ball);
	mesh_sphere(&s_ball, v3(0, 0, 0), BALL_R, 22, 14, 0xF4F6FA, 0x252A38, 4);
	mesh_init(&s_shadow);
	mesh_disc_y(&s_shadow, v3(0, 0, 0), 1.0f, 16, 0x000000);
	mesh_init(&s_cube);
	mesh_box(&s_cube, v3(-0.5f, -0.5f, -0.5f), v3(0.5f, 0.5f, 0.5f), WHITE);
	mesh_init(&s_flame);
	mesh_cone_x(&s_flame, v3(0, 0, 0), 0.22f, 1.0f, 8, WHITE);
	mesh_cone_x(&s_flame, v3(0, 0, 0), 0.12f, 1.4f, 6, 0xFFFFFF);
	mesh_init(&s_padBase);
	mesh_cyl_y(&s_padBase, v3(0, 0, 0), 1.0f, 0.06f, 14, 0x2A2D35, 0x3A3E48);
	mesh_init(&s_padOrb);
	mesh_cyl_y(&s_padOrb, v3(0, 0, 0), 0.55f, 0.1f, 12, WHITE, WHITE);
	mesh_cone_y(&s_padOrb, v3(0, 0.1f, 0), 0.35f, 0.6f, 8, WHITE);
	mesh_init(&s_turntable);
	mesh_cyl_y(&s_turntable, v3(0, -0.62f, 0), 2.6f, 0.15f, 32, 0x3A3F4F, 0x4A5166);
	mesh_ring_y(&s_turntable, v3(0, -0.465f, 0), 2.35f, 2.5f, 32, 0x29E6FF);
	mesh_init(&s_garageBg);
	mesh_quad_grad(&s_garageBg, v3(-60, -20, -30), v3(60, -20, -30), v3(60, 40, -30), v3(-60, 40, -30), 0x0B1020, 0x2A3B66);
	mesh_quad(&s_garageBg, v3(-60, -0.62f, 30), v3(60, -0.62f, 30), v3(60, -0.62f, -30), v3(-60, -0.62f, -30), 0x161B2A);
	for (int i = 0; i < 9; i++) {
		float x = -16 + i * 4;
		mesh_quad(&s_garageBg, v3(x - 0.05f, -0.61f, 30), v3(x + 0.05f, -0.61f, 30), v3(x + 0.05f, -0.61f, -30), v3(x - 0.05f, -0.61f, -30), 0x22304F);
	}
}

// ---------------------------------------------------------------- Arena
static float profTop(const MapDef* m, float ax) {
	float W = m->W, H = m->H, R = m->R, GD = m->GD, G1 = goal_y1(m);
	if (ax <= W - R) return H;
	if (ax <= W) { float d = ax - (W - R); return H - R + sqrtf(fmaxf(0, R * R - d * d)); }
	if (ax <= W + GD - GOAL_RR) return G1;
	float d = ax - (W + GD - GOAL_RR);
	return G1 - GOAL_RR + sqrtf(fmaxf(0, GOAL_RR * GOAL_RR - d * d));
}
static float profBottom(const MapDef* m, float ax) {
	float W = m->W, GD = m->GD, RB = ARENA_RB;
	if (ax <= W - RB) return 0;
	if (ax <= W) { float d = ax - (W - RB); return RB - sqrtf(fmaxf(0, RB * RB - d * d)); }
	float G0 = goal_y0(m);
	if (ax <= W + GD - GOAL_RR) return G0;
	float d = ax - (W + GD - GOAL_RR);
	return G0 + GOAL_RR - sqrtf(fmaxf(0, GOAL_RR * GOAL_RR - d * d));
}

static void shiftZ(Mesh* m, int from, float dz) { for (int k = from; k < m->n; k++) m->v[k].z += dz; }

static unsigned rndCol(unsigned* r, const unsigned* pal, int n) { return pal[game_rand(r) % n]; }

static void crowdRow(Mesh* m, float x0, float x1, float y, float z, float step, unsigned* rng, const unsigned* pal, int npal) {
	for (float x = x0; x < x1; x += step) {
		if (game_randf(rng) < 0.15f) continue;
		float h = 0.45f + game_randf(rng) * 0.35f;
		unsigned c = rndCol(rng, pal, npal);
		float jx = (game_randf(rng) - 0.5f) * 0.3f;
		V3 a = v3(x + jx - 0.25f, y, z), b = v3(x + jx + 0.25f, y + h, z - 0.3f);
		mesh_quad(m, v3(a.x, a.y, a.z), v3(b.x, a.y, a.z), v3(b.x, b.y, a.z), v3(a.x, b.y, a.z), c);           // vorne
		mesh_quad(m, v3(a.x, b.y, a.z), v3(b.x, b.y, a.z), v3(b.x, b.y, b.z), v3(a.x, b.y, b.z), col_mul(c, 1.1f)); // oben
		mesh_box(m, v3(x + jx - 0.13f, y + h, z - 0.25f), v3(x + jx + 0.13f, y + h + 0.26f, z - 0.05f), 0xE8B894); // Kopf
	}
}

static void buildStands(const MapDef* mp, unsigned standCol, unsigned edgeCol, int crowd) {
	unsigned rng = 4242;
	float W = mp->W, H = mp->H, GD = mp->GD, Z = ARENA_Z;
	float ext = W + GD + 10;
	static const unsigned pal[] = { 0x2F7BFF, 0xFF8A1E, 0xF4F4F4, 0x3FB6FF, 0xFFB01E, 0x26262C, 0xE53935, 0x43C35B };
	// Tribuene hinter der Rueckwand (sichtbar ueber der Glasdecke)
	for (int k = 0; k < 6; k++) {
		float y0 = H - 2 + k * 1.7f, z0 = -Z - 1.5f - k * 2.4f;
		mesh_box(&s_arenaLit, v3(-ext, -1, z0 - 2.4f), v3(ext, y0 + 0.6f, z0), col_mul(standCol, 1.0f - k * 0.04f));
		mesh_beam(&s_arenaUnlit, v3(-ext, y0 + 0.62f, z0 + 0.02f), v3(ext, y0 + 0.62f, z0 + 0.02f), 0.05f, edgeCol);
		if (crowd) crowdRow(&s_arenaLit, -ext + 0.5f, ext - 0.5f, y0 + 0.6f, z0 - 0.4f, 1.1f, &rng, pal, 8);
	}
	// Tribuenen an den Stirnseiten
	for (int side = -1; side <= 1; side += 2) {
		for (int k = 0; k < 7; k++) {
			float xi = W + GD + 0.6f + k * 1.8f, xo = xi + 1.8f;
			float top = 2.5f + k * 2.6f;
			float x0 = side > 0 ? xi : -xo, x1 = side > 0 ? xo : -xi;
			mesh_box(&s_arenaLit, v3(x0, -1, -Z - 18), v3(x1, top, Z + 3), col_mul(standCol, 0.92f - k * 0.03f));
			mesh_beam(&s_arenaUnlit, v3(side > 0 ? xi : -xi, top + 0.02f, -Z - 18), v3(side > 0 ? xi : -xi, top + 0.02f, Z + 3), 0.05f, edgeCol);
			if (crowd) {
				for (float z = -Z - 16; z < Z + 2; z += 1.1f) {
					if (game_randf(&rng) < 0.2f) continue;
					float cx = side > 0 ? xi + 0.5f : -xi - 0.5f;
					unsigned c = pal[game_rand(&rng) % 8];
					float h = 0.45f + game_randf(&rng) * 0.3f;
					mesh_box(&s_arenaLit, v3(cx - 0.22f, top, z - 0.22f), v3(cx + 0.22f, top + h, z + 0.22f), c);
				}
			}
		}
	}
}

static void buildDecor(const MapDef* mp) {
	unsigned rng = 777;
	float W = mp->W, H = mp->H;
	// Himmel (Verlauf)
	mesh_quad_grad(&s_sky, v3(-500, -60, -220), v3(500, -60, -220), v3(500, 40, -220), v3(-500, 40, -220), mp->skyLow, col_mix(mp->skyLow, mp->sky, 0.6f));
	mesh_quad_grad(&s_sky, v3(-500, 40, -220), v3(500, 40, -220), v3(500, 160, -220), v3(-500, 160, -220), col_mix(mp->skyLow, mp->sky, 0.6f), mp->sky);
	switch (mp->theme) {
	case 0: { // Stadion: Flutlicht
		buildStands(mp, 0x56617A, 0xDDE6F5, 1);
		for (int i = -1; i <= 1; i += 2) {
			float x = i * (W + 6);
			mesh_beam(&s_arenaLit, v3(x, H, -ARENA_Z - 16), v3(x, H + 16, -ARENA_Z - 16), 0.35f, 0x7A8496);
			mesh_box(&s_arenaLit, v3(x - 3, H + 15.5f, -ARENA_Z - 16.6f), v3(x + 3, H + 19, -ARENA_Z - 15.8f), 0x4A5263);
			for (int a = 0; a < 4; a++)
				for (int b = 0; b < 2; b++)
					mesh_box(&s_arenaUnlit, v3(x - 2.6f + a * 1.35f, H + 15.9f + b * 1.5f, -ARENA_Z - 15.75f), v3(x - 1.5f + a * 1.35f, H + 17.1f + b * 1.5f, -ARENA_Z - 15.7f), 0xFFFBE8);
		}
		for (int i = 0; i < 14; i++) { // Wolken
			float x = -120 + game_randf(&rng) * 240, y = 40 + game_randf(&rng) * 40, z = -150 - game_randf(&rng) * 40;
			for (int k = 0; k < 4; k++) {
				float r = 5 + game_randf(&rng) * 5;
				mesh_box(&s_arenaUnlit, v3(x + k * 5 - r, y - r * 0.4f, z), v3(x + k * 5 + r, y + r * 0.4f, z + 1), 0xFFFFFF);
			}
		}
	} break;
	case 1: { // Neon-City: Skyline
		buildStands(mp, 0x231842, 0xFF2E9A, 1);
		static const unsigned win[] = { 0x29E6FF, 0xFF2E9A, 0xFFE94A, 0x8E5CFF };
		for (int i = 0; i < 46; i++) {
			float x = -110 + i * 5 + game_randf(&rng) * 3;
			float w = 2 + game_randf(&rng) * 3, h = 25 + game_randf(&rng) * 45, z = -45 - game_randf(&rng) * 50;
			mesh_box(&s_arenaLit, v3(x - w, -1, z - w), v3(x + w, h, z + w), col_mix(0x1A1236, 0x2C2052, game_randf(&rng)));
			unsigned wc = win[game_rand(&rng) % 4];
			for (float y = 3; y < h - 2; y += 2.2f) {
				if (game_randf(&rng) < 0.35f) continue;
				mesh_quad(&s_arenaUnlit, v3(x - w + 0.4f, y, z + w + 0.05f), v3(x + w - 0.4f, y, z + w + 0.05f),
				          v3(x + w - 0.4f, y + 0.6f, z + w + 0.05f), v3(x - w + 0.4f, y + 0.6f, z + w + 0.05f), wc);
			}
			if (game_randf(&rng) < 0.3f) mesh_beam(&s_arenaUnlit, v3(x, h, z), v3(x, h + 6, z), 0.15f, 0xFF2E9A);
		}
		for (int i = 0; i < 60; i++) {
			float x = -200 + game_randf(&rng) * 400, y = 50 + game_randf(&rng) * 100;
			mesh_box(&s_arenaUnlit, v3(x, y, -200), v3(x + 0.6f, y + 0.6f, -199.5f), 0xFFFFFF);
		}
	} break;
	case 2: { // Wueste: Duenen, Tafelberge, Kakteen, Sonne
		buildStands(mp, 0xB98A57, 0xFFF0D0, 1);
		mesh_cyl_z(&s_arenaUnlit, v3(45, 55, -200), 14, 0.5f, 24, 0xFFF3C4, 0xFFF3C4);
		for (int i = 0; i < 10; i++) {
			float x = -150 + i * 32 + game_randf(&rng) * 10, z = -80 - game_randf(&rng) * 60;
			float w = 14 + game_randf(&rng) * 12, h = 10 + game_randf(&rng) * 18;
			int st = s_arenaLit.n;
			mesh_taper(&s_arenaLit, x - w, x + w, -1, 10, x - w * 0.6f, x + w * 0.5f, h, 7, i & 1 ? 0xB0623A : 0xC27845);
			shiftZ(&s_arenaLit, st, z);
		}
		for (int i = 0; i < 12; i++) {
			float x = -160 + i * 28 + game_randf(&rng) * 10, z = -45 - game_randf(&rng) * 30;
			float w = 12 + game_randf(&rng) * 10;
			int st = s_arenaLit.n;
			mesh_taper(&s_arenaLit, x - w, x + w, -1, 8, x - 2, x + 2, 4 + game_randf(&rng) * 4, 2, 0xE7B979);
			shiftZ(&s_arenaLit, st, z);
		}
		for (int i = 0; i < 10; i++) {
			float x = (i & 1 ? 1 : -1) * (W + 25 + game_randf(&rng) * 30), z = -30 + game_randf(&rng) * 40;
			float h = 4 + game_randf(&rng) * 4;
			mesh_box(&s_arenaLit, v3(x - 0.5f, -1, z - 0.5f), v3(x + 0.5f, h, z + 0.5f), 0x3E8A4A);
			mesh_box(&s_arenaLit, v3(x + 0.5f, h * 0.45f, z - 0.35f), v3(x + 1.6f, h * 0.45f + 0.7f, z + 0.35f), 0x3E8A4A);
			mesh_box(&s_arenaLit, v3(x + 1.0f, h * 0.45f, z - 0.35f), v3(x + 1.6f, h * 0.8f, z + 0.35f), 0x3E8A4A);
		}
	} break;
	case 3: { // Eispalast: Berge und Kristalle
		buildStands(mp, 0xD8E9F7, 0x7CC8FF, 1);
		for (int i = 0; i < 9; i++) {
			float x = -160 + i * 40 + game_randf(&rng) * 15, z = -100 - game_randf(&rng) * 60;
			float r = 22 + game_randf(&rng) * 15, h = 35 + game_randf(&rng) * 30;
			mesh_cone_y(&s_arenaLit, v3(x, -1, z), r, h, 7, 0x8FB4D6);
			mesh_cone_y(&s_arenaLit, v3(x, -1 + h * 0.62f, z + 0.3f), r * 0.4f, h * 0.38f + 0.5f, 7, 0xFFFFFF);
		}
		for (int i = 0; i < 14; i++) {
			float x = (i & 1 ? 1 : -1) * (W + 22 + game_randf(&rng) * 30), z = -40 + game_randf(&rng) * 50;
			float h = 6 + game_randf(&rng) * 10;
			int st = s_arenaLit.n;
			mesh_taper(&s_arenaLit, x - 1, x + 1, -1, 1, x - 0.1f, x + 0.1f, h, 0.1f, 0xA8E4FF);
			shiftZ(&s_arenaLit, st, z);
		}
	} break;
	case 4: { // Orbit: Sterne, Planet, Asteroiden
		buildStands(mp, 0x2C3148, 0x7A5CFF, 0);
		for (int i = 0; i < 220; i++) {
			float x = -300 + game_randf(&rng) * 600, y = -20 + game_randf(&rng) * 170;
			float s = 0.3f + game_randf(&rng) * 0.6f;
			mesh_box(&s_arenaUnlit, v3(x, y, -210), v3(x + s, y + s, -209.5f), game_randf(&rng) < 0.2f ? 0xBFD4FF : 0xFFFFFF);
		}
		mesh_sphere(&s_arenaLit, v3(-55, 55, -170), 28, 20, 12, 0xC76B3A, 0xE8A15C, 2);
		int st = s_arenaLit.n;
		mesh_ring_y(&s_arenaLit, v3(0, 0, 0), 34, 46, 40, 0xD9C7A0);
		M4 rot = m4rotX(0.45f), rz = m4rotZ(-0.25f);
		M4 tr = m4mul(&rz, &rot);
		for (int k = st; k < s_arenaLit.n; k++) {
			Vtx* v = &s_arenaLit.v[k];
			V3 p = m4point(&tr, v3(v->x, v->y, v->z));
			V3 n = m4dir(&tr, v3(v->nx, v->ny, v->nz));
			v->x = p.x - 55; v->y = p.y + 55; v->z = p.z - 170;
			v->nx = n.x; v->ny = n.y; v->nz = n.z;
		}
		for (int i = 0; i < 16; i++) {
			float x = -90 + game_randf(&rng) * 180, y = H + 6 + game_randf(&rng) * 25, z = -40 - game_randf(&rng) * 60;
			mesh_sphere(&s_arenaLit, v3(x, y, z), 1 + game_randf(&rng) * 3, 6, 4, 0x6B6E7A, 0x55586A, 1);
		}
	} break;
	}
}

static unsigned teamCol(int t) { return t == 0 ? 0x2F7BFF : 0xFF8A1E; }

static void buildArena(const MapDef* mp) {
	mesh_clear(&s_arenaLit); mesh_clear(&s_arenaUnlit); mesh_clear(&s_arenaGlass); mesh_clear(&s_sky);
	float W = mp->W, GD = mp->GD, GH = mp->GH, Z = ARENA_Z;
	(void)GH;
	float XE = W + GD;
	// Aussenboden
	unsigned outer = col_mul(mp->floorB, 0.55f);
	if (mp->theme == 4) outer = 0x262A3A;
	mesh_quad(&s_arenaLit, v3(-400, -0.05f, 60), v3(400, -0.05f, 60), v3(400, -0.05f, -400), v3(-400, -0.05f, -400), outer);
	mesh_box(&s_arenaLit, v3(-XE - 0.5f, -1.0f, -Z - 0.5f), v3(XE + 0.5f, -0.01f, Z + 0.6f), col_mul(mp->wall, 0.9f));
	// Spielfeld-Kacheln
	int tiles = (int)(2 * W / 4.0f + 0.5f);
	float tw = 2 * W / tiles;
	for (int i = 0; i < tiles; i++) {
		float x0 = -W + i * tw, x1 = x0 + tw;
		unsigned c = (i & 1) ? mp->floorA : mp->floorB;
		mesh_quad(&s_arenaLit, v3(x0, 0, Z), v3(x1, 0, Z), v3(x1, 0, -Z), v3(x0, 0, -Z), c);
	}
	for (int t = 0; t < 2; t++) {
		float s = t == 0 ? -1.0f : 1.0f;
		(void)s;
	}
	// Linien
	unsigned lc = mp->line;
	mesh_quad(&s_arenaLit, v3(-0.12f, 0.02f, Z), v3(0.12f, 0.02f, Z), v3(0.12f, 0.02f, -Z), v3(-0.12f, 0.02f, -Z), lc);
	mesh_ring_y(&s_arenaLit, v3(0, 0.02f, 0), 3.6f, 3.85f, 32, lc);
	for (int t = 0; t < 2; t++) {
		float s = t == 0 ? -1.0f : 1.0f;
		float x = s * (W - 6);
		mesh_quad(&s_arenaLit, v3(x - 0.1f, 0.02f, Z), v3(x + 0.1f, 0.02f, Z), v3(x + 0.1f, 0.02f, -Z), v3(x - 0.1f, 0.02f, -Z), lc);
		(void)lc;
	}
	// Rueckwand (z = -Z) als Streifen zwischen Boden- und Deckenprofil
	float step = 0.5f;
	for (float x = -XE; x < XE - 1e-3f; x += step) {
		float x1 = fminf(x + step, XE);
		float ax0 = fabsf(x), ax1 = fabsf(x1);
		float b0 = profBottom(mp, ax0), b1 = profBottom(mp, ax1);
		float t0 = profTop(mp, ax0), t1 = profTop(mp, ax1);
		float xm = 0.5f * (x + x1);
		unsigned cb, ct;
		if (fabsf(xm) > W) {
			unsigned tc = teamCol(xm < 0 ? 0 : 1);
			cb = col_mul(tc, 0.25f); ct = col_mul(tc, 0.4f);
		} else {
			float k = clampf((fabsf(xm) - (W - 9)) / 9, 0, 1);
			unsigned base = col_mix(mp->wall, teamCol(xm < 0 ? 0 : 1), 0.3f * k);
			cb = col_mul(base, 0.75f); ct = col_mul(base, 1.1f);
		}
		float zw = -Z;
		mesh_tri_c(&s_arenaLit, v3(x, b0, zw), v3(x1, b1, zw), v3(x1, t1, zw), cb, cb, ct);
		mesh_tri_c(&s_arenaLit, v3(x, b0, zw), v3(x1, t1, zw), v3(x, t0, zw), cb, ct, ct);
	}
	// Wandpaneele
	for (float x = -W + 4; x < W - 3; x += 4) {
		float t = profTop(mp, fabsf(x)) - 0.6f;
		{ float yb0 = profBottom(mp, fabsf(x)) + 0.6f; mesh_quad(&s_arenaUnlit, v3(x - 0.06f, yb0, -Z + 0.03f), v3(x + 0.06f, yb0, -Z + 0.03f), v3(x + 0.06f, t, -Z + 0.03f), v3(x - 0.06f, t, -Z + 0.03f), col_mul(mp->wallAccent, 0.8f)); }
	}
	{ float yb = goal_y1(mp) + 0.8f; mesh_quad(&s_arenaUnlit, v3(-W + 0.5f, yb, -Z + 0.04f), v3(W - 0.5f, yb, -Z + 0.04f), v3(W - 0.5f, yb + 0.2f, -Z + 0.04f), v3(-W + 0.5f, yb + 0.2f, -Z + 0.04f), mp->wallAccent); }
	// Rueckwand-Grafik: Emblem in der Mitte und Pfeile in Teamfarbe Richtung gegnerisches Tor
	{
		float zw = -Z + 0.05f, cy = mp->H * 0.5f;
		unsigned ec = col_mix(mp->wall, mp->wallAccent, 0.75f);
		for (int k = 0; k < 40; k++) {
			float a0 = k * 2 * PI / 40, a1 = (k + 1) * 2 * PI / 40;
			mesh_beam(&s_arenaUnlit, v3(cosf(a0) * 4.2f, cy + sinf(a0) * 4.2f, zw), v3(cosf(a1) * 4.2f, cy + sinf(a1) * 4.2f, zw), 0.09f, ec);
			mesh_beam(&s_arenaUnlit, v3(cosf(a0) * 3.3f, cy + sinf(a0) * 3.3f, zw), v3(cosf(a1) * 3.3f, cy + sinf(a1) * 3.3f, zw), 0.04f, ec);
		}
		// Blitz im Emblem
		mesh_tri(&s_arenaUnlit, v3(0.6f, cy + 2.6f, zw), v3(-1.4f, cy - 0.3f, zw), v3(0.2f, cy - 0.3f, zw), ec);
		mesh_tri(&s_arenaUnlit, v3(-0.2f, cy + 0.3f, zw), v3(1.4f, cy + 0.3f, zw), v3(-0.6f, cy - 2.6f, zw), ec);
		for (int t = 0; t < 2; t++) {
			float dir = t == 0 ? 1.0f : -1.0f; // Blau greift nach rechts an
			unsigned tc = col_mix(mp->wall, teamCol(t), 0.55f);
			for (int k = 0; k < 3; k++) {
				float x = -dir * (W * 0.55f) + dir * k * 2.2f;
				mesh_beam(&s_arenaUnlit, v3(x, cy + 1.8f, zw), v3(x + dir * 1.5f, cy, zw), 0.22f, tc);
				mesh_beam(&s_arenaUnlit, v3(x + dir * 1.5f, cy, zw), v3(x, cy - 1.8f, zw), 0.22f, tc);
			}
		}
	}
	// Tornetz
	for (int t = 0; t < 2; t++) {
		float s = t == 0 ? -1.0f : 1.0f;
		unsigned nc = col_mix(teamCol(t), 0xFFFFFF, 0.5f);
		for (float x = W + 0.7f; x < XE - 0.05f; x += 0.7f)
			mesh_beam(&s_arenaUnlit, v3(s * x, profBottom(mp, x), -Z + 0.06f), v3(s * x, profTop(mp, x), -Z + 0.06f), 0.025f, nc);
		for (float y = goal_y0(mp) + 0.7f; y < goal_y1(mp) - 0.05f; y += 0.7f)
			mesh_beam(&s_arenaUnlit, v3(s * W, y, -Z + 0.06f), v3(s * (XE - 0.05f), y, -Z + 0.06f), 0.025f, nc);
	}
	// Waende / Decke / Tor als Extrusion entlang z
	Seg segs[MAX_SEGS]; int ns;
	game_build_arena(mp, segs, &ns);
	for (int i = 0; i < ns; i++) {
		Seg* s = &segs[i];
		if (i == 0) continue; // Boden
		V3 p0 = v3(s->a.x, s->a.y, -Z), p1 = v3(s->b.x, s->b.y, -Z), p2 = v3(s->b.x, s->b.y, Z), p3 = v3(s->a.x, s->a.y, Z);
		float mx = 0.5f * (s->a.x + s->b.x);
		int goal = fabsf(mx) > W + 0.01f;
		if (goal) {
			unsigned tc = col_mul(teamCol(mx < 0 ? 0 : 1), 0.35f);
			mesh_quad(&s_arenaLit, p0, p3, p2, p1, tc);
		} else if (s->n.y < -0.3f) {
			unsigned gc = mp->theme == 1 ? 0x7A3CFF : 0xBFE6FF;
			int st = s_arenaGlass.n;
			mesh_quad(&s_arenaGlass, p0, p3, p2, p1, gc);
			for (int k = st; k < s_arenaGlass.n; k++) s_arenaGlass.v[k].a = 0.22f;
		} else {
			mesh_quad(&s_arenaLit, p0, p3, p2, p1, col_mul(mp->wall, 1.15f));
		}
	}
	// Rahmen (vorne und hinten) entlang der Arenakontur
	for (int i = 0; i < ns; i++) {
		Seg* s = &segs[i];
		for (int k = 0; k < 2; k++) {
			float z = k ? Z : -Z + 0.1f;
			mesh_beam(&s_arenaUnlit, v3(s->a.x, s->a.y, z), v3(s->b.x, s->b.y, z), k ? 0.13f : 0.08f, mp->rim);
		}
	}
	// Glas-Rippen an der Decke
	for (float x = -W + 3; x < W - 2; x += 6)
		mesh_beam(&s_arenaUnlit, v3(x, mp->H, -Z), v3(x, mp->H, Z), 0.06f, col_mul(mp->rim, 0.8f));
	// Torrahmen in Teamfarbe
	for (int t = 0; t < 2; t++) {
		float x = (t == 0 ? -1 : 1) * W;
		unsigned tc = col_mix(teamCol(t), 0xFFFFFF, 0.15f);
		float y0 = goal_y0(mp), y1 = goal_y1(mp);
		mesh_beam(&s_arenaUnlit, v3(x, y0, Z), v3(x, y1, Z), 0.2f, tc);
		mesh_beam(&s_arenaUnlit, v3(x, y0, -Z + 0.1f), v3(x, y1, -Z + 0.1f), 0.2f, tc);
		mesh_beam(&s_arenaUnlit, v3(x, y1, -Z), v3(x, y1, Z), 0.2f, tc);
		mesh_beam(&s_arenaUnlit, v3(x, y0, -Z), v3(x, y0, Z), 0.2f, tc);
	}
	buildDecor(mp);
}

// ---------------------------------------------------------------- Init
void scene_init(void) {
	buildCars();
	buildMisc();
	mesh_init(&s_arenaLit); mesh_init(&s_arenaUnlit); mesh_init(&s_arenaGlass); mesh_init(&s_sky);
	for (int i = 0; i < NUM_BODIES; i++) { gfx_upload(&s_cars[i].paint); gfx_upload(&s_cars[i].accent); gfx_upload(&s_cars[i].fixed); }
	for (int i = 0; i < NUM_WHEELS; i++) gfx_upload(&s_wheels[i]);
	for (int i = 1; i < NUM_TOPPERS; i++) gfx_upload(&s_toppers[i]);
	gfx_upload(&s_ball); gfx_upload(&s_shadow); gfx_upload(&s_cube); gfx_upload(&s_flame);
	gfx_upload(&s_padBase); gfx_upload(&s_padOrb); gfx_upload(&s_turntable); gfx_upload(&s_garageBg);
	// Showroom: runde Rueckwand mit Lichtstreifen, Boden mit Leuchtringen
	mesh_init(&s_showBg); mesh_init(&s_showLights);
	mesh_quad(&s_showBg, v3(-40, -0.62f, 20), v3(40, -0.62f, 20), v3(40, -0.62f, -20), v3(-40, -0.62f, -20), 0x10131E);
	const float RW = 9.0f;
	for (int i = 0; i < 28; i++) {
		float a0 = PI * (1.05f + 0.9f * i / 28), a1 = PI * (1.05f + 0.9f * (i + 1) / 28);
		V3 p0 = v3(cosf(a0) * RW, -0.62f, sinf(a0) * RW), p1 = v3(cosf(a1) * RW, -0.62f, sinf(a1) * RW);
		V3 p2 = v3(p1.x, 9, p1.z), p3 = v3(p0.x, 9, p0.z);
		mesh_quad_grad(&s_showBg, p0, p1, p2, p3, 0x1A2036, 0x070910);
		if (i % 3 == 1) {
			float am = 0.5f * (a0 + a1), r = RW - 0.05f;
			mesh_beam(&s_showLights, v3(cosf(am) * r, -0.5f, sinf(am) * r), v3(cosf(am) * r, 7.5f, sinf(am) * r), 0.06f, WHITE);
		}
	}
	mesh_ring_y(&s_showLights, v3(0, -0.6f, 0), 3.0f, 3.12f, 40, WHITE);
	mesh_ring_y(&s_showLights, v3(0, -0.6f, 0), 4.2f, 4.27f, 40, WHITE);
	mesh_ring_y(&s_showLights, v3(0, -0.6f, 0), 5.6f, 5.65f, 48, WHITE);
	for (int i = 0; i < 12; i++) {
		float a = i * PI / 6;
		mesh_beam(&s_showLights, v3(cosf(a) * 3.2f, -0.6f, sinf(a) * 3.2f), v3(cosf(a) * 5.5f, -0.6f, sinf(a) * 5.5f), 0.02f, WHITE);
	}
	gfx_upload(&s_showBg); gfx_upload(&s_showLights);
	s_lightDir = v3norm(v3(0.35f, 1.0f, 0.55f)); // Richtung ZUM Licht
}

void scene_set_map(int idx) {
	if (idx == s_map) return;
	gfx_release(&s_arenaLit); gfx_release(&s_arenaUnlit); gfx_release(&s_arenaGlass); gfx_release(&s_sky);
	buildArena(&g_maps[idx]);
	gfx_upload(&s_arenaLit); gfx_upload(&s_arenaUnlit); gfx_upload(&s_arenaGlass); gfx_upload(&s_sky);
	s_map = idx;
}
int scene_current_map(void) { return s_map; }
int scene_debug_counts(int* lit, int* unlit, int* glass) { *lit = s_arenaLit.n; *unlit = s_arenaUnlit.n; *glass = s_arenaGlass.n; return s_ball.n; }

// ---------------------------------------------------------------- Zeichnen
static void drawCarModel(const CarStyle* st, int team, const M4* base, float wheelRot, float boostFx, float t) {
	const CarModel* cm = &s_cars[st->body % NUM_BODIES];
	unsigned paint = team == 0 ? g_paintBlue[st->paint % NUM_PAINTS] : g_paintOrange[st->paint % NUM_PAINTS];
	unsigned accent = g_accentColors[st->accent % NUM_ACCENTS];
	gfx_draw(&cm->paint, base, paint, 1, 1);
	gfx_draw(&cm->accent, base, accent, 1, 1);
	gfx_draw(&cm->fixed, base, WHITE, 1, 1);
	const Mesh* wm = &s_wheels[st->wheel % NUM_WHEELS];
	for (int i = 0; i < 4; i++) {
		float x = (i & 1) ? cm->wfx : cm->wbx;
		float z = (i & 2) ? cm->wz : -cm->wz;
		M4 tr = m4translate(x, cm->wy, z), rz = m4rotZ(-wheelRot), sc = m4scale(cm->wheelR, cm->wheelR, 1);
		M4 m = m4mul(base, &tr); m = m4mul(&m, &rz); m = m4mul(&m, &sc);
		gfx_draw(wm, &m, WHITE, 1, st->wheel == 3 ? 0 : 1);
	}
	if (st->topper % NUM_TOPPERS) {
		M4 tr = m4translate(cm->topX, cm->topY, 0);
		M4 m = m4mul(base, &tr);
		gfx_draw(&s_toppers[st->topper % NUM_TOPPERS], &m, WHITE, 1, 1);
	}
	if (boostFx > 0.01f) {
		float flick = 0.8f + 0.25f * sinf(t * 47) + 0.15f * sinf(t * 31);
		M4 tr = m4translate(-1.22f, 0.0f, 0), sc = m4scale(-1.3f * boostFx * flick, 1.1f * boostFx, 1.1f * boostFx);
		M4 m = m4mul(base, &tr); m = m4mul(&m, &sc);
		gfx_draw(&s_flame, &m, g_trailColors[st->trail % NUM_TRAILS], 1, 0);
	}
}

static M4 carMatrix(const Car* c, float z) {
	M4 m = m4translate(c->pos.x, c->pos.y, z);
	M4 r = m4rotZ(c->ang);
	m = m4mul(&m, &r);
	if (c->face < 0) { M4 f = m4rotX(PI); m = m4mul(&m, &f); }
	if (c->rollAngle != 0) { M4 rr = m4rotX(c->rollAngle); m = m4mul(&m, &rr); } // Air Roll
	if (c->turnAnim > 0) { M4 y = m4rotY(PI * c->turnAnim * c->turnAnim); m = m4mul(&m, &y); }
	if (c->rollAnim > 0) { M4 x = m4rotX(PI * c->rollAnim); m = m4mul(&m, &x); }
	return m;
}

static void drawShadow(float x, float y, float size, float z) {
	if (y > 12) return;
	float k = clampf(1 - y / 12, 0, 1);
	M4 m = m4translate(x, 0.035f, z), s = m4scale(size * (0.7f + 0.5f * (1 - k)), 1, size * 0.8f);
	m = m4mul(&m, &s);
	gfx_draw(&s_shadow, &m, 0x000000, 0.45f * k, 0);
}

static float carZ(int i) { static const float zz[6] = { 0.0f, 0.0f, -0.9f, 0.9f, 0.9f, -0.9f }; return zz[i % 6]; }

#define CAM_TAN 0.4142f            // tan(FOVY / 2)
#define CAM_ASPECT (400.0f / 240.0f)

// Zielausschnitt: alle Autos und der Ball sollen im Bild sein
static void cameraTarget(const Game* g, float* tx, float* ty, float* td) {
	float minx = g->ball.pos.x, maxx = minx, miny = g->ball.pos.y, maxy = miny;
	if (g->ball.hidden) { minx = 1e9f; maxx = -1e9f; miny = 1e9f; maxy = -1e9f; }
	for (int i = 0; i < g->ncars; i++) {
		V2 p = g->cars[i].pos;
		minx = fminf(minx, p.x); maxx = fmaxf(maxx, p.x);
		miny = fminf(miny, p.y); maxy = fmaxf(maxy, p.y);
	}
	if (minx > maxx) { minx = maxx = 0; miny = maxy = g->map.H * 0.5f; }
	const float mx = 7.0f, my = 4.0f;                   // Rand um die Objekte
	float hw = (maxx - minx) * 0.5f + mx, hh = (maxy - miny) * 0.5f + my;
	float dMin = 16.0f, dMax = (g->map.W + g->map.GD + 3.0f) / (CAM_TAN * CAM_ASPECT); // ganz nah ... ganze Arena
	float d = fmaxf(hw / (CAM_TAN * CAM_ASPECT), hh / CAM_TAN);
	d = clampf(d, dMin, dMax);
	float cx = (minx + maxx) * 0.5f, cy = (miny + maxy) * 0.5f;
	// nicht zu weit ueber die Arena hinaus schauen
	float viewHW = CAM_TAN * CAM_ASPECT * d, viewHH = CAM_TAN * d;
	float limX = fmaxf(0, g->map.W + g->map.GD + 2 - viewHW);
	cx = clampf(cx, -limX, limX);
	float lo = viewHH - 2.0f, hi = g->map.H - viewHH + 2.5f;
	cy = lo <= hi ? clampf(cy, lo, hi) : g->map.H * 0.5f;
	*tx = cx; *ty = cy; *td = d;
}

void scene_camera_reset(Camera* cam, const Game* g) {
	cameraTarget(g, &cam->x, &cam->y, &cam->dist);
	scene_camera_update(cam, g, 0);
}

void scene_camera_update(Camera* cam, const Game* g, float dt) {
	float tx, ty, td;
	cameraTarget(g, &tx, &ty, &td);
	float k = clampf(dt * 3.5f, 0, 1);
	float kz = clampf(dt * (td > cam->dist ? 3.0f : 1.6f), 0, 1); // schnell raus, sanft rein
	cam->x += (tx - cam->x) * k;
	cam->y += (ty - cam->y) * k;
	cam->dist += (td - cam->dist) * kz;
	float sx = 0, sy = 0;
	if (g->shake > 0) {
		sx = sinf(g->gameTime * 71) * g->shake * 0.6f;
		sy = cosf(g->gameTime * 59) * g->shake * 0.6f;
	}
	cam->eye = v3(cam->x + sx, cam->y + 1.2f + sy, cam->dist);
	cam->target = v3(cam->x + sx, cam->y + sy, 0);
}

typedef struct { unsigned sky, gnd; float fogStart, fogDens, fogMax; } Env;
static const Env s_env[5] = {
	{ 0xA8B8D8, 0x5E5A50, 45, 1.0f / 140, 0.55f },   // Stadion
	{ 0x9A80D0, 0x3A2C55, 40, 1.0f / 110, 0.70f },   // Neon
	{ 0xE0C0A0, 0x6A5038, 45, 1.0f / 130, 0.60f },   // Wueste
	{ 0xC8E4FF, 0x7890A8, 40, 1.0f / 120, 0.65f },   // Eis
	{ 0x9098C8, 0x30344A, 60, 1.0f / 200, 0.40f },   // Orbit
};

static float s_camDist = 27;
static void drawWorld(const Game* g) {
	const Env* e = &s_env[g->map.theme % 5];
	gfx_set_env(e->sky, e->gnd, g->map.skyLow, e->fogStart + fmaxf(0, s_camDist - 27), e->fogDens, e->fogMax); // Nebel wandert mit dem Zoom
	gfx_draw(&s_sky, NULL, WHITE, 1, GFX_NOFOG);
	gfx_draw(&s_arenaLit, NULL, WHITE, 1, 1);
	gfx_draw(&s_arenaUnlit, NULL, WHITE, 1, 0);
	// Boost-Pads
	for (int i = 0; i < g->npads; i++) {
		const Pad* p = &g->pads[i];
		float sz = p->big ? 1.25f : 0.8f;
		M4 m = m4translate(p->x, 0.0f, 0), s = m4scale(sz, 1, sz);
		M4 mm = m4mul(&m, &s);
		gfx_draw(&s_padBase, &mm, WHITE, 1, 1);
		if (p->timer <= 0) {
			float bob = 0.12f * sinf(g->gameTime * 4 + i);
			M4 t = m4translate(p->x, 0.08f + bob, 0), r = m4rotY(g->gameTime * 2), s2 = m4scale(sz, p->big ? 1.4f : 0.8f, sz);
			M4 m2 = m4mul(&t, &r); m2 = m4mul(&m2, &s2);
			gfx_draw(&s_padOrb, &m2, p->big ? 0xFFB020 : 0xFFE070, 1, 0);
		}
	}
	// Autos
	for (int i = 0; i < g->ncars; i++) {
		const Car* c = &g->cars[i];
		M4 m = carMatrix(c, carZ(i));
		drawCarModel(&c->style, c->team, &m, c->wheelRot, c->boostFx, g->gameTime + i);
	}
	// Ball
	if (!g->ball.hidden) {
		M4 m = m4translate(g->ball.pos.x, g->ball.pos.y, 0), r = m4rotZ(g->ball.rot);
		m = m4mul(&m, &r);
		static const unsigned shotTint[5] = { 0xFFFFFF, 0xC77DFF, 0xFFC93C, 0xFF6A4A, 0x7FF4FF };
		int sh = g->ball.shot % 5;
		gfx_draw(&s_ball, &m, shotTint[sh], 1, sh ? 0 : 1); // Spezialschuss: Ball leuchtet
		if (sh) {
			float pz = 1.18f + 0.08f * sinf(g->gameTime * 30);
			M4 sc = m4scale(pz, pz, pz), mm = m4mul(&m, &sc);
			gfx_blend(1);
			gfx_draw(&s_ball, &mm, shotTint[sh], 0.35f, 0);
			gfx_blend(0);
		}
	}
	// Partikel
	for (int i = 0; i < MAX_PARTICLES; i++) {
		const Particle* p = &g->parts[i];
		if (!p->active) continue;
		float s = p->size * clampf(p->life / p->maxLife * 1.5f, 0, 1);
		M4 m = m4translate(p->pos.x, p->pos.y, p->pos.z), sc = m4scale(s, s, s), r = m4rotZ(p->life * 6);
		m = m4mul(&m, &r); m = m4mul(&m, &sc);
		gfx_draw(&s_cube, &m, p->color, 1, 0);
	}
	// Transparentes zuletzt
	gfx_blend(1);
	for (int i = 0; i < g->ncars; i++) {
		const Car* c = &g->cars[i];
		if (c->pos.y < 8 && fabsf(c->pos.x) < g->map.W + g->map.GD - 0.5f) drawShadow(c->pos.x, c->pos.y - CAR_HH, 1.5f, carZ(i));
	}
	if (!g->ball.hidden) drawShadow(g->ball.pos.x, g->ball.pos.y - BALL_R, 1.6f, 0);
	gfx_draw(&s_arenaGlass, NULL, WHITE, 1, 0);
	gfx_blend(0);
}

void scene_draw_game(const Game* g, const Camera* cam) {
	M4 view = m4lookAt(cam->eye, cam->target, v3(0, 1, 0));
	gfx_begin3d(&view, FOVY, s_lightDir);
	s_camDist = cam->eye.z;
	drawWorld(g);
}

void scene_draw_menu(const Game* demo, float t) {
	float x = sinf(t * 0.12f) * (demo->map.W - 10);
	V3 eye = v3(x + 6 * sinf(t * 0.2f), 7 + 2 * sinf(t * 0.17f), 21 + 3 * cosf(t * 0.15f));
	V3 tgt = v3(x * 0.8f, 4.5f, 0);
	M4 view = m4lookAt(eye, tgt, v3(0, 1, 0));
	gfx_begin3d(&view, FOVY, s_lightDir);
	drawWorld(demo);
}

void scene_draw_garage(const CarStyle* st, int team, float t) {
	V3 eye = v3(0, 1.45f, 4.9f), tgt = v3(0, -0.02f, 0);
	M4 view = m4lookAt(eye, tgt, v3(0, 1, 0));
	gfx_begin3d(&view, 40, v3norm(v3(0.5f, 1.0f, 0.8f)));
	gfx_draw(&s_garageBg, NULL, WHITE, 1, 0);
	M4 rt = m4rotY(t * 0.6f);
	gfx_draw(&s_turntable, &rt, WHITE, 1, 1);
	M4 lift = m4translate(0, -0.47f + CAR_HH, 0);
	M4 m = m4mul(&rt, &lift);
	drawCarModel(st, team, &m, t * 2, 0.6f + 0.4f * sinf(t * 3), t);
	gfx_blend(1);
	M4 sm = m4translate(0, -0.455f, 0), ss = m4scale(1.6f, 1, 0.9f);
	sm = m4mul(&rt, &sm); sm = m4mul(&sm, &ss);
	gfx_draw(&s_shadow, &sm, 0x000000, 0.5f, 0);
	gfx_blend(0);
}

void scene_draw_showroom(const CarStyle* st, int team, float t) {
	// Auto etwas rechts der Mitte, links ist Platz fuer Logo und Spielerkarte
	V3 eye = v3(-1.6f, 1.4f, 6.2f), tgt = v3(-1.3f, 0.1f, 0);
	M4 view = m4lookAt(eye, tgt, v3(0, 1, 0));
	gfx_begin3d(&view, 42, v3norm(v3(0.4f, 1.0f, 0.9f)));
	unsigned tc = team ? 0xFF8A1E : 0x2F7BFF;
	gfx_draw(&s_showBg, NULL, WHITE, 1, 0);
	float pulse = 0.75f + 0.25f * sinf(t * 2.0f);
	gfx_draw(&s_showLights, NULL, col_mul(tc, pulse), 1, 0);
	M4 rt = m4rotY(0.5f + t * 0.45f);
	gfx_draw(&s_turntable, &rt, WHITE, 1, 1);
	M4 lift = m4translate(0, -0.47f + CAR_HH, 0);
	M4 m = m4mul(&rt, &lift);
	drawCarModel(st, team, &m, t * 1.5f, 0, t);
	gfx_blend(1);
	M4 sm = m4translate(0, -0.455f, 0), ss = m4scale(1.6f, 1, 0.9f);
	sm = m4mul(&rt, &sm); sm = m4mul(&sm, &ss);
	gfx_draw(&s_shadow, &sm, 0x000000, 0.5f, 0);
	gfx_blend(0);
}

// Nur fuer Werkzeuge (Icon-Erzeugung): Auto mit Ball ohne Hintergrund
void scene_draw_icon(const CarStyle* st, int team) {
	V3 eye = v3(1.2f, 1.6f, 5.0f), tgt = v3(0.45f, 0.55f, 0);
	M4 view = m4lookAt(eye, tgt, v3(0, 1, 0));
	gfx_begin3d(&view, 40, v3norm(v3(0.5f, 1.0f, 0.8f)));
	M4 car = m4rotY(-0.55f);
	M4 tilt = m4rotZ(0.18f);
	car = m4mul(&car, &tilt);
	drawCarModel(st, team, &car, 0.3f, 1.0f, 0.4f);
	M4 b = m4translate(1.55f, 1.55f, -0.6f), sc = m4scale(0.55f, 0.55f, 0.55f), r = m4rotZ(0.5f);
	b = m4mul(&b, &sc); b = m4mul(&b, &r);
	gfx_draw(&s_ball, &b, 0xFFFFFF, 1, 1);
}

// Weltpunkt -> Bildschirmkoordinate (oberer Bildschirm, 400x240); 0 wenn hinter der Kamera
int scene_project(const Camera* cam, V3 p, float* sx, float* sy) {
	M4 view = m4lookAt(cam->eye, cam->target, v3(0, 1, 0));
	V3 q = m4point(&view, p);
	if (q.z > -0.5f) return 0;
	float f = 1.0f / tanf(FOVY * PI / 360.0f), a = 400.0f / 240.0f;
	*sx = (f / a * q.x / -q.z * 0.5f + 0.5f) * 400.0f;
	*sy = (1 - (f * q.y / -q.z * 0.5f + 0.5f)) * 240.0f;
	return 1;
}
