// Objektmodelle (Truhen, Tueren, Schalter, Schrein, Geschosse ...)
#include "models.h"
#include "gfx.h"
#include <string.h>

Mesh g_om[OM_COUNT];
static void up(Mesh* m) { mesh_bounds(m); gfx_upload(m); }
#define blade mdl_blade

void models_build_objects(void) {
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
	// Splitter / Dorn / schwebender Knochen (entlang +y)
	m = &g_om[OM_SPIKE];
	mesh_capsule(m, v3(0, 0, 0), v3(0, 0.8f, 0), 0.11f, 0.012f, 6, 0xFFFFFF);
	// Lumi: leuchtender Kern
	m = &g_om[OM_LUMI];
	mesh_ellipsoid(m, v3(0, 0, 0), v3(0.05f, 0.06f, 0.05f), 8, 6, 0xFFFFFF);
	// Lumi: ein Bluetenblatt (gewoelbt, nach oben), Alpha zur Spitze hin weich
	m = &g_om[OM_LUMIWING];
	{
		const int N = 6;
		for (int i = 0; i < N; i++) {
			float t0 = (float)i / N, t1 = (float)(i + 1) / N;
			float w0 = sinf(t0 * PI) * 0.055f + 0.005f, w1 = sinf(t1 * PI) * 0.055f + 0.005f;
			float y0 = t0 * 0.15f, y1 = t1 * 0.15f, z0 = t0 * t0 * 0.06f, z1 = t1 * t1 * 0.06f;
			float a0 = 0.95f - t0 * 0.75f, a1 = 0.95f - t1 * 0.75f;
			V3 n = v3(0, 0, 1);
			mesh_vert(m, v3(-w0, y0, z0), n, 0xFFFFFF, a0); mesh_vert(m, v3(w0, y0, z0), n, 0xFFFFFF, a0); mesh_vert(m, v3(w1, y1, z1), n, 0xFFFFFF, a1);
			mesh_vert(m, v3(-w0, y0, z0), n, 0xFFFFFF, a0); mesh_vert(m, v3(w1, y1, z1), n, 0xFFFFFF, a1); mesh_vert(m, v3(-w1, y1, z1), n, 0xFFFFFF, a1);
		}
	}
	for (int i = 0; i < OM_COUNT; i++) up(&g_om[i]);
}
