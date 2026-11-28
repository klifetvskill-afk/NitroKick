// Bot-Test: laeuft viele Runden und misst, wie weit ein einfacher Bot kommt
#include "../source/run.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

// Gefahr in einer Spur innerhalb [a,b] vor dem Laeufer: 0 frei, 1 tief, 2 hoch, 3 blockiert
static int danger(const Run* r, int lane, float a, float b, float y) {
	int d = 0;
	for (int i = 0; i < MAX_OBS; i++) {
		const Obstacle* o = &r->obs[i];
		if (!o->active || o->lane != lane) continue;
		float rel = o->s - r->p.s;
		float relEnd = rel + o->len;
		if (relEnd < a || rel > b) continue;
		int t = 0;
		if (o->type == OB_LOW) t = 1;
		else if (o->type == OB_HIGH) t = 2;
		else if (o->type == OB_RAMP) t = 0;
		else if (o->type == OB_WAGON) t = (y > WAGON_H - 0.4f) ? 0 : 3;
		else t = 3;
		if (o->type == OB_WAGON && rel < 0 && y > WAGON_H - 0.4f) t = 0;
		if (o->type == OB_WAGON && o->speed == 0 && y < 0.5f && rel > 0) { // Rampe direkt davor?
			for (int j = 0; j < MAX_OBS; j++) { const Obstacle* q = &r->obs[j];
				if (q->active && q->type == OB_RAMP && q->lane == lane && fabsf(q->s + q->len - o->s) < 0.1f && q->s - r->p.s > -0.5f) t = 0; }
		}
		if (o->type == OB_WAGON && o->speed > 0) { float rr = rel - o->speed * 1.0f; if (rr < b * 1.5f) t = 3; }
		if (t > d) d = t;
	}
	return d;
}
static int rampAhead(const Run* r, int lane, float b) {
	for (int i = 0; i < MAX_OBS; i++) { const Obstacle* o = &r->obs[i];
		if (o->active && o->lane == lane && o->type == OB_RAMP && o->s - r->p.s > 0 && o->s - r->p.s < b) return 1; }
	return 0;
}

int main(void) {
	float total = 0, best = 0; int coins = 0;
	int N = 40;
	for (int run = 0; run < N; run++) {
		RunSetup st = { { 2, 2, 2, 2 }, 0 };
		Run r; run_init(&r, &st, 1234 + run * 77);
		run_start(&r);
		int frames = 0, cool = 0;
		while (r.state == RS_RUN && frames < 60 * 600) {
			float v = r.p.speed;
			float look = v * 0.55f + 4;
			int cur = r.p.lane;
			int dir = 0, jump = 0, slide = 0;
			if (cool > 0) cool--;
			int dc = danger(&r, cur, 0, look, r.p.y);
			if (dc == 3 && rampAhead(&r, cur, look) && danger(&r, cur, 0, 2.0f, r.p.y) < 3) dc = 0;
			if (dc == 3 && cool == 0) {
				int bestL = cur, bestD = 9;
				for (int dl = -1; dl <= 1; dl += 2) {
					int l = cur + dl; if (l < -1 || l > 1) continue;
					int d = danger(&r, l, -1.5f, look, 0);
					if (rampAhead(&r, l, look)) d = 0;
					if (d < bestD) { bestD = d; bestL = l; }
				}
				if (bestL == cur && cur != 0) { // zwei Spuren weit
					int l = -cur; if (danger(&r, 0, -1.5f, look, 0) < 3 && danger(&r, l, -1.5f, look, 0) < 3) bestL = 0;
				}
				if (bestL != cur) { dir = bestL > cur ? 1 : -1; cool = 8; }
			}
			int near = danger(&r, cur, 0.0f, v * 0.16f + 1.2f, r.p.y);
			if (near == 1 && r.p.grounded) jump = 1;
			if (near == 2 && r.p.grounded && r.p.slide <= 0.05f) slide = 1;
			run_input(&r, dir, jump, slide);
			unsigned ev0 = 0; (void)ev0;
			run_update(&r, 1 / 60.0f);
			if (getenv("DBG") && run == atoi(getenv("DBG")) && (r.events & (EV_STUMBLE|EV_CRASH|EV_LANE))) {
				printf("  t=%.2f s=%.1f x=%.2f y=%.2f lane=%d prev=%d ev=%x dir=%d\n", r.t, r.p.s, r.p.x, r.p.y, r.p.lane, r.p.prevLane, r.events, dir);
				for (int i = 0; i < MAX_OBS; i++) { Obstacle* o = &r.obs[i]; if (o->active && o->s - r.p.s < 30 && o->s + o->len > r.p.s - 2) printf("     ob typ=%d lane=%d rel=%.1f len=%.1f v=%.1f\n", o->type, o->lane, o->s - r.p.s, o->len, o->speed); }
			}
			frames++;
		}
		total += r.p.s; if (r.p.s > best) best = r.p.s; coins += r.coins;
		printf("Runde %2d: %6.0f m  %4d Muenzen  Ende=%d typ=%d  t=%.0fs  speed=%.1f\n", run, r.p.s, r.coins, r.state, r.crashType, r.t, r.p.speed);
	}
	printf("Schnitt %.0f m, bester %.0f m, Muenzen/Runde %d\n", total / N, best, coins / N);
	return 0;
}
