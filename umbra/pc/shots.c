// Test-Screenshots mit dem Software-Renderer
#include "../source/game.h"
#include "../source/render.h"
#include "../source/tex.h"
#include "../source/gfx.h"
#include <stdio.h>
#include <string.h>
void soft_clear(unsigned rgb); void soft_save(const char* path);

static unsigned atlas[TEX_SIZE * TEX_SIZE];
static const char* out = ".";

static void shot(const char* name) {
	char path[512];
	soft_clear(g_lv.th->fog);
	render_world();
	snprintf(path, sizeof path, "%s/%s.ppm", out, name);
	soft_save(path);
}
static void step(int frames, Input* in) { for (int i = 0; i < frames; i++) game_update(1 / 60.0f, in); }
static void placeAt(int cx, int cz, float yaw) {
	g.pl.p = lvl_center(cx, cz); g.pl.p.y = lvl_ground(g.pl.p.x, g.pl.p.z); g.pl.yaw = yaw;
	g.cam.yaw = yaw; g.cam.eye = v3add(g.pl.p, v3(-sinf(yaw) * 5, 3, -cosf(yaw) * 5));
}

int main(int argc, char** argv) {
	if (argc > 1) out = argv[1];
	tex_generate(atlas);
	gfx_tex_init(atlas);
	models_init();
	Input none; memset(&none, 0, sizeof(none));
	game_new();
	step(30, &none);
	shot("over_start");
	// Blick Richtung Turm
	g.cam.yaw = PI; g.cam.pitch = 0.15f; step(20, &none); shot("over_tower");
	placeAt(10, 22, PI * 0.8f); step(30, &none); shot("over_forest");
	placeAt(50, 24, PI); step(30, &none); shot("over_gate");
	placeAt(32, 47, PI); step(30, &none); shot("over_ash");
	// Kampf: Angriff gegen Hohlwicht
	game_enter_map(MAP_FOREST, 0, SP_WARP); step(40, &none); shot("forest_entry");
	placeAt(23, 36, PI); step(20, &none);
	{ Input a = none; a.down = IN_B; a.held = IN_B; game_update(1 / 60.0f, &a); a.down = 0; step(8, &a); shot("forest_attack"); }
	placeAt(23, 18, PI); step(30, &none); shot("forest_hall");
	placeAt(23, 12, PI); g.act[g.bossIdx].aware = 0; step(90, &none); shot("forest_boss");
	game_enter_map(MAP_CRYPT, 0, SP_WARP); step(40, &none); shot("crypt_entry");
	placeAt(24, 33, PI); step(30, &none); shot("crypt_bridge");
	game_enter_map(MAP_ASH, 0, SP_WARP); step(40, &none); shot("ash_entry");
	placeAt(26, 29, PI); step(30, &none); shot("ash_hook");
	placeAt(25, 18, PI); step(90, &none); shot("ash_boss");
	game_enter_map(MAP_TOWER, 0, SP_WARP); step(40, &none); shot("tower_entry");
	placeAt(19, 14, PI); step(120, &none); shot("tower_boss");
	// Nahaufnahmen des Helden (vorn, seitlich) und von Umbra
	game_enter_map(MAP_OVER, 0, SP_START); g.bigT = 0;
	placeAt(31, 34, 0); step(5, &none);
	for (int k = 0; k < 3; k++) {
		float a = k * 2.1f;
		g.cam.target = v3add(g.pl.p, v3(0, 1.0f, 0));
		g.cam.eye = v3add(g.pl.p, v3(sinf(a) * 2.6f, 1.5f, cosf(a) * 2.6f));
		g.cam.fov = 50;
		char nm[32]; snprintf(nm, sizeof nm, "hero%d", k); shot(nm);
	}
	return 0;
}
