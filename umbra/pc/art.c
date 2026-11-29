// Rendert Rohbilder fuer Icon, Banner und Screenshot-Collage
#include "../source/game.h"
#include "../source/render.h"
#include "../source/tex.h"
#include "../source/gfx.h"
#include <stdio.h>
#include <string.h>
void soft_clear(unsigned rgb); void soft_save(const char* path);
static const char* out = ".";
static void shot(const char* name) { char path[512]; soft_clear(g_lv.th->fog); render_world(); snprintf(path, sizeof path, "%s/%s.ppm", out, name); soft_save(path); }
static Input none;
static void step(int n) { for (int i = 0; i < n; i++) game_update(1 / 60.0f, &none); }
int main(int argc, char** argv) {
	if (argc > 1) out = argv[1];
	static unsigned atlas[TEX_SIZE * TEX_SIZE];
	tex_generate(atlas); gfx_tex_init(atlas); { static unsigned ext[64 * 64]; tex_generate_extra(1, ext); gfx_tex_extra(1, ext); tex_generate_extra(2, ext); gfx_tex_extra(2, ext); } models_init();
	memset(&none, 0, sizeof(none));
	game_new(); g.bigT = 0; g.cut = 0; g.ui = UI_NONE; g.pl.st = PS_MOVE;
	// Banner: Held vor dem Turmplateau, Finsternis am Himmel
	g.pl.p = lvl_center(31, 22); g.pl.p.y = lvl_ground(g.pl.p.x, g.pl.p.z); g.pl.yaw = PI + 0.5f;
	step(3);
	g.cam.target = v3add(g.pl.p, v3(0, 3.2f, -6));
	g.cam.eye = v3add(g.pl.p, v3(1.6f, 1.6f, 3.2f));
	g.cam.fov = 62; g.cam.shake = 0;
	g.lumi.p = v3add(g.pl.p, v3(-0.6f, 2.0f, -0.4f));
	for (int k = 0; k < 10; k++) g.lumi.trail[k] = v3add(g.lumi.p, v3(0.08f * k, -0.04f * k, 0.06f * k));
	for (int f = 0; f < 20; f++) { Pose ps; (void)ps; g.time += 1 / 60.0f; soft_clear(0); render_world(); }
	shot("banner");
	// Icon: Held von vorn, nah
	g.pl.p = lvl_center(31, 33); g.pl.p.y = lvl_ground(g.pl.p.x, g.pl.p.z); g.pl.yaw = 0.35f; g.pl.st = PS_MOVE;
	step(2);
	g.cam.target = v3add(g.pl.p, v3(0, 1.35f, 0));
	g.cam.eye = v3add(g.pl.p, v3(0.5f, 1.55f, 1.6f));
	g.cam.fov = 40;
	g.lumi.p = v3add(g.pl.p, v3(-0.35f, 1.85f, 0.35f));
	for (int k = 0; k < 10; k++) g.lumi.trail[k] = v3add(g.lumi.p, v3(-0.05f * k, -0.03f * k, -0.04f * k));
	for (int f = 0; f < 20; f++) { g.time += 1 / 60.0f; soft_clear(0); render_world(); }
	shot("icon");
	return 0;
}
