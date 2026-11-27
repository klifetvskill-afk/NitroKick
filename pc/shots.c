// Erzeugt Test-Screenshots aller Arenen und der Garage
#include "../source/scene.h"
#include "../source/gfx.h"
#include <stdio.h>
void soft_clear(unsigned rgb); void soft_save(const char* path);
int main(int argc, char** argv) {
	const char* out = argc > 1 ? argv[1] : ".";
	scene_init();
	char path[512];
	for (int map = 0; map < NUM_MAPS; map++) {
		MatchSetup s = { map, 3, 1, 3, { 1, 0, 3, 1, 2, 1 } };
		Game g; game_init(&g, &s);
		g.cars[0].human = 1;
		scene_set_map(map);
		Camera cam = { 0 };
		scene_camera_reset(&cam, &g);
		int steps = map == 0 ? 60 * 3 + 50 : 60 * 3 + 100 + map * 37;
		for (int f = 0; f < steps; f++) { game_update(&g, 1 / 60.0f); scene_camera_update(&cam, &g, 1 / 60.0f); }
		soft_clear(g.map.sky);
		scene_draw_game(&g, &cam);
		snprintf(path, sizeof path, "%s/map%d.ppm", out, map);
		soft_save(path);
	}
	for (int b = 0; b < NUM_BODIES; b++) {
		CarStyle st = { b, b, (b * 3 + 2) % NUM_ACCENTS, b, (b + 1) % NUM_TOPPERS, b };
		soft_clear(0);
		scene_draw_garage(&st, b & 1, 2.2f);
		snprintf(path, sizeof path, "%s/car%d.ppm", out, b);
		soft_save(path);
	}
	return 0;
}
