// Test-Screenshots mit dem Software-Renderer
#include "../source/world.h"
#include "../source/gfx.h"
#include <stdio.h>
void soft_clear(unsigned rgb); void soft_save(const char* path);
int main(int argc, char** argv) {
	const char* out = argc > 1 ? argv[1] : ".";
	char path[512];
	world_init();
	const float dists[5] = { 60, 400, 1100, 2000, 2900 };
	for (int i = 0; i < 5; i++) {
		RunSetup st = { { 0 }, i % NUM_CHARS };
		Run r; run_init(&r, &st, 99 + i);
		run_start(&r);
		Cam c; world_cam_reset(&c, &r);
		// schnell vorspulen: Laeufer unverwundbar
		while (r.p.s < dists[i]) { r.p.invuln = 1; run_update(&r, 1 / 60.0f); world_cam_update(&c, &r, 1 / 60.0f); if (r.state != RS_RUN) run_revive(&r); }
		r.p.invuln = 0;
		if (i == 1) { run_input(&r, 0, 1, 0); for (int f = 0; f < 12; f++) run_update(&r, 1 / 60.0f); }
		if (i == 2) { r.puTime[PU_JET] = 3; r.puMax[PU_JET] = 6; for (int f = 0; f < 60; f++) run_update(&r, 1 / 60.0f); }
		if (i == 3) { run_input(&r, 0, 0, 1); for (int f = 0; f < 10; f++) run_update(&r, 1 / 60.0f); r.shield = 1; }
		world_cam_update(&c, &r, 0.5f);
		soft_clear(world_sky_color(&r));
		world_draw(&r, &c);
		snprintf(path, sizeof path, "%s/run%d.ppm", out, i);
		soft_save(path);
	}
	{
		RunSetup st = { { 0 }, 0 };
		Run r; run_init(&r, &st, 5);
		r.p.s = 0;
		soft_clear(world_sky_color(&r));
		world_draw_menu(&r, 0, 2.0f);
		snprintf(path, sizeof path, "%s/menu.ppm", out); soft_save(path);
	}
	for (int c = 0; c < NUM_CHARS; c++) {
		soft_clear(0x101830);
		world_draw_showcase(c, 2.4f + c * 0.3f, 0);
		snprintf(path, sizeof path, "%s/char%d.ppm", out, c); soft_save(path);
	}
	return 0;
}
