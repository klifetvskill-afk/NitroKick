// NeonDash Spiellogik: Laeufer, Hindernisse, Muenzen, Power-ups, Streckengenerator
#include "run.h"
#include <string.h>

const Zone g_zones[NUM_ZONES] = {
	//  Name           Himmel    oben      Nebel     Boden     Schiene   Mauer     Haus A    Haus B    Fenster   Licht    Nacht
	{ "Abendstadt",   0xF29A5C, 0x6A4C9C, 0xE8A070, 0x5A4E4A, 0xC8C0B8, 0x8C5A48, 0x7A5C6E, 0x9C6E58, 0xFFD27A, 0xFFE0B0, 0.3f },
	{ "Hafenviertel", 0x8FD0FF, 0x3C7CD8, 0xA8D8F4, 0x6B6E70, 0xD8DCE0, 0x4E7C8C, 0x5C8CA8, 0xC8B48C, 0xE8F6FF, 0xFFFFFF, 0.0f },
	{ "Neon-City",    0x2A1648, 0x0A0820, 0x301A50, 0x24222E, 0x9AA0C0, 0x3A2E5A, 0x2C2A44, 0x3A2450, 0xFF4FD8, 0x29E6FF, 1.0f },
	{ "Gruenpark",    0xB8E8A0, 0x4CA8D8, 0xC0E4B0, 0x5C6A4C, 0xD0D0C0, 0x5E8A4A, 0x8AA86C, 0xD8C49C, 0xFFF2C0, 0xFFFFFF, 0.0f },
};

#define ZONE_LEN 900.0f
#define ZONE_BLEND 90.0f

float run_randf(unsigned* s) { *s = *s * 1664525u + 1013904223u; return ((*s >> 8) & 0xFFFFFF) / 16777216.0f; }
static int randi(Run* r, int n) { int v = (int)(run_randf(&r->rng) * n); return v >= n ? n - 1 : v; }

float run_powerDuration(const RunSetup* s, int kind) {
	int lvl = 0;
	switch (kind) {
	case PU_MAGNET: lvl = s->upgrade[0]; return 10 + lvl * 2.5f;
	case PU_JET: lvl = s->upgrade[1]; return 6 + lvl * 1.5f;
	case PU_SPRING: lvl = s->upgrade[2]; return 10 + lvl * 2.5f;
	case PU_X2: lvl = s->upgrade[3]; return 12 + lvl * 3.0f;
	}
	return 0;
}

float run_zoneBlend(const Run* r, int* za, int* zb) {
	float s = r->p.s;
	int z = (int)(s / ZONE_LEN);
	float in = s - z * ZONE_LEN;
	*za = z % NUM_ZONES;
	*zb = (z + 1) % NUM_ZONES;
	return in > ZONE_LEN - ZONE_BLEND ? (in - (ZONE_LEN - ZONE_BLEND)) / ZONE_BLEND : 0;
}

// ---------------------------------------------------------------- Partikel
static void spawnPart(Run* r, V3 pos, V3 vel, float life, float size, unsigned color) {
	for (int i = 0; i < MAX_PARTS; i++) {
		Particle* p = &r->parts[i];
		if (p->active) continue;
		p->active = 1; p->pos = pos; p->vel = vel; p->life = p->maxLife = life; p->size = size; p->color = color;
		return;
	}
}
static void burst(Run* r, V3 pos, int n, float spd, unsigned color, float size) {
	for (int i = 0; i < n; i++) {
		V3 v = v3((run_randf(&r->rng) - 0.5f) * 2, run_randf(&r->rng) * 1.2f, (run_randf(&r->rng) - 0.5f) * 2);
		spawnPart(r, pos, v3scale(v, spd), 0.4f + run_randf(&r->rng) * 0.4f, size, color);
	}
}

// ---------------------------------------------------------------- Strecke
static Obstacle* addObs(Run* r, int type, int lane, float s, float len, float speed) {
	for (int i = 0; i < MAX_OBS; i++) {
		Obstacle* o = &r->obs[i];
		if (o->active) continue;
		memset(o, 0, sizeof(*o));
		o->active = 1; o->type = type; o->lane = lane; o->s = s; o->len = len; o->speed = speed;
		o->color = randi(r, 4);
		float e = s + len;
		if (e > r->laneEnd[lane + 1]) r->laneEnd[lane + 1] = e;
		return o;
	}
	return NULL;
}

static void addPick(Run* r, int kind, float s, float x, float y) {
	for (int i = 0; i < MAX_PICK; i++) {
		Pickup* p = &r->picks[i];
		if (p->active) continue;
		memset(p, 0, sizeof(*p));
		p->active = 1; p->kind = kind; p->s = s; p->x = x; p->y = y;
		return;
	}
}

static float obsHeight(const Obstacle* o, float s) {
	if (o->type == OB_WAGON) return WAGON_H;
	if (o->type == OB_RAMP) return WAGON_H * clampf((s - o->s) / o->len, 0, 1);
	return 0;
}

// Bodenhoehe unter dem Laeufer (Boden, Wagendach, Rampe)
float run_floor_at(const Run* r, float s, float x, float y) {
	float best = 0;
	for (int i = 0; i < MAX_OBS; i++) {
		const Obstacle* o = &r->obs[i];
		if (!o->active || (o->type != OB_WAGON && o->type != OB_RAMP)) continue;
		if (fabsf(x - lane_x(o->lane)) > WAGON_W * 0.5f + 0.25f) continue;
		if (s < o->s - 0.1f || s > o->s + o->len + 0.1f) continue;
		float h = obsHeight(o, s);
		if (h <= y + 0.45f && h > best) best = h;
	}
	return best;
}

// Statische Hoehe fuer Muenzen in einer Spur
static float coinHeight(const Run* r, int lane, float s) {
	float y = 0.9f;
	for (int i = 0; i < MAX_OBS; i++) {
		const Obstacle* o = &r->obs[i];
		if (!o->active || o->lane != lane || o->speed > 0) continue;
		if (o->type == OB_LOW) {
			float d = fabsf(s - (o->s + o->len * 0.5f));
			if (d < 3.5f) { float a = 0.9f + 1.4f * cosf(d / 3.5f * PI * 0.5f); if (a > y) y = a; }
		} else if (o->type == OB_HIGH) {
			if (fabsf(s - o->s) < 1.6f) y = 0.45f;
		} else if (o->type == OB_WAGON || o->type == OB_RAMP) {
			if (s >= o->s - 0.2f && s <= o->s + o->len + 0.2f) { float h = obsHeight(o, s) + 0.9f; if (h > y) y = h; }
		}
	}
	return y;
}

static void genBlock(Run* r) {
	float s0 = r->genS;
	float spd = r->p.speed;
	float diff = clampf(r->p.s / 2500.0f, 0, 1);
	float B = clampf(spd * 1.25f, 17, 30);

	// Jetpack: nur Muenzen in der Luft
	if (r->puTime[PU_JET] > 0 && s0 < r->p.s + spd * r->puTime[PU_JET] + 20) {
		int lane = randi(r, 3) - 1;
		for (float s = s0; s < s0 + B; s += 2.2f) {
			addPick(r, PU_COIN, s, lane_x(lane), JET_Y + 0.5f);
			if (run_randf(&r->rng) < 0.12f) lane = (int)clampf(lane + (run_randf(&r->rng) < 0.5f ? -1 : 1), -1, 1);
		}
		r->genS += B;
		return;
	}

	// Sicherer Pfad: alte und neue sichere Spur bleiben in diesem Block am Boden laufbar
	int prevSafe = r->safeLane + 1, safe = prevSafe;
	{
		int cand[4], nc = 0;
		for (int d = -1; d <= 1; d++) {
			int l = prevSafe + d;
			if (l < 0 || l > 2 || r->laneEnd[l] > s0 - 1) continue;
			cand[nc++] = l;
			if (d == 0) cand[nc++] = l; // Spur halten etwas wahrscheinlicher
		}
		if (nc) safe = cand[randi(r, nc)];
	}
	int kind[3];
	for (int l = 0; l < 3; l++) {
		if (r->laneEnd[l] > s0 - 1) { kind[l] = -1; continue; } // noch belegt
		float u = run_randf(&r->rng);
		float pEmpty = 0.42f - 0.2f * diff;
		if (u < pEmpty) kind[l] = 0;
		else if (u < pEmpty + 0.14f) kind[l] = 1;             // tief
		else if (u < pEmpty + 0.26f) kind[l] = 2;             // hoch
		else if (u < pEmpty + 0.34f) kind[l] = 3;             // Wand
		else if (u < pEmpty + 0.48f) kind[l] = 4;             // Wagen
		else if (u < pEmpty + 0.60f) kind[l] = 5;             // Rampe + Wagen
		else kind[l] = diff > 0.08f ? 6 : 4;                  // fahrender Wagen
		if (l == safe || l == prevSafe) { if (kind[l] > 2) kind[l] = run_randf(&r->rng) < 0.5f ? 0 : 1 + randi(r, 2); continue; }
		if (kind[l] == 6) {
			float D = (s0 - r->p.s) * 9.0f / (spd + 9.0f) + 25;
			if (r->laneEnd[l] > s0 - D || r->laneSafeS[l] > s0 - D) kind[l] = 4;
		}
	}
	r->safeLane = safe - 1;
	r->laneSafeS[safe] = s0 + B; r->laneSafeS[prevSafe] = s0 + B;

	float off = 2 + run_randf(&r->rng) * 3;
	for (int l = 0; l < 3; l++) {
		int lane = l - 1;
		float s = s0 + off;
		switch (kind[l]) {
		case 1: addObs(r, OB_LOW, lane, s, 0.5f, 0); break;
		case 2: addObs(r, OB_HIGH, lane, s, 0.5f, 0); break;
		case 3: addObs(r, OB_WALL, lane, s, 0.7f, 0); break;
		case 4: {
			addObs(r, OB_WAGON, lane, s, WAGON_LEN, 0);
			if (diff > 0.3f && run_randf(&r->rng) < 0.4f) addObs(r, OB_WAGON, lane, s + WAGON_LEN + 0.8f, WAGON_LEN, 0);
		} break;
		case 5: {
			addObs(r, OB_RAMP, lane, s, RAMP_LEN, 0);
			addObs(r, OB_WAGON, lane, s + RAMP_LEN, WAGON_LEN, 0);
			if (run_randf(&r->rng) < 0.5f) addObs(r, OB_WAGON, lane, s + RAMP_LEN + WAGON_LEN + 0.8f, WAGON_LEN, 0);
		} break;
		case 6: {
			Obstacle* o = addObs(r, OB_WAGON, lane, s + 30, WAGON_LEN, 7.0f + run_randf(&r->rng) * 3.5f);
			if (o) r->laneEnd[l] = 1e9f; // Spur bleibt fuer die Fahrt reserviert
		} break;
		}
	}

	// Muenzen: eine Spur pro Block
	int cl = -1, prefer = -1;
	for (int l = 0; l < 3; l++) if (kind[l] == 5 || kind[l] == 4) prefer = l;
	if (prefer >= 0 && run_randf(&r->rng) < 0.55f) cl = prefer;
	else {
		int cand[3], nc = 0;
		for (int l = 0; l < 3; l++) if (kind[l] >= 0 && kind[l] <= 2) cand[nc++] = l;
		if (nc) cl = cand[randi(r, nc)];
	}
	int placedPower = 0;
	if (s0 > r->nextPower) {
		int cand[3], nc = 0;
		for (int l = 0; l < 3; l++) if (kind[l] == 0) cand[nc++] = l;
		if (nc) {
			int l = cand[randi(r, nc)];
			int pk = 1 + randi(r, PU_COUNT - 1);
			addPick(r, pk, s0 + B * 0.5f, lane_x(l - 1), 1.1f);
			r->nextPower = s0 + 320 + run_randf(&r->rng) * 300;
			placedPower = 1;
			if (cl == l) cl = -1;
		}
	}
	if (cl >= 0 && (run_randf(&r->rng) < 0.85f || placedPower)) {
		float a = s0 + 1, b = s0 + B - 1;
		if (kind[cl] == 4 || kind[cl] == 5) b = s0 + off + RAMP_LEN + WAGON_LEN;
		for (float s = a; s < b; s += 2.0f) addPick(r, PU_COIN, s, lane_x(cl - 1), coinHeight(r, cl - 1, s));
	}

	r->genS += B;
	for (int l = 0; l < 3; l++) if (r->laneEnd[l] > 1e8f) r->laneEnd[l] = r->genS + 40; // nach fahrendem Wagen etwas Abstand
}

// ---------------------------------------------------------------- Ablauf
void run_init(Run* r, const RunSetup* setup, unsigned seed) {
	memset(r, 0, sizeof(*r));
	if (setup) r->setup = *setup;
	r->rng = seed ? seed : 1;
	r->state = RS_READY;
	r->p.speed = 11;
	r->p.grounded = 1;
	r->genS = 40;
	r->nextPower = 160;
	r->multiplier = 1;
	r->lastZone = 0;
	for (int l = 0; l < 3; l++) r->laneEnd[l] = 0;
	while (r->genS < 200) genBlock(r);
}

void run_start(Run* r) { r->state = RS_RUN; r->stateT = 0; }

void run_input(Run* r, int dir, int jump, int slide) {
	if (r->state != RS_RUN) return;
	Runner* p = &r->p;
	if (dir) {
		int nl = p->lane + dir;
		if (nl >= -1 && nl <= 1) { p->prevLane = p->lane; p->lane = nl; r->events |= EV_LANE; }
		else { r->events |= EV_STUMBLE; p->lean = 0.4f * dir; } // gegen den Rand
	}
	int jet = r->puTime[PU_JET] > 0;
	if (jump && !jet && p->grounded) {
		p->vy = r->puTime[PU_SPRING] > 0 ? 16.5f : 10.5f;
		p->grounded = 0; p->slide = 0;
		r->events |= EV_JUMP;
	}
	if (slide && !jet) {
		if (p->grounded) { p->slide = 0.62f; r->events |= EV_SLIDE; }
		else { p->vy = -26; p->fastDrop = 1; }
	}
}

static void crash(Run* r, int type) {
	if (r->p.invuln > 0) return;
	if (r->shield) {
		r->shield = 0; r->puTime[PU_SHIELD] = 0;
		r->p.invuln = 1.6f;
		r->events |= EV_SHIELD;
		burst(r, v3(r->p.x, r->p.y + 1, r->p.s), 24, 6, 0x6CF0FF, 0.25f);
		return;
	}
	r->state = RS_CRASH; r->stateT = 0; r->crashType = type;
	r->events |= EV_CRASH;
	burst(r, v3(r->p.x, r->p.y + 0.9f, r->p.s + 0.5f), 30, 5, 0xD8D0C8, 0.3f);
}

static void stumble(Run* r) {
	Runner* p = &r->p;
	if (p->invuln > 0) return;
	if (p->stumble > 0) { crash(r, 1); return; }
	p->stumble = 4.5f;
	p->lane = p->prevLane;
	p->lean = 0.5f;
	r->events |= EV_STUMBLE;
	burst(r, v3(p->x, p->y + 0.6f, p->s), 8, 3, 0xD8D0C8, 0.2f);
}

void run_revive(Run* r) {
	for (int i = 0; i < MAX_OBS; i++) {
		Obstacle* o = &r->obs[i];
		if (o->active && o->s < r->p.s + 45 && o->s + o->len > r->p.s - 5) o->active = 0;
	}
	r->state = RS_RUN; r->stateT = 0;
	r->p.invuln = 2.5f; r->p.stumble = 0; r->p.y = 0; r->p.vy = 0; r->p.grounded = 1;
	r->revives++;
}

static void collide(Run* r, float prevX) {
	Runner* p = &r->p;
	if (p->invuln > 0 || r->puTime[PU_JET] > 0) return;
	float h = p->slide > 0 ? 0.85f : 1.75f;
	for (int i = 0; i < MAX_OBS; i++) {
		Obstacle* o = &r->obs[i];
		if (!o->active) continue;
		if (p->s + 0.35f < o->s || p->s - 0.35f > o->s + o->len) continue;
		float hw = (o->type == OB_WAGON || o->type == OB_RAMP) ? WAGON_W * 0.5f : 1.15f;
		float ox = lane_x(o->lane);
		if (fabsf(p->x - ox) > hw + 0.35f) continue;
		float b0 = 0, b1 = 0;
		switch (o->type) {
		case OB_LOW: b0 = 0; b1 = 1.0f; break;
		case OB_HIGH: b0 = 1.15f; b1 = 2.7f; break;
		case OB_WALL: b0 = 0; b1 = 3.3f; break;
		case OB_WAGON: b0 = 0; b1 = WAGON_H; break;
		case OB_RAMP: b0 = 0; b1 = obsHeight(o, p->s); break;
		}
		int solid = 0;
		if (o->type == OB_WAGON || o->type == OB_RAMP) solid = p->y < b1 - 0.5f;
		else solid = p->y < b1 - 0.05f && p->y + h > b0;
		if (!solid) continue;
		if (o->type == OB_RAMP && p->y >= b1 - 0.9f && fabsf(prevX - ox) < hw + 0.35f) continue; // Rampe hoch
		int side = fabsf(prevX - ox) > hw + 0.3f;
		if (side) stumble(r);
		else crash(r, o->type == OB_WAGON ? 2 : 0);
		return;
	}
}

void run_update(Run* r, float dt) {
	r->events = 0;
	r->t += dt;
	r->stateT += dt;
	Runner* p = &r->p;

	// Partikel
	for (int i = 0; i < MAX_PARTS; i++) {
		Particle* q = &r->parts[i];
		if (!q->active) continue;
		q->life -= dt;
		if (q->life <= 0) { q->active = 0; continue; }
		q->pos = v3add(q->pos, v3scale(q->vel, dt));
		q->vel.y -= 6 * dt;
	}
	for (int i = 0; i < MAX_PICK; i++) if (r->picks[i].active) r->picks[i].t += dt;

	if (r->state == RS_READY) { p->anim += dt * 2; return; }
	if (r->state == RS_CRASH) {
		if (r->stateT > 1.3f) r->state = RS_OVER;
		return;
	}
	if (r->state == RS_OVER) return;

	// Tempo steigt mit der Zeit
	float target = 11.0f + 14.0f * (1 - expf(-r->t / 160.0f));
	p->speed += (target - p->speed) * clampf(dt * 0.5f, 0, 1);
	float spd = p->speed * (r->puTime[PU_JET] > 0 ? 1.15f : 1.0f);
	float prevX = p->x;
	p->s += spd * dt;
	int base = 1 + (int)(p->s / 1200.0f); if (base > 6) base = 6;
	r->multiplier = base * (r->puTime[PU_X2] > 0 ? 2 : 1);
	r->score += spd * dt * r->multiplier;

	// Seitlich
	float tx = lane_x(p->lane);
	float dx = tx - p->x;
	float mv = dt * 22.0f;
	p->x += fabsf(dx) < mv ? dx : signf(dx) * mv;
	p->tilt += (clampf(dx * 0.25f, -0.4f, 0.4f) - p->tilt) * clampf(dt * 12, 0, 1);
	p->lean *= expf(-dt * 5);

	// Timer
	if (p->slide > 0) p->slide -= dt;
	if (p->stumble > 0) p->stumble -= dt;
	if (p->invuln > 0) p->invuln -= dt;
	for (int k = 1; k < PU_COUNT; k++) if (r->puTime[k] > 0 && k != PU_SHIELD) {
		r->puTime[k] -= dt;
		if (k == PU_JET && r->puTime[k] <= 0) { p->vy = 0; p->grounded = 0; p->invuln = 1.2f; }
	}

	// Vertikal
	if (r->puTime[PU_JET] > 0) {
		p->y += (JET_Y - p->y) * clampf(dt * 3, 0, 1);
		p->vy = 0; p->grounded = 0; p->slide = 0;
		if (randi(r, 2) == 0) spawnPart(r, v3(p->x, p->y + 0.6f, p->s - 0.45f), v3((run_randf(&r->rng) - 0.5f), -4, -2), 0.35f, 0.22f, 0xFFB01E);
	} else {
		float grav = p->vy > 0 ? 30.0f : 38.0f;
		if (p->fastDrop) grav = 60;
		p->vy -= grav * dt;
		p->y += p->vy * dt;
		float fl = run_floor_at(r, p->s, p->x, p->y);
		p->floorY = fl;
		if (p->y <= fl) {
			if (!p->grounded) {
				r->events |= EV_LAND;
				if (p->fastDrop) { p->slide = 0.62f; r->events |= EV_SLIDE; }
			}
			p->y = fl; p->vy = 0; p->grounded = 1; p->fastDrop = 0;
		} else if (p->y > fl + 0.05f && p->grounded) {
			// Kante oder Rampe
			if (p->y - fl < 0.45f && p->vy <= 0) p->y = fl;
			else p->grounded = 0;
		}
	}
	p->anim += dt * spd * 0.32f;

	collide(r, prevX);

	// Hindernisse bewegen / entfernen
	for (int i = 0; i < MAX_OBS; i++) {
		Obstacle* o = &r->obs[i];
		if (!o->active) continue;
		if (o->speed > 0) o->s -= o->speed * dt;
		if (o->s + o->len < p->s - 12) o->active = 0;
	}

	// Muenzen und Power-ups
	int magnet = r->puTime[PU_MAGNET] > 0;
	for (int i = 0; i < MAX_PICK; i++) {
		Pickup* k = &r->picks[i];
		if (!k->active) continue;
		if (k->taken) {
			if (k->t > 0.3f) k->active = 0;
			continue;
		}
		if (k->s < p->s - 8) { k->active = 0; continue; }
		float py = p->y + (p->slide > 0 ? 0.4f : 0.9f);
		if (magnet && k->kind == PU_COIN && k->s - p->s < 16 && k->s > p->s - 1) {
			float a = clampf(dt * 9, 0, 1);
			k->x += (p->x - k->x) * a; k->y += (py - k->y) * a; k->s += (p->s - k->s) * a;
		}
		float ds = k->s - p->s, ddx = k->x - p->x, ddy = k->y - py;
		if (fabsf(ds) < 0.9f && fabsf(ddx) < 1.0f && fabsf(ddy) < 1.3f) {
			k->taken = 1; k->t = 0;
			if (k->kind == PU_COIN) {
				r->coins++;
				r->events |= EV_COIN;
				if (r->t - r->lastCoinT < 0.3f) r->coinChain++; else r->coinChain = 0;
				r->lastCoinT = r->t;
				spawnPart(r, v3(k->x, k->y, k->s), v3(0, 2.5f, 1), 0.3f, 0.18f, 0xFFE27A);
			} else {
				r->events |= EV_POWER;
				if (k->kind == PU_SHIELD) { r->shield = 1; r->puTime[PU_SHIELD] = 1; r->puMax[PU_SHIELD] = 1; }
				else {
					float d = run_powerDuration(&r->setup, k->kind);
					r->puTime[k->kind] = d; r->puMax[k->kind] = d;
					if (k->kind == PU_JET) { r->genS = p->s + 30; p->slide = 0; }
				}
				burst(r, v3(k->x, k->y, k->s), 16, 4, 0xFFFFFF, 0.2f);
			}
		}
	}

	// Strecke erweitern
	float ahead = 175;
	if (r->puTime[PU_JET] > 0 && r->genS < p->s + 30) r->genS = p->s + 30;
	while (r->genS < p->s + ahead) genBlock(r);

	// Zone
	int za, zb;
	run_zoneBlend(r, &za, &zb);
	r->zone = za;
	if (r->zone != r->lastZone) { r->events |= EV_ZONE; r->lastZone = r->zone; }
}
