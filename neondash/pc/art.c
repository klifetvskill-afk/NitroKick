// Rendert Banner- und Icon-Rohbilder fuer das HOME-Menue
#include "../source/world.h"
#include "../source/gfx.h"
#include <stdio.h>
#include <math.h>
void soft_clear(unsigned rgb); void soft_save(const char* path);
int main(int argc, char** argv) {
	const char* out = argc > 1 ? argv[1] : ".";
	char path[512];
	world_init();
	RunSetup st = { { 0 }, 0 };
	Run r; run_init(&r, &st, 1234);
	run_start(&r);
	Cam c; world_cam_reset(&c, &r);
	while (r.p.s < 1930) { r.p.invuln = 1; run_update(&r, 1 / 60.0f); world_cam_update(&c, &r, 1 / 60.0f); if (r.state != RS_RUN) run_revive(&r); }
	r.p.invuln = 0;
	for (int i = 0; i < MAX_OBS; i++) if (r.obs[i].s < r.p.s + 22) r.obs[i].active = 0;
	for (int i = 0; i < MAX_PICK; i++) r.picks[i].active = 0;
	for (int k = 0; k < 9; k++) { Pickup* q = &r.picks[k]; q->active = 1; q->kind = PU_COIN; q->s = r.p.s + 2 + k * 2; q->x = 0; q->y = 1.2f + 1.3f * sinf(k * 0.45f); }
	r.puTime[PU_X2] = 1;
	for (int f = 0; f < 10; f++) run_update(&r, 1 / 60.0f);
	world_cam_update(&c, &r, 0.4f);
	{ Run m; run_init(&m, &st, 77); m.p.s = 1850;
	  for (int i = 0; i < MAX_OBS; i++) m.obs[i].active = 0;
	  soft_clear(world_sky_color(&m)); world_draw_menu(&m, 0, 1.2f); }
	snprintf(path, sizeof path, "%s/banner.ppm", out); soft_save(path);
	soft_clear(0xFF00FF);
	world_draw_showcase(0, 0.35f, 0);
	snprintf(path, sizeof path, "%s/icon.ppm", out); soft_save(path);
	return 0;
}
