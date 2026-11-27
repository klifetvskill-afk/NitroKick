// Rendert Bilder fuer Banner und Vorschau
#include "../source/scene.h"
#include <stdio.h>
void soft_clear(unsigned rgb); void soft_save(const char* path);
int main(int argc, char** argv) {
	scene_init();
	MatchSetup s = { 0, 1, 1, 3, { 0, 0, 0, 1, 3, 0 } };
	Game g; game_init(&g, &s);
	scene_set_map(0);
	Car* a = &g.cars[0]; Car* b = &g.cars[1];
	a->pos = v2(-2.6f, 1.6f); a->ang = 0.35f; a->boostFx = 1; a->grounded = 0;
	b->pos = v2(4.8f, CAR_HH); b->style.body = 1; b->style.accent = 1;
	g.ball.pos = v2(0.9f, 3.2f);
	Camera cam = { 0 };
	cam.eye = v3(0.6f, 2.6f, 8.6f); cam.target = v3(0.6f, 2.1f, 0);
	soft_clear(g.map.sky);
	scene_draw_game(&g, &cam);
	soft_save(argc > 1 ? argv[1] : "banner.ppm");
	return 0;
}
