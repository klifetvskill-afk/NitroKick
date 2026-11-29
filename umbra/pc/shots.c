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

extern long g_softVerts, g_softDraws;
static void shot(const char* name) {
	char path[512];
	soft_clear(g_lv.th->fog);
	g_softVerts = g_softDraws = 0;
	render_world();
	printf("%-14s %7ld Vertices %4ld Zeichenaufrufe\n", name, g_softVerts, g_softDraws);
	snprintf(path, sizeof path, "%s/%s.ppm", out, name);
	soft_save(path);
}
static void killAllForShots(void) { for (int i = 0; i < g.nact; i++) if (g.act[i].type != A_NPC) g.act[i].alive = 0; }
static void step(int frames, Input* in) { for (int i = 0; i < frames; i++) game_update(1 / 60.0f, in); }
static void placeAt(int cx, int cz, float yaw) {
	g.pl.p = lvl_center(cx, cz); g.pl.p.y = lvl_ground(g.pl.p.x, g.pl.p.z); g.pl.yaw = yaw;
	g.cam.yaw = yaw; g.cam.eye = v3add(g.pl.p, v3(-sinf(yaw) * 5, 3, -cosf(yaw) * 5));
}

int main(int argc, char** argv) {
	if (argc > 1) out = argv[1];
	tex_generate(atlas);
	gfx_tex_init(atlas); { static unsigned ext[64 * 64]; tex_generate_extra(1, ext); gfx_tex_extra(1, ext); tex_generate_extra(2, ext); gfx_tex_extra(2, ext); }
	models_init();
	Input none; memset(&none, 0, sizeof(none));
	game_new();
	// Zwischensequenz: Erwachen
	for (int f = 0; f < 60 * 2; f++) game_update(1 / 60.0f, &none);
	shot("cut_sky");
	for (int f = 0; f < 60 * 2 + 30; f++) game_update(1 / 60.0f, &none);
	shot("cut_wake");
	while (g.cut) { game_update(1 / 60.0f, &none); if (g.ui == UI_DIALOG) game_dialog_next(); }
	step(60, &none);
	shot("over_start");
	// Lumi aus der Naehe
	g.cam.target = v3add(g.pl.p, v3(0, 1.4f, 0));
	g.cam.eye = v3add(g.pl.p, v3(-1.2f, 1.9f, -2.2f));
	g.cam.fov = 45;
	g.lumi.p = v3add(g.pl.p, v3(-0.5f, 1.85f, -0.3f));
	for (int k = 0; k < 10; k++) g.lumi.trail[k] = v3add(g.lumi.p, v3(0.06f * k, -0.03f * k, 0.05f * k));
	shot("lumi_close");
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
	// Animationsstreifen: Kombo, Wirbel, Rolle, Block, Bogen, Laufen (seitlich gesehen)
	{
		game_enter_map(MAP_OVER, 0, SP_START); g.bigT = 0;
		killAllForShots();
		struct { int st; float t; int combo; const char* nm; } fr[] = {
			{ PS_MOVE, 0, 0, "a_idle" }, { PS_ATK, 0.12f, 0, "a_c0w" }, { PS_ATK, 0.22f, 0, "a_c0s" }, { PS_ATK, 0.11f, 1, "a_c1w" },
			{ PS_ATK, 0.22f, 1, "a_c1s" }, { PS_ATK, 0.18f, 2, "a_c2w" }, { PS_ATK, 0.3f, 2, "a_c2s" }, { PS_SPIN, 0.2f, 0, "a_spin" },
			{ PS_ROLL, 0.2f, 0, "a_roll" }, { PS_BOW, 0.3f, 0, "a_bow" }, { PS_CHARGE, 0.5f, 0, "a_charge" }, { PS_DRINK, 0.6f, 0, "a_drink" },
		};
		for (unsigned k = 0; k < sizeof(fr) / sizeof(fr[0]); k++) {
			placeAt(31, 34, 0); g.pl.lock = -1;
			for (int f = 0; f < 30; f++) { g.pl.st = fr[k].st; g.pl.t = fr[k].t * f / 29.0f; g.pl.combo = fr[k].combo; g.pl.draw = 0.5f; g.pl.p = lvl_center(31, 34); g.pl.p.y = lvl_ground(g.pl.p.x, g.pl.p.z); g.time += 1 / 60.0f; soft_clear(0); render_world(); }
			g.cam.target = v3add(g.pl.p, v3(0, 1.0f, 0));
			g.cam.eye = v3add(g.pl.p, v3(3.0f, 1.4f, 1.2f));
			g.cam.fov = 50;
			shot(fr[k].nm);
		}
	}
	// Weggesteckt / gezogen / Parade-Taumeln / Gras
	{
		game_enter_map(MAP_OVER, 0, SP_START); g.bigT = 0;
		killAllForShots();
		placeAt(31, 34, 0); g.pl.lock = -1; g.pl.st = PS_MOVE; g.pl.drawn = 0;
		for (int f = 0; f < 30; f++) { g.time += 1 / 60.0f; soft_clear(0); render_world(); }
		g.cam.target = v3add(g.pl.p, v3(0, 0.95f, 0)); g.cam.eye = v3add(g.pl.p, v3(1.6f, 1.3f, 1.6f)); g.cam.fov = 48;
		shot("stow0");
		g.cam.eye = v3add(g.pl.p, v3(-1.8f, 1.3f, -1.2f)); shot("stow1");
		g.pl.drawn = 1;
		for (int f = 0; f < 30; f++) { g.time += 1 / 60.0f; soft_clear(0); render_world(); }
		g.cam.eye = v3add(g.pl.p, v3(2.2f, 1.3f, 0.6f)); shot("drawn0");
		// Hohlwicht taumelt nach einer Parade
		Actor* a = actor_spawn(A_HUSK, v3add(g.pl.p, v3(0, 0, 2.0f)));
		a->yaw = PI; a->aware = 1; a->st = ES_PARRIED; a->t = 0;
		for (int f = 0; f < 24; f++) { g.time += 1 / 60.0f; a->t += 1 / 60.0f; soft_clear(0); render_world(); }
		g.cam.target = v3add(g.pl.p, v3(0, 1.0f, 1.0f)); g.cam.eye = v3add(g.pl.p, v3(3.0f, 1.6f, 1.0f));
		shot("parried");
		a->alive = 0;
		// Gras aus der Naehe
		g.cam.target = v3add(g.pl.p, v3(0, 0.3f, 3.0f)); g.cam.eye = v3add(g.pl.p, v3(0.5f, 1.2f, -0.5f)); g.cam.fov = 58;
		shot("grass");
	}
	// Ausruestung: alle Schwerter und Schilde
	{
		game_enter_map(MAP_OVER, 0, SP_START); g.bigT = 0;
		killAllForShots();
		for (int k = 0; k < 4; k++) {
			g.sv.curSword = k; g.sv.curShield = k; g.sv.swords = g.sv.shields = 15;
			placeAt(31, 34, 0); g.pl.lock = -1; g.pl.st = PS_MOVE;
			for (int f = 0; f < 20; f++) { g.time += 1 / 60.0f; soft_clear(0); render_world(); }
			g.cam.target = v3add(g.pl.p, v3(0, 0.95f, 0));
			g.cam.eye = v3add(g.pl.p, v3(0.9f, 1.3f, 2.2f));
			g.cam.fov = 48;
			char nm[32]; snprintf(nm, sizeof nm, "gear%d", k); shot(nm);
		}
		g.sv.curSword = g.sv.curShield = 0;
	}
	// Bosse und Gegner
	{
		int maps[4] = { MAP_FOREST, MAP_CRYPT, MAP_ASH, MAP_TOWER };
		for (int k = 0; k < 4; k++) {
			game_enter_map(maps[k], 0, SP_WARP); g.bigT = 0;
			Actor* b = &g.act[g.bossIdx];
			g.pl.p = v3add(b->p, v3(0, 0, 7)); g.pl.yaw = PI; g.cam.yaw = PI; g.cam.pitch = 0.25f;
			b->aware = 1; b->st = ES_CHASE; b->cool = 5;
			for (int f = 0; f < 50; f++) { g.pl.hp = 999; step(1, &none); }
			g.msgT = 0;
			char nm[32]; snprintf(nm, sizeof nm, "boss%d", k); shot(nm);
		}
		game_enter_map(MAP_TOWER, 0, SP_WARP); g.bigT = 0;
		int types[5] = { A_HUSK, A_HOUND, A_ARCHER, A_KNIGHT, A_WISP };
		g.nact = 0; memset(g.act, 0, sizeof(g.act)); for (int i = 0; i < MAX_ACT; i++) g.act[i].spawn = -1;
		placeAt(19, 40, PI);
		for (int k = 0; k < 5; k++) { Actor* a = actor_spawn(types[k], v3add(g.pl.p, v3(-4 + k * 2, 0, -5))); a->yaw = 0; }
		g.cam.target = v3add(g.pl.p, v3(0, 1.0f, -5)); g.cam.eye = v3add(g.pl.p, v3(0, 2.2f, 1.0f));
		shot("enemies");
	}
	return 0;
}
