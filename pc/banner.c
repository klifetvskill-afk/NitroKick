// Rendert das HOME-Menue-Banner: Auto fliegt mit Boost, Ball schlaegt im Tor ein
#include "../source/scene.h"
#include <stdio.h>
void soft_clear(unsigned rgb); void soft_save(const char* path);
int main(int argc, char** argv) {
	scene_init();
	MatchSetup s = { 0, 1, 1, 3, { 4, 0, 0, 3, 3, 1 }, 0 };
	Game g; game_init(&g, &s);
	scene_set_map(0);
	Car* a = &g.cars[0]; Car* b = &g.cars[1];
	a->pos = v2(24.2f, 6.2f); a->ang = 0.32f; a->face = 1; a->boostFx = 1; a->grounded = 0;
	b->pos = v2(18.0f, CAR_HH); b->style.body = 1; b->ang = 0; b->face = 1; b->boostFx = 0;
	g.ball.pos = v2(29.0f, 7.6f); g.ball.rot = 0.6f;
	unsigned rng = 99;
	const unsigned cols[4] = { 0x3C8CFF, 0xFFFFFF, 0x29E6FF, 0xFFD23F };
	for (int i = 0; i < 90; i++) {
		Particle* p = &g.parts[i];
		float ang = game_randf(&rng) * 2 * PI, r = 0.5f + game_randf(&rng) * 4.5f;
		p->active = 1;
		p->pos = v3(30.5f + cosf(ang) * r * 0.5f, 7.6f + sinf(ang) * r, (game_randf(&rng) - 0.5f) * 6);
		p->life = p->maxLife = 1; p->size = 0.2f + game_randf(&rng) * 0.35f; p->color = cols[i & 3];
	}
	for (int i = 0; i < 26; i++) { // Boost-Spur
		Particle* p = &g.parts[100 + i];
		float t = i / 26.0f;
		p->active = 1;
		p->pos = v3(22.9f - t * 7.5f + game_randf(&rng) * 0.4f, 5.75f - t * 2.6f + (game_randf(&rng) - 0.5f) * 0.5f, (game_randf(&rng) - 0.5f) * 0.6f);
		p->life = p->maxLife = 1; p->size = 0.42f * (1 - t * 0.7f); p->color = g_trailColors[1];
	}
	Camera cam = { 0 };
	cam.eye = v3(23.0f, 7.6f, 14.5f); cam.target = v3(26.2f, 6.9f, 0);
	soft_clear(g.map.sky);
	scene_draw_game(&g, &cam);
	soft_save(argc > 1 ? argv[1] : "banner.ppm");
	return 0;
}
