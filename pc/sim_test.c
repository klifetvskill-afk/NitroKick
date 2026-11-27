// Headless-Test: Bots gegen Bots, prueft Stabilitaet und Torfluss
#include "../source/game.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
int main(int argc, char** argv) {
	int totalGoals = 0, bad = 0;
	for (int map = 0; map < NUM_MAPS; map++)
	for (int ts = 1; ts <= 3; ts++) {
		MatchSetup s = { map, ts, 2, 3, { 0 } };
		Game g; game_init(&g, &s);
		g.cars[0].human = 0;
		int frames = 0, onWall = 0, airborne = 0, stuck = 0;
		float maxBallH = 0;
		while (g.state != ST_END && frames < 60 * 60 * 8) {
			game_update(&g, 1.0f / 60);
			frames++;
			for (int i = 0; i < g.ncars; i++) {
				Car* c = &g.cars[i];
				if (isnan(c->pos.x) || isnan(c->pos.y)) { printf("NaN car\n"); bad++; goto next; }
				float W = g.map.W;
				if (c->pos.y < -0.3f || c->pos.y > g.map.H + 0.5f || fabsf(c->pos.x) > W + g.map.GD + 0.5f) { bad++; if (bad < 5) printf("car out map%d (%f,%f)\n", map, c->pos.x, c->pos.y); }
				if (c->grounded && c->groundN.y < 0.5f) onWall++;
				if (!c->grounded) airborne++;
			}
			if (isnan(g.ball.pos.x)) { printf("NaN ball\n"); bad++; goto next; }
			if (!g.ball.hidden && (g.ball.pos.y < BALL_R - 0.3f || g.ball.pos.y > g.map.H - BALL_R + 0.3f)) { bad++; if (bad < 5) printf("ball out (%f,%f)\n", g.ball.pos.x, g.ball.pos.y); }
			if (g.ball.pos.y > maxBallH) maxBallH = g.ball.pos.y;
		}
		next:
		totalGoals += g.score[0] + g.score[1];
		printf("map %-13s %dv%d: %d:%d ot=%d frames=%d wall%%=%.1f air%%=%.1f maxBallH=%.1f\n", g.map.name, ts, ts, g.score[0], g.score[1], g.overtime, frames,
		       100.0 * onWall / (frames * g.ncars), 100.0 * airborne / (frames * g.ncars), maxBallH);
	}
	printf("goals=%d bad=%d\n", totalGoals, bad);
	return bad != 0;
}
