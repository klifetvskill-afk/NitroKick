// NitroKick - Spiellogik
#include "game.h"
#include <string.h>

const MapDef g_maps[NUM_MAPS] = {
	{ "Stadion", "Klassische Arena bei Tag",
	  35, 23, 9.5f, 5.0f, 5, 22, 17, 1.0f,
	  0x6FBEF0, 0xD6EEFF, 0x3E9B4A, 0x358A41, 0x3A5578, 0x6F93C4, 0xE8EEF7, 0xF4F8FF, 0 },
	{ "Neon-City", "Kleine Arena, schnelle Tore",
	  30, 21, 9.0f, 5.0f, 5, 22, 17, 1.0f,
	  0x120A2E, 0x4A1868, 0x1A1530, 0x231B40, 0x150F28, 0xFF2E9A, 0x29E6FF, 0x29E6FF, 1 },
	{ "Wuestenarena", "Riesig und weit",
	  39, 23, 10.0f, 5.0f, 5, 22, 17, 1.0f,
	  0xF0A060, 0xFFE2A8, 0xD9B26F, 0xCBA25E, 0x8A5A33, 0xC47A3C, 0xFFF0D0, 0xFFF6E0, 2 },
	{ "Eispalast", "Spiegelglatter Boden",
	  35, 23, 9.5f, 5.0f, 5, 22, 17, 0.3f,
	  0x9FD8FF, 0xF2FBFF, 0xD2EEFC, 0xBCE2F6, 0x4F82AD, 0x9FD3F5, 0xFFFFFF, 0x3A7BD5, 3 },
	{ "Orbit", "Geringe Schwerkraft im All",
	  35, 25, 10.0f, 5.0f, 5, 12, 8.5f, 1.0f,
	  0x04050C, 0x161A40, 0x3A3F55, 0x31354A, 0x1C2033, 0x7A5CFF, 0xB9A8FF, 0xB9A8FF, 4 },
};

unsigned game_rand(unsigned* s) {
	*s = *s * 1664525u + 1013904223u;
	return *s >> 8;
}
float game_randf(unsigned* s) { return (game_rand(s) & 0xFFFF) / 65535.0f; }

CarStyle game_random_style(unsigned* rng) {
	CarStyle st;
	st.body = game_rand(rng) % NUM_BODIES;
	st.paint = game_rand(rng) % NUM_PAINTS;
	st.accent = game_rand(rng) % NUM_ACCENTS;
	st.wheel = game_rand(rng) % NUM_WHEELS;
	st.topper = game_rand(rng) % NUM_TOPPERS;
	st.trail = game_rand(rng) % NUM_TRAILS;
	return st;
}

V2 car_forward(const Car* c) { return v2ang(c->ang); }
V2 car_up(const Car* c) { return v2scale(v2perp(v2ang(c->ang)), (float)c->face); }

// ---------------------------------------------------------------- Arena
static void addSeg(Seg* segs, int* n, V2 a, V2 b) {
	if (*n >= MAX_SEGS) return;
	Seg* s = &segs[(*n)++];
	s->a = a; s->b = b;
	V2 d = v2sub(b, a);
	s->len = v2len(d);
	s->d = v2scale(d, 1.0f / s->len);
	s->n = v2perp(s->d); // Innenseite liegt links (gegen den Uhrzeigersinn)
}
static void addArc(Seg* segs, int* n, V2 c, float r, float a0, float a1, int steps) {
	for (int i = 0; i < steps; i++) {
		float t0 = a0 + (a1 - a0) * i / steps, t1 = a0 + (a1 - a0) * (i + 1) / steps;
		addSeg(segs, n, v2(c.x + r * cosf(t0), c.y + r * sinf(t0)), v2(c.x + r * cosf(t1), c.y + r * sinf(t1)));
	}
}

void game_build_arena(const MapDef* m, Seg* segs, int* nsegs) {
	float W = m->W, H = m->H, GH = m->GH, GD = m->GD, R = m->R;
	*nsegs = 0;
	const float RB = ARENA_RB, RR = GOAL_RR;
	const float G0 = goal_y0(m), G1 = goal_y1(m); // Tor mittig in der Wand, Kanten 90 Grad
	(void)GH;
	addSeg(segs, nsegs, v2(-W + RB, 0), v2(W - RB, 0));                  // Boden
	addArc(segs, nsegs, v2(W - RB, RB), RB, -PI / 2, 0, 8);              // Ecke unten rechts (Rampe)
	addSeg(segs, nsegs, v2(W, RB), v2(W, G0));                           // Wand unter dem Tor rechts
	addSeg(segs, nsegs, v2(W, G0), v2(W + GD - RR, G0));                 // Torboden rechts
	addArc(segs, nsegs, v2(W + GD - RR, G0 + RR), RR, -PI / 2, 0, 3);
	addSeg(segs, nsegs, v2(W + GD, G0 + RR), v2(W + GD, G1 - RR));       // Rueckwand Tor rechts
	addArc(segs, nsegs, v2(W + GD - RR, G1 - RR), RR, 0, PI / 2, 3);
	addSeg(segs, nsegs, v2(W + GD - RR, G1), v2(W, G1));                 // Tordach rechts
	addSeg(segs, nsegs, v2(W, G1), v2(W, H - R));                        // Wand rechts
	addArc(segs, nsegs, v2(W - R, H - R), R, 0, PI / 2, 8);              // Ecke oben rechts
	addSeg(segs, nsegs, v2(W - R, H), v2(-W + R, H));                    // Decke
	addArc(segs, nsegs, v2(-W + R, H - R), R, PI / 2, PI, 8);            // Ecke oben links
	addSeg(segs, nsegs, v2(-W, H - R), v2(-W, G1));                      // Wand links
	addSeg(segs, nsegs, v2(-W, G1), v2(-W - GD + RR, G1));               // Tordach links
	addArc(segs, nsegs, v2(-W - GD + RR, G1 - RR), RR, PI / 2, PI, 3);
	addSeg(segs, nsegs, v2(-W - GD, G1 - RR), v2(-W - GD, G0 + RR));     // Rueckwand Tor links
	addArc(segs, nsegs, v2(-W - GD + RR, G0 + RR), RR, PI, PI * 1.5f, 3);
	addSeg(segs, nsegs, v2(-W - GD + RR, G0), v2(-W, G0));               // Torboden links
	addSeg(segs, nsegs, v2(-W, G0), v2(-W, RB));                         // Wand unter dem Tor links
	addArc(segs, nsegs, v2(-W + RB, RB), RB, PI, PI * 1.5f, 8);          // Ecke unten links (Rampe)
	// An konvexen Ecken duerfen Kontaktpunkte etwas ueber das Segment hinausragen,
	// an einspringenden Ecken (Torlatte) nicht.
	int n = *nsegs;
	for (int i = 0; i < n; i++) {
		Seg* s = &segs[i];
		Seg* pv = &segs[(i + n - 1) % n];
		Seg* nx = &segs[(i + 1) % n];
		float cPrev = pv->d.x * s->d.y - pv->d.y * s->d.x;
		float cNext = s->d.x * nx->d.y - s->d.y * nx->d.x;
		s->tA = cPrev >= -1e-4f ? -0.25f : 0.05f;
		s->tB = s->len + (cNext >= -1e-4f ? 0.25f : -0.05f);
	}
}

// ---------------------------------------------------------------- Partikel
static void spawnParticle(Game* g, V3 p, V3 v, float life, float size, unsigned color) {
	for (int i = 0; i < MAX_PARTICLES; i++) {
		Particle* q = &g->parts[i];
		if (!q->active) {
			q->active = 1; q->pos = p; q->vel = v; q->life = q->maxLife = life;
			q->size = size; q->color = color;
			return;
		}
	}
}

// Farbpaletten (auch von Szene und Menue genutzt)
const unsigned g_paintBlue[NUM_PAINTS] = { 0x2F7BFF, 0x1E4FD8, 0x3FB6FF, 0x5A5CFF, 0x22C7B8, 0x16307A };
const unsigned g_paintOrange[NUM_PAINTS] = { 0xFF8A1E, 0xFF5A1E, 0xFFB01E, 0xFF3D6B, 0xE8C21A, 0xA8420F };
const unsigned g_accentColors[NUM_ACCENTS] = {
	0xF4F4F4, 0x26262C, 0xE53935, 0xFFD23F, 0x43C35B, 0x2FD8E8,
	0x8E5CFF, 0xFF6FB5, 0xA9B2BD, 0xD9A52B, 0xB6FF3A, 0x1D2F6F };
const unsigned g_trailColors[NUM_TRAILS] = {
	0xFFB43C, 0x3CC8FF, 0xFF4FD8, 0x7CFF5A, 0xFFFFFF, 0xFF3B3B, 0xB06BFF, 0xFFE94A };
const unsigned g_rimColors[NUM_WHEELS] = { 0xC8CCD2, 0xF2C14E, 0x3A3A44, 0x29E6FF };
#define trailColors g_trailColors

static void explode(Game* g, V2 at, unsigned c1, unsigned c2, int n, float speed) {
	for (int i = 0; i < n; i++) {
		float a = game_randf(&g->rng) * 2 * PI, b = (game_randf(&g->rng) - 0.5f) * PI;
		float s = speed * (0.4f + 0.6f * game_randf(&g->rng));
		V3 v = v3(cosf(a) * cosf(b) * s, sinf(b) * s + speed * 0.3f, sinf(a) * cosf(b) * s);
		spawnParticle(g, v3(at.x, at.y, 0), v, 0.6f + game_randf(&g->rng) * 0.9f,
		              0.25f + game_randf(&g->rng) * 0.35f, (i & 1) ? c1 : c2);
	}
}

static void updateParticles(Game* g, float dt) {
	for (int i = 0; i < MAX_PARTICLES; i++) {
		Particle* q = &g->parts[i];
		if (!q->active) continue;
		q->life -= dt;
		if (q->life <= 0) { q->active = 0; continue; }
		q->vel.y -= 6 * dt;
		q->vel = v3scale(q->vel, 1 - 1.5f * dt);
		q->pos = v3add(q->pos, v3scale(q->vel, dt));
	}
}

// ---------------------------------------------------------------- Setup
void game_init(Game* g, const MatchSetup* s) {
	memset(g, 0, sizeof(*g));
	g->setup = *s;
	g->map = g_maps[s->mapIndex % NUM_MAPS];
	g->rng = 0x1234567u + s->mapIndex * 77 + s->teamSize * 13;
	game_build_arena(&g->map, g->segs, &g->nsegs);
	g->ncars = s->teamSize * 2;
	static const float skillByDiff[3] = { 0.25f, 0.6f, 0.95f };
	for (int i = 0; i < g->ncars; i++) {
		Car* c = &g->cars[i];
		c->team = (i % 2) ^ (s->playerTeam & 1);   // Auto 0 ist immer der Spieler
		c->human = (i == 0);
		c->skill = skillByDiff[s->difficulty % 3];
		if (c->team == (s->playerTeam & 1) && !c->human) c->skill = 0.6f;   // Mitspieler-Bots: solide
		c->style = c->human ? s->playerStyle : game_random_style(&g->rng);
		c->goalFx = c->human ? s->playerGoalFx % NUM_GOALFX : (int)(game_rand(&g->rng) % NUM_GOALFX);
		c->botRole = i / 2; // 0 = Angreifer
	}
	g->npads = 0; // Boost laedt sich am Boden auf
	g->timeLeft = s->minutes * 60.0f;
	game_kickoff(g);
}

void game_kickoff(Game* g) {
	static const float spawnX[3] = { 9, 15, 20 };
	int idx[2] = { 0, 0 };
	for (int i = 0; i < g->ncars; i++) {
		Car* c = &g->cars[i];
		int k = idx[c->team]++;
		float side = c->team == 0 ? -1.0f : 1.0f;
		float sx = spawnX[k] * g->map.W / 24.0f;
		c->pos = v2(side * sx, CAR_HH + 0.02f);
		c->vel = v2(0, 0);
		c->face = c->team == 0 ? 1 : -1;
		c->ang = c->team == 0 ? 0 : PI;
		c->angVel = 0;
		c->grounded = 1; c->groundN = v2(0, 1);
		c->boost = 100;
		c->flipReset = 0; c->airTime = 0;
		c->jumps = 0; c->dodgeTimer = 0; c->noGround = 0;
		c->driveSign = 0; c->turnAnim = 0; c->rollAnim = 0;
		c->touchTimer = 0; c->boosting = 0;
		c->botRole = k;
		c->botThink = 0; // wird unten fuer beide Teams gleich gesetzt
	}
	{ // gleiche Reaktionszeit fuer beide Teams -> faires 50/50 beim Anstoss
		float d = 0.03f + game_randf(&g->rng) * 0.05f;
		for (int i = 0; i < g->ncars; i++) g->cars[i].botThink = d + g->cars[i].botRole * 0.15f;
	}
	g->ball.pos = v2(0, BALL_R + 0.01f);
	g->ball.vel = v2(0, 0);
	g->ball.rot = 0;
	g->ball.lastTouch = -1;
	g->ball.lastTouchTeam = -1;
	g->ball.hidden = 0;
	g->ball.shot = SHOT_NONE;
	for (int i = 0; i < g->npads; i++) g->pads[i].timer = 0;
	g->state = ST_COUNTDOWN;
	g->stateTimer = 3.0f;
	g->lastCount = 4;
}

// ---------------------------------------------------------------- Kollision Welt
static void ballWorld(Game* g, Ball* b) {
	for (int it = 0; it < 2; it++) {
		for (int i = 0; i < g->nsegs; i++) {
			Seg* s = &g->segs[i];
			V2 ap = v2sub(b->pos, s->a);
			float t = clampf(v2dot(ap, s->d), 0, s->len);
			V2 q = v2mad(s->a, s->d, t);
			V2 d = v2sub(b->pos, q);
			float dist = v2len(d);
			float sd = v2dot(ap, s->n);
			V2 n;
			if (sd < 0 && t > 0 && t < s->len) { n = s->n; dist = sd; } // Mittelpunkt ist durchgerutscht
			else if (dist < BALL_R) n = dist > 1e-4f ? v2scale(d, 1.0f / dist) : s->n;
			else continue;
			if (dist >= BALL_R) continue;
			b->pos = v2mad(b->pos, n, BALL_R - dist);
			float vn = v2dot(b->vel, n);
			if (vn < 0) {
				V2 vt = v2mad(b->vel, n, -vn);
				float e = vn < -2 ? 0.6f : 0.0f;          // kleine Huepfer ausrollen lassen
				float fr = vn < -2 ? 0.97f : 0.995f;     // Reibung beim Aufprall
				b->vel = v2add(v2scale(vt, fr), v2scale(n, -vn * e));
				if (vn < -6) { g->events |= EV_WALL; g->eventPos = b->pos; }
			}
		}
	}
}

static void carWorld(Game* g, Car* c) {
	V2 f = car_forward(c), u = car_up(c);
	static const float pts[10][2] = {
		{ 1, 1 }, { 1, -1 }, { -1, 1 }, { -1, -1 }, { 0, 1 }, { 0, -1 }, { 1, 0 }, { -1, 0 }, { 0.5f, -1 }, { -0.5f, -1 }
	};
	c->touching = 0;
	V2 touchSum = v2(0, 0);
	for (int it = 0; it < 2; it++) {
		for (int i = 0; i < g->nsegs; i++) {
			Seg* s = &g->segs[i];
			float best = 0;
			for (int k = 0; k < 10; k++) {
				V2 p = v2add(c->pos, v2add(v2scale(f, pts[k][0] * CAR_HL), v2scale(u, pts[k][1] * CAR_HH)));
				V2 ap = v2sub(p, s->a);
				float t = v2dot(ap, s->d);
				if (t < s->tA || t > s->tB) continue;
				float sd = v2dot(ap, s->n);
				if (sd < 0 && sd > -1.6f && -sd > best) best = -sd;
			}
			if (best > 0) {
				c->pos = v2mad(c->pos, s->n, best);
				float vn = v2dot(c->vel, s->n);
				if (vn < 0) c->vel = v2mad(c->vel, s->n, -vn * 1.05f);
				c->touching = 1;
				touchSum = v2add(touchSum, s->n);
			}
			// Kanten (z.B. Latte) duerfen nicht ins Auto ragen
			for (int e = 0; e < 2; e++) {
				V2 q = e ? s->b : s->a;
				V2 rel = v2sub(q, c->pos);
				float lx = v2dot(rel, f), ly = v2dot(rel, u);
				if (fabsf(lx) < CAR_HL && fabsf(ly) < CAR_HH) {
					float px = CAR_HL - fabsf(lx), py = CAR_HH - fabsf(ly);
					V2 push = px < py ? v2scale(f, -signf(lx) * px) : v2scale(u, -signf(ly) * py);
					c->pos = v2add(c->pos, push);
					V2 pn = v2norm(push);
					float vn = v2dot(c->vel, pn);
					if (vn < 0) c->vel = v2mad(c->vel, pn, -vn);
				}
			}
		}
	}
	if (c->touching) c->touchN = v2norm(touchSum);
}

static void carGroundCheck(Game* g, Car* c, float dt) {
	if (c->noGround > 0) { c->grounded = 0; return; }
	V2 f = car_forward(c), u = car_up(c);
	V2 nsum = v2(0, 0);
	int hits = 0;
	for (int w = 0; w < 2; w++) {
		V2 p = v2add(c->pos, v2add(v2scale(f, (w ? 0.85f : -0.85f) * CAR_HL), v2scale(u, -CAR_HH)));
		for (int i = 0; i < g->nsegs; i++) {
			Seg* s = &g->segs[i];
			V2 ap = v2sub(p, s->a);
			float t = v2dot(ap, s->d);
			if (t < s->tA || t > s->tB) continue;
			float sd = v2dot(ap, s->n);
			if (sd < 0.2f && sd > -0.8f) { nsum = v2add(nsum, s->n); hits++; }
		}
	}
	if (hits) {
		V2 n = v2norm(nsum);
		if (v2dot(u, n) > 0.55f) {
			if (!c->grounded) { c->dodgeTimer = 0; c->angVel = 0; }
			c->grounded = 1;
			c->groundN = n;
			c->jumps = 0;
			c->flipReset = 0;
			// an Oberflaeche ausrichten
			V2 tf = v2scale(v2(n.y, -n.x), (float)c->face);
			float target = atan2f(tf.y, tf.x);
			float da = wrapAngle(target - c->ang);
			c->ang += da * clampf(dt * 40, 0, 1);
			// Radkontakt: an der Flaeche "kleben" und Schwung durch Kurven mitnehmen
			float vn = v2dot(c->vel, n);
			V2 vt = v2mad(c->vel, n, -vn);
			float tSpeed = v2len(vt);
			if (vn > -12 && vn < 4 && (n.y > -0.45f || tSpeed > 13) && tSpeed > 0.5f) {
				float sp = v2len(c->vel);
				c->vel = v2scale(vt, sp / tSpeed);
			}
			return;
		}
	}
	// Immer auf den Raedern landen: beruehrt das Auto in falscher Lage Boden oder Wand,
	// dreht es sich sofort mit den Raedern zur Flaeche
	if (c->touching && !c->grounded && c->dodgeTimer <= 0 && c->touchN.y > -0.5f) {
		V2 n = c->touchN;
		if (v2dot(u, n) < 0.97f) {
			V2 t = v2(n.y, -n.x);
			float ft = v2dot(f, t);
			V2 fdir = ft >= 0 ? t : v2scale(t, -1);
			if (fabsf(ft) < 0.25f && v2len(c->vel) > 1) fdir = v2dot(c->vel, t) >= 0 ? t : v2scale(t, -1);
			int nf = v2dot(v2perp(fdir), n) >= 0 ? 1 : -1;
			if (nf != c->face) c->rollAnim = 1;
			c->face = nf;
			c->ang = atan2f(fdir.y, fdir.x);
			c->angVel = 0;
			c->grounded = 1; c->groundN = n; c->jumps = 0; c->flipReset = 0;
			float vn = v2dot(c->vel, n);
			if (vn < 0) c->vel = v2mad(c->vel, n, -vn);
			return;
		}
	}
	c->grounded = 0;
}


// ---------------------------------------------------------------- Spezialschuesse
static void setCallout(Game* g, int shot) { g->callout = shot; g->events |= EV_BIGHIT; } // Ansage erst beim Tor

static void shotBurst(Game* g, V2 at, unsigned col) {
	for (int i = 0; i < 26; i++) {
		float a = game_randf(&g->rng) * 2 * PI, sp = 5 + game_randf(&g->rng) * 9;
		spawnParticle(g, v3(at.x, at.y, (game_randf(&g->rng) - 0.5f) * 1.5f), v3(cosf(a) * sp, sinf(a) * sp, (game_randf(&g->rng) - 0.5f) * 6),
		              0.5f, 0.25f, col);
	}
}

// Purple Shot: springen, waehrend die Unterseite den Ball beruehrt -> Ball schiesst vom Unterboden weg
// Gold Shot:   springen, waehrend das Heck den Ball beruehrt       -> Ball schiesst nach hinten weg
static void trySpecialShot(Game* g, Car* c) {
	if (c->contactTimer <= 0 || (c->contactZone != 1 && c->contactZone != 2)) return;
	Ball* b = &g->ball;
	if (b->hidden) return;
	V2 f = car_forward(c), u = car_up(c);
	V2 dir;
	float power;
	int shot;
	if (c->contactZone == 1) { dir = v2norm(v2sub(b->pos, c->pos)); if (v2dot(dir, u) > -0.3f) dir = v2scale(u, -1); power = 36; shot = SHOT_PURPLE; }
	else { dir = v2norm(v2mad(v2scale(f, -1), u, 0.25f)); power = 42; shot = SHOT_GOLD; }
	b->vel = v2add(v2scale(dir, power), v2scale(c->vel, 0.3f));
	b->shot = shot;
	b->lastTouch = (int)(c - g->cars);
	b->lastTouchTeam = c->team;
	c->contactTimer = 0;
	setCallout(g, shot);
	g->shake = fmaxf(g->shake, 0.35f);
	g->eventPos = b->pos;
	shotBurst(g, b->pos, shot == SHOT_PURPLE ? 0xC77DFF : 0xFFC93C);
}

// ---------------------------------------------------------------- Steuerung
static void carControl(Game* g, Car* c, float dt) {
	Input* in = &c->in;
	V2 f = car_forward(c), u = car_up(c);
	V2 stick = v2(in->sx, in->sy);
	float smag = v2len(stick);
	float grip = g->map.grip;
	float gravity = g->map.gravity;

	if (c->turnAnim > 0) c->turnAnim = fmaxf(0, c->turnAnim - dt * 5);
	if (c->rollAnim > 0) c->rollAnim = fmaxf(0, c->rollAnim - dt * 4);
	if (c->noGround > 0) c->noGround -= dt;
	if (c->jumps > 0) c->jumpTimer += dt;
	if (c->grounded) c->airTime = 0; else c->airTime += dt;

	if (c->contactTimer > 0) c->contactTimer -= dt;
	// Sprung / Doppelsprung / Flip
	if (in->jumpPressed) {
		trySpecialShot(g, c);
		if (c->grounded) {
			c->vel = v2mad(c->vel, u, 9.5f);
			c->pos = v2mad(c->pos, u, 0.06f);
			c->grounded = 0; c->noGround = 0.12f;
			c->jumps = 1; c->jumpTimer = 0;
			g->events |= EV_JUMP; g->eventPos = c->pos;
			// Staubwolke an den Raedern
			for (int k = 0; k < 12; k++) {
				V2 wp = v2mad(v2mad(c->pos, u, -CAR_HH), f, (game_randf(&g->rng) - 0.5f) * 2 * CAR_HL);
				V2 tv = v2scale(v2perp(u), (game_randf(&g->rng) - 0.5f) * 8);
				spawnParticle(g, v3(wp.x, wp.y, (game_randf(&g->rng) - 0.5f) * 1.4f), v3(tv.x + u.x * 1.5f, tv.y + u.y * 1.5f, (game_randf(&g->rng) - 0.5f) * 4),
				              0.35f, 0.16f, 0xE6ECF5);
			}
		} else if ((c->jumps == 1 && (c->jumpTimer < 1.5f || c->flipReset)) || (c->jumps == 0 && c->airTime < 1.5f)) {
			c->jumps = 2;
			c->flipReset = 0;
			V2 dir = v2norm(stick);
			if (smag > 0.4f) {
				// Flip in jede Richtung: Schub entlang der Stick-Richtung
				c->vel.x += dir.x * 12.5f;
				if (dir.y > 0) c->vel.y = c->vel.y * 0.35f + dir.y * 9.0f + 1.5f * (1 - dir.y);  // nach oben
				else c->vel.y = c->vel.y * 0.35f + dir.y * 9.0f + 1.5f * (1 + dir.y);           // nach unten
				c->dodgeTimer = 0.55f;
				// Drehrichtung: Nase dreht sich zur Stick-Richtung (vorwaerts/rueckwaerts/seitlich)
				V2 fw = car_forward(c);
				float cr = fw.x * dir.y - fw.y * dir.x;
				float spin;
				if (fabsf(dir.x) > 0.3f && fabsf(cr) < 0.35f) spin = dir.x > 0 ? -1.0f : 1.0f;
				else spin = cr >= 0 ? 1.0f : -1.0f;
				c->angVel = spin * 2 * PI / 0.55f;
				g->events |= EV_DODGE; g->eventPos = c->pos;
				for (int k = 0; k < 10; k++) // Wirbel beim Flip
					spawnParticle(g, v3(c->pos.x, c->pos.y, (game_randf(&g->rng) - 0.5f) * 1.2f),
					              v3(-dir.x * (4 + game_randf(&g->rng) * 4), -dir.y * 3 + (game_randf(&g->rng) - 0.5f) * 4, (game_randf(&g->rng) - 0.5f) * 3), 0.35f, 0.15f, 0xFFFFFF);
			} else {
				c->vel = v2mad(c->vel, u, 7.5f);
				g->events |= EV_JUMP; g->eventPos = c->pos;
				for (int k = 0; k < 14; k++) { // Ring beim Doppelsprung
					float a = k * 2 * PI / 14;
					spawnParticle(g, v3(c->pos.x - u.x * CAR_HH, c->pos.y - u.y * CAR_HH, 0), v3(cosf(a) * 5, -2, sinf(a) * 5), 0.3f, 0.14f, 0x9FEFFF);
				}
			}
		} else if (!c->grounded && c->touching && c->touchTimer > 0.15f) {
			// Auf dem Dach gelandet -> aufrichten
			c->vel = v2mad(c->vel, c->touchN, 7.0f);
			c->noGround = 0.1f;
			V2 tf = v2scale(v2(c->touchN.y, -c->touchN.x), (float)c->face);
			c->ang = atan2f(tf.y, tf.x);
			c->rollAnim = 1;
		}
	}
	// L/R: kurz antippen = 180-Grad-Wende, gedrueckt halten = Air Roll in die jeweilige Richtung
	{
		int lr = in->lHeld ? 1 : (in->rHeld ? -1 : 0);
		if (lr) {
			if (c->lrDir != lr) { c->lrDir = lr; c->lrTime = 0; }
			c->lrTime += dt;
			if (c->lrTime > 0.14f && !c->grounded) {
				c->rollAngle += lr * (2 * PI / 0.8f) * dt;
				if (c->rollAngle > PI / 2) { c->face = -c->face; c->rollAngle -= PI; }
				if (c->rollAngle < -PI / 2) { c->face = -c->face; c->rollAngle += PI; }
			}
		} else {
			if (c->lrDir && c->lrTime <= 0.14f) {
				// 180-Grad-Wende
				float vf = v2dot(c->vel, f);
				c->face = -c->face;
				c->ang = wrapAngle(c->ang + PI);
				c->turnAnim = 1;
				if (c->grounded) { c->vel = v2mad(c->vel, f, -vf * 1.45f); c->driveSign = 0; }
				f = car_forward(c); u = car_up(c);
			}
			c->lrDir = 0; c->lrTime = 0;
			c->rollAngle *= 1 - clampf(dt * 12, 0, 1);
		}
		if (c->grounded) c->rollAngle = 0;
	}

	// automatisches Aufrichten, wenn man festliegt
	if (!c->grounded && c->touching && v2len(c->vel) < 2.0f) {
		c->touchTimer += dt;
		if (c->touchTimer > 0.9f) {
			V2 tf = v2scale(v2(c->touchN.y, -c->touchN.x), (float)c->face);
			c->ang = atan2f(tf.y, tf.x);
			c->vel = v2mad(c->vel, c->touchN, 4.0f);
			c->noGround = 0.08f;
			c->rollAnim = 1;
			c->touchTimer = 0;
		}
	} else if (c->grounded || !c->touching) c->touchTimer = 0;

	// Boost
	c->boosting = 0;
	if (in->boost && c->boost > 0) {
		c->boosting = 1;
		c->vel = v2mad(c->vel, f, (c->grounded ? 30.0f : 40.0f) * dt); // in der Luft kraeftiger (wie Sideswipe)
		c->boost -= 33.0f * dt;
		if (c->boost < 0) c->boost = 0;
	}
	if (c->boostFx < c->boosting) c->boostFx = fminf(1, c->boostFx + dt * 8);
	else c->boostFx = fmaxf(0, c->boostFx - dt * 6);

	if (c->grounded) {
		// "Gas einrasten": Richtung bleibt, solange der Stick gehalten wird
		if (smag > 0.35f) {
			V2 sn = v2scale(stick, 1.0f / smag);
			if (c->driveSign == 0) {
				float dp = v2dot(sn, f);
				if (fabsf(dp) > 0.3f) { c->driveSign = dp > 0 ? 1 : -1; c->latchStick = sn; }
			} else if (v2dot(sn, c->latchStick) < -0.3f) {
				c->driveSign = -c->driveSign; c->latchStick = sn;
			}
		} else c->driveSign = 0;

		float fwdSpeed = v2dot(c->vel, f);
		if (c->driveSign < 0) {
			// sofort in Stick-Richtung wenden (ohne Abbremsen)
			c->face = -c->face;
			c->ang = wrapAngle(c->ang + PI);
			c->driveSign = 1;
			c->turnAnim = 1;
			float keep = fabsf(fwdSpeed) * (grip < 0.5f ? 0.2f : 0.45f); // auf Eis weniger Grip
			c->vel = v2mad(c->vel, f, -fwdSpeed - keep);
		} else if (c->driveSign > 0) {
			float maxDrive = 15.0f;
			if (fwdSpeed < maxDrive) c->vel = v2mad(c->vel, f, (fwdSpeed < 0 ? 50.0f : 32.0f) * (0.4f + 0.6f * grip) * dt);
		} else {
			float vn = v2dot(c->vel, c->groundN);
			V2 vt = v2mad(c->vel, c->groundN, -vn);
			float k = clampf(1 - 3.5f * grip * dt, 0, 1);
			c->vel = v2add(v2scale(vt, k), v2scale(c->groundN, vn));
		}
		// seitliches Rutschen abbauen (Rad-Grip)
		float vn = v2dot(c->vel, c->groundN);
		if (vn < 0) c->vel = v2mad(c->vel, c->groundN, -vn);
		// Klebekraft an Waenden
		if (c->groundN.y < 0.7f) c->vel = v2mad(c->vel, c->groundN, -9.0f * dt);
		c->angVel = 0;
	} else {
		c->driveSign = 0;
		if (c->dodgeTimer > 0) {
			c->dodgeTimer -= dt;
			if (c->dodgeTimer <= 0) c->angVel *= 0.15f;
		} else {
			// Luftsteuerung wie Sideswipe: die Nase zeigt dorthin, wohin der Stick zeigt
			if (smag > 0.3f) {
				float target = atan2f(in->sy, in->sx);
				float err = wrapAngle(target - c->ang);
				float desired = clampf(err * 14.0f, -10.0f, 10.0f);
				c->angVel += (desired - c->angVel) * clampf(dt * 18, 0, 1);
			} else if (c->vel.y < 0 && c->pos.y < 4.5f && fabsf(c->pos.x) < g->map.W - ARENA_RB) {
				// Landehilfe: kurz ueber dem Boden waagerecht ausrichten (Raeder nach unten)
				V2 fw = car_forward(c);
				float fs = fabsf(fw.x) > 0.2f ? signf(fw.x) : signf(c->vel.x);
				int wantFace = fs > 0 ? 1 : -1;
				if (wantFace != c->face) { c->face = wantFace; c->rollAnim = 1; }
				float target = fs > 0 ? 0 : PI;
				float err = wrapAngle(target - c->ang);
				float desired = clampf(err * 10.0f, -9.0f, 9.0f);
				c->angVel += (desired - c->angVel) * clampf(dt * 15, 0, 1);
			} else {
				c->angVel *= 1 - clampf(dt * 8, 0, 1); // ohne Eingabe Lage halten
			}
		}
	}

	c->vel.y -= gravity * dt;
	float sp = v2len(c->vel);
	if (sp > 26.0f) c->vel = v2scale(c->vel, 26.0f / sp);
	c->wheelRot += v2dot(c->vel, f) * dt / 0.32f;
}

// ---------------------------------------------------------------- Auto vs Ball / Auto
static void carBall(Game* g, int ci) {
	Car* c = &g->cars[ci];
	Ball* b = &g->ball;
	V2 f = car_forward(c), u = car_up(c);
	V2 rel = v2sub(b->pos, c->pos);
	float lx = v2dot(rel, f), ly = v2dot(rel, u);
	float cx = clampf(lx, -CAR_HL, CAR_HL), cy = clampf(ly, -CAR_HH, CAR_HH);
	V2 q = v2add(c->pos, v2add(v2scale(f, cx), v2scale(u, cy)));
	V2 d = v2sub(b->pos, q);
	float dist = v2len(d);
	if (dist >= BALL_R) return;
	V2 n = dist > 1e-4f ? v2scale(d, 1.0f / dist) : u;
	float pen = BALL_R - dist;
	// Flip-Reset: alle Raeder beruehren den Ball (Ball liegt unter dem Unterboden)
	if (!c->grounded && ly < -CAR_HH && fabsf(lx) < CAR_HL * 0.9f && v2dot(n, u) < -0.75f && !c->flipReset) {
		c->flipReset = 1;
		c->jumps = 1;
		c->jumpTimer = 0;
		g->events |= EV_PAD;
		for (int i = 0; i < 10; i++) {
			float a = game_randf(&g->rng) * 2 * PI;
			spawnParticle(g, v3(q.x, q.y, (game_randf(&g->rng) - 0.5f) * 1.2f), v3(cosf(a) * 4, sinf(a) * 4, 0), 0.4f, 0.15f, 0x7CFFFF);
		}
	}
	b->pos = v2mad(b->pos, n, pen * 0.85f);
	c->pos = v2mad(c->pos, n, -pen * 0.15f);
	// Kontaktzone fuer Purple/Gold Shots (kurzes Zeitfenster zum Springen)
	if (ly < -CAR_HH * 0.5f && fabsf(lx) < CAR_HL) { c->contactZone = 1; c->contactTimer = 0.15f; }
	else if (lx < -CAR_HL * 0.75f) { c->contactZone = 2; c->contactTimer = 0.15f; }
	else if (lx > CAR_HL * 0.75f) { c->contactZone = 3; c->contactTimer = 0.15f; }
	// Geschwindigkeit des Kontaktpunkts inkl. Drehung des Autos (bessere Flicks)
	V2 rq = v2sub(q, c->pos);
	V2 vp = v2mad(c->vel, v2perp(rq), clampf(c->angVel, -12, 12) * 0.5f);
	V2 vr = v2sub(b->vel, vp);
	float vn = v2dot(vr, n);
	if (vn < 0) {
		float e = vn > -6 ? 0.25f : 0.55f;   // sanfte Beruehrung = Ball bleibt am Auto (Dribbeln)
		b->vel = v2mad(b->vel, n, -vn * (1 + e));
		float carN = fmaxf(0, v2dot(vp, n));
		// Kritischer Schuss: Flip trifft ganz am Anfang mit der Front
		int crit = c->dodgeTimer > 0.40f && lx > CAR_HL * 0.5f;
		float extra = 1.0f + carN * 0.15f + (c->dodgeTimer > 0 ? 9.0f : 0.0f);
		if (crit) extra = extra * 1.45f + 6;
		b->vel = v2mad(b->vel, n, extra);
		c->vel = v2mad(c->vel, n, vn * 0.12f);
		float sp = v2len(b->vel);
		float cap = crit ? 52.0f : 36.0f;
		if (sp > cap) b->vel = v2scale(b->vel, cap / sp);
		b->shot = SHOT_NONE;
		if (crit) {
			b->shot = SHOT_CRIT;
			setCallout(g, SHOT_CRIT);
			g->shake = fmaxf(g->shake, 0.35f);
			shotBurst(g, q, 0xFF5A3C);
		}
		// Pinch: Ball wird zwischen Auto und Wand/Boden eingeklemmt
		float carSp = v2len(c->vel);
		if (!crit && carSp > 9) {
			for (int i = 0; i < g->nsegs; i++) {
				Seg* sg = &g->segs[i];
				V2 ap = v2sub(b->pos, sg->a);
				float t = v2dot(ap, sg->d);
				if (t < 0 || t > sg->len) continue;
				float dist = v2dot(ap, sg->n);
				if (dist > BALL_R + 0.35f || dist < 0) continue;
				if (v2dot(n, sg->n) > -0.7f) continue;       // Auto drueckt den Ball in die Wand
				if (-v2dot(c->vel, sg->n) < 7.0f) continue;  // ... und faehrt wirklich schnell hinein
				V2 tan = v2mad(c->vel, sg->n, -v2dot(c->vel, sg->n));
				if (v2len(tan) < 2) tan = v2scale(sg->d, signf(v2dot(c->vel, sg->d)));
				tan = v2norm(tan);
				b->vel = v2add(v2scale(tan, carSp * 1.7f + 12), v2scale(sg->n, 7));
				float ps = v2len(b->vel);
				if (ps > 56) b->vel = v2scale(b->vel, 56 / ps);
				b->pos = v2mad(sg->a, sg->d, t);
				b->pos = v2mad(b->pos, sg->n, BALL_R + 0.05f);
				b->shot = SHOT_PINCH;
				setCallout(g, SHOT_PINCH);
				g->shake = fmaxf(g->shake, 0.4f);
				shotBurst(g, b->pos, 0x6FF2FF);
				break;
			}
		}
		float strength = -vn + extra;
		if (strength > 3) {
			g->events |= strength > 16 ? EV_BIGHIT : EV_HIT;
			g->eventPos = q;
			g->hitStrength = strength;
			if (strength > 16) g->shake = fmaxf(g->shake, 0.25f);
			for (int i = 0; i < (int)(strength * 0.6f) && i < 14; i++) {
				float a = game_randf(&g->rng) * 2 * PI;
				spawnParticle(g, v3(q.x, q.y, (game_randf(&g->rng) - 0.5f) * 1.5f),
				              v3(cosf(a) * 6 + n.x * 4, sinf(a) * 6 + n.y * 4, (game_randf(&g->rng) - 0.5f) * 6),
				              0.35f, 0.18f, 0xFFF3C0);
			}
		}
		// Statistik: Schuss aufs Tor?
		float attackX = c->team == 0 ? 1.0f : -1.0f;
		if (b->vel.x * attackX > 12 && b->lastTouch != ci) c->shots++;
		b->lastTouch = ci;
		b->lastTouchTeam = c->team;
	}
}

static __attribute__((unused)) void carCar(Game* g, int i, int j) {
	Car* a = &g->cars[i];
	Car* b = &g->cars[j];
	V2 d = v2sub(b->pos, a->pos);
	float dist = v2len(d);
	const float R = 1.15f;
	if (dist >= 2 * R || dist < 1e-4f) return;
	V2 n = v2scale(d, 1.0f / dist);
	float pen = 2 * R - dist;
	a->pos = v2mad(a->pos, n, -pen * 0.5f);
	b->pos = v2mad(b->pos, n, pen * 0.5f);
	float vn = v2dot(v2sub(b->vel, a->vel), n);
	if (vn < 0) {
		float jimp = -vn * 0.65f;
		a->vel = v2mad(a->vel, n, -jimp);
		b->vel = v2mad(b->vel, n, jimp);
	}
}

// ---------------------------------------------------------------- KI
#define PRED_DT 0.05f

// Flugbahn des Balls (inkl. Wandabprallern) fuer die naechsten 2 Sekunden voraus berechnen
static void predictBall(Game* g) {
	Ball tmp = g->ball;
	unsigned ev = g->events;
	g->npred = 0;
	const int sub = 4;
	for (int k = 0; k < 40; k++) {
		for (int s = 0; s < sub; s++) {
			float dt = PRED_DT / sub;
			tmp.vel.y -= g->map.ballGravity * dt;
			tmp.pos = v2mad(tmp.pos, tmp.vel, dt);
			ballWorld(g, &tmp);
		}
		g->pred[g->npred++] = tmp.pos;
	}
	g->events = ev; // Vorhersage erzeugt keine Ereignisse
}

static float carDriveSpeed(const Car* c) { return (c->boost > 15 && c->skill > 0.35f) ? 21.0f : 14.0f; }

// Stick so setzen, dass das Auto am Boden zu x faehrt (oder von der Wand herunter)
static void botDriveTo(Game* g, Car* c, float x, int allowBoost) {
	Input* in = &c->in;
	float dx = x - c->pos.x;
	if (c->groundN.y < 0.6f) { in->sx = 0; in->sy = -1; return; }
	if (fabsf(dx) > 0.4f) in->sx = dx > 0 ? 1.0f : -1.0f;
	V2 fw = car_forward(c);
	if (allowBoost && c->skill > 0.35f && fabsf(dx) > 6 && fw.x * dx > 0 && c->boost > 8 && c->groundN.y > 0.9f) in->boost = 1;
	(void)g;
}

static void botThink(Game* g, Car* c, float dt) {
	Input* in = &c->in;
	memset(in, 0, sizeof(*in));
	if (g->state != ST_PLAY) return;
	if (c->botThink > 0) { c->botThink -= dt; return; }
	Ball* b = &g->ball;
	const MapDef* m = &g->map;
	float W = m->W;
	float att = c->team == 0 ? 1.0f : -1.0f;      // Angriffsrichtung
	float ownGoalX = -att * W;
	float g0 = goal_y0(m), g1 = goal_y1(m);
	float sk = c->skill;
	int me = (int)(c - g->cars);

	// ---- Rollenverteilung: wer am schnellsten von der richtigen Seite am Ball ist, greift an
	float myScore = 0;
	int rank = 0, mates = 0;
	for (int i = 0; i < g->ncars; i++) {
		Car* o = &g->cars[i];
		if (o->team != c->team) continue;
		float dx = fabsf(o->pos.x - b->pos.x);
		float wrong = ((o->pos.x - b->pos.x) * att > 0) ? 10.0f : 0.0f;
		float sc = dx + wrong + (o->human ? -3.0f : 0.0f) + o->pos.y * 0.3f;
		if (i == me) myScore = sc;
		mates++;
		(void)sc;
	}
	for (int i = 0; i < g->ncars; i++) {
		Car* o = &g->cars[i];
		if (o->team != c->team || i == me) continue;
		float dx = fabsf(o->pos.x - b->pos.x);
		float wrong = ((o->pos.x - b->pos.x) * att > 0) ? 10.0f : 0.0f;
		float sc = dx + wrong + (o->human ? -3.0f : 0.0f) + o->pos.y * 0.3f;
		if (sc < myScore || (sc == myScore && i < me)) rank++;
	}
	c->botMode = rank == 0 ? 0 : (rank == 1 && mates == 3 ? 1 : 2);
	if (mates == 2 && rank == 1) c->botMode = 2;

	// ---- Gefahr: fliegt der Ball aufs eigene Tor?
	int threatK = -1;
	for (int k = 0; k < g->npred; k++) {
		V2 p = g->pred[k];
		if ((p.x - ownGoalX) * att < 1.5f && p.y > g0 - 1.0f && p.y < g1 + 1.0f) { threatK = k; break; }
	}
	int wrongSide = (c->pos.x - b->pos.x) * att > -0.6f;
	if (threatK >= 0 && threatK < 30 && (c->botMode != 0 || wrongSide)) c->botMode = 2;

	// ---- Luftsteuerung (Aerial, Flip, Landen)
	if (!c->grounded) {
		if (c->botAerial > 0 && c->boost > 0) {
			c->botAerial -= dt;
			V2 tgt = c->botTarget;
			V2 to = v2norm(v2sub(tgt, c->pos));
			float err = wrapAngle(atan2f(to.y, to.x) - c->ang);
			in->sx = to.x; in->sy = to.y;
			if (fabsf(err) < 0.5f) in->boost = 1;
			if (c->jumps == 1 && c->jumpTimer > 0.12f && c->jumpTimer < 0.25f) { in->jumpPressed = 1; in->sx = in->sy = 0; }
			// kurz vor dem Ball: Flip in den Ball
			V2 rel = v2sub(b->pos, c->pos);
			if (v2len(rel) < 3.2f && c->jumps < 2 && rel.x * att > 0) {
				in->sx = att; in->sy = clampf(rel.y * 0.25f, -0.3f, 0.7f); in->jumpPressed = 1; c->botAerial = 0;
			}
			return;
		}
		c->botAerial = 0;
		if (c->botWantDodge && c->jumps == 1 && c->jumpTimer > 0.1f) {
			V2 rel = v2sub(b->pos, c->pos);
			// nur flippen, wenn der Ball dadurch nicht aufs eigene Tor geht
			if (v2len(rel) < 3.8f && rel.x * att > -0.5f) {
				in->sx = att; in->sy = c->botDodgeUp;
				in->jumpPressed = 1;
				c->botWantDodge = 0;
			} else if (c->jumpTimer > 0.7f) c->botWantDodge = 0;
			return;
		}
		if (c->dodgeTimer <= 0) { in->sx = (float)c->face; in->sy = 0; } // waagerecht landen
		return;
	}

	// ---- Torwart / Abwehr
	if (c->botMode == 2) {
		float home = ownGoalX + att * (2.5f + (threatK < 0 ? 3.0f : 0.0f));
		if (threatK >= 0) {
			// Abfangpunkt: erster Punkt der Flugbahn, den ich von der Torseite aus rechtzeitig erreiche
			int kk = threatK;
			for (int k = 0; k <= threatK; k++) {
				V2 q = g->pred[k];
				if (q.y > ((sk > 0.5f && c->boost > 15) ? 13.0f : 6.5f)) continue;
				float ax = q.x - att * (BALL_R + 0.9f);
				if ((ax - ownGoalX) * att < 0.5f) continue;
				float tNeed = fabsf(ax - c->pos.x) / carDriveSpeed(c) + (q.y > 3 ? 0.3f + q.y * 0.04f : 0) + 0.1f;
				if (tNeed <= k * PRED_DT) { kk = k; break; }
			}
			V2 p = g->pred[kk];
			float tArr = kk * PRED_DT;
			float goalSide = (p.x - c->pos.x) * att; // > 0: ich stehe zwischen Ball und eigenem Tor
			if (goalSide > 0.8f && p.y > 3.0f) {
				float rise = p.y - c->pos.y;
				float tJump = rise < 4 ? 0.35f : 0.55f + rise * 0.05f;
				if (tArr < tJump + 0.1f && fabsf(p.x - c->pos.x) < 4 + 10 * tArr) {
					in->jumpPressed = 1;
					c->botTarget = v2(p.x - att * 1.3f, p.y - 0.4f);
					c->botAerial = (rise > 4.5f && c->boost > 15 && sk > 0.3f) ? 1.2f : 0;
					c->botWantDodge = c->botAerial == 0 && sk > 0.4f;
					c->botDodgeUp = 0.5f;
					return;
				}
			}
			float tx = goalSide > 0.8f ? p.x - att * (BALL_R + 0.9f) : ownGoalX + att * 1.0f; // sonst schnell zurueck aufs Tor
			botDriveTo(g, c, tx, 1);
			if (fabsf(tx - c->pos.x) < 0.5f) { V2 fw = car_forward(c); if (fw.x * att < 0) in->sx = att; }
			return;
		}
		botDriveTo(g, c, home, 1);
		if (fabsf(home - c->pos.x) < 0.6f) { V2 fw = car_forward(c); if (fw.x * att < 0) in->sx = att * 0.6f; else in->sx = 0; }
		return;
	}

	// ---- Unterstuetzung: hinter dem Ball bleiben
	if (c->botMode == 1) {
		float sx = b->pos.x - att * 12;
		sx = clampf(sx * att, -W + 6, W - 10) * att;
		botDriveTo(g, c, sx, 1);
		return;
	}

	// ---- Angriff: Abfangpunkt suchen
	float speed = carDriveSpeed(c);
	float maxAir = (sk > 0.6f && c->boost > 25) ? 14.0f : 6.5f;
	int kSel = g->npred - 1;
	for (int k = 0; k < g->npred; k++) {
		V2 p = g->pred[k];
		if (p.y > maxAir) continue;
		float ax = p.x - att * (BALL_R + 0.9f);
		float tNeed = fabsf(ax - c->pos.x) / speed + (p.y > 3.0f ? 0.25f + p.y * 0.04f : 0.0f) + 0.1f + (1 - sk) * 0.25f;
		if (tNeed <= k * PRED_DT) { kSel = k; break; }
	}
	V2 p = g->pred[kSel];
	float tHit = kSel * PRED_DT;
	float distGoal = fabsf(att * W - p.x);

	// falsche Seite: nicht in den Ball fahren, sondern zuruecklaufen / drueberspringen
	if ((c->pos.x - p.x) * att > -0.6f) {
		float backX = p.x - att * 7;
		float bdx = b->pos.x - c->pos.x;
		if (fabsf(bdx) < 4.0f && b->pos.y < 3.2f && bdx * (backX - c->pos.x) > 0 && c->groundN.y > 0.9f && b->vel.x * att > -4) {
			in->jumpPressed = 1; c->botWantDodge = 0; // ueber den Ball
		}
		botDriveTo(g, c, backX, 1);
		return;
	}

	float approachX = p.x - att * (BALL_R + 0.9f);
	botDriveTo(g, c, approachX, 1);
	// Anstoss: Vollgas
	if (fabsf(b->pos.x) < 0.5f && v2len(b->vel) < 0.5f && c->boost > 0) in->boost = 1;

	float bdx = b->pos.x - c->pos.x, bdy = b->pos.y - c->pos.y;
	float reach = 2.4f + fabsf(c->vel.x) * 0.12f;
	int facing = car_forward(c).x * att > 0.5f;
	if (!facing || bdx * att < 0) return;
	if (fabsf(b->pos.x) < 1.0f && v2len(b->vel) < 1.0f) return; // Anstoss: draufhalten, nicht springen

	// Ball hoch: Luftangriff
	if (p.y > 6.5f && maxAir > 7 && tHit < 1.3f && fabsf(p.x - c->pos.x) < 12 && (p.x - c->pos.x) * att > 1.5f) {
		in->jumpPressed = 1;
		c->botTarget = v2(p.x - att * 1.2f, p.y - 0.6f); // leicht hinter/unter den Ball -> Richtung Tor
		c->botAerial = 1.6f;
		return;
	}
	// Sprungschuss / Flip
	if (fabsf(bdx) < reach) {
		int nearGoal = distGoal < 20;
		if (bdy > 1.4f && bdy < 6.0f && game_randf(&g->rng) < 0.3f + sk * 0.6f) {
			in->jumpPressed = 1;
			c->botWantDodge = sk > 0.35f;
			c->botDodgeUp = nearGoal ? 0.75f : 0.35f;
		} else if (bdy <= 1.4f && sk > 0.4f && game_randf(&g->rng) < 0.1f + 0.15f * sk) {
			// flacher Ball: unterlaufen und hochflippen, damit er ins hohe Tor kann
			in->jumpPressed = 1;
			c->botWantDodge = 1;
			c->botDodgeUp = nearGoal ? 0.85f : 0.3f;
		}
	}
	if (sk < 0.4f && game_randf(&g->rng) < 0.05f) in->sx = 0; // Ungenauigkeit fuer schwache Bots
}

// ---------------------------------------------------------------- Update
static void physicsStep(Game* g, float dt) {
	for (int i = 0; i < g->ncars; i++) {
		Car* c = &g->cars[i];
		carControl(g, c, dt);
		c->pos = v2mad(c->pos, c->vel, dt);
		c->ang = wrapAngle(c->ang + c->angVel * dt);
		carWorld(g, c);
		carGroundCheck(g, c, dt);
		// pro Schritt nur einmal springen
		c->in.jumpPressed = 0;
		c->in.rollPressed = 0;
	}
	Ball* b = &g->ball;
	if (!b->hidden) {
		if (g->state == ST_COUNTDOWN) {
			b->vel = v2(0, 0);
		} else {
			b->vel.y -= g->map.ballGravity * dt;
			b->vel = v2scale(b->vel, 1 - 0.03f * dt);
			b->pos = v2mad(b->pos, b->vel, dt);
			ballWorld(g, b);
			// Treffer aller Autos auf Basis derselben Ballgeschwindigkeit berechnen und dann
			// gemeinsam anwenden -> gleichzeitige Beruehrungen (z.B. Anstoss) sind fair/symmetrisch
			V2 v0 = b->vel, dsum = v2(0, 0);
			for (int i = 0; i < g->ncars; i++) {
				b->vel = v0;
				carBall(g, i);
				dsum = v2add(dsum, v2sub(b->vel, v0));
			}
			b->vel = v2add(v0, dsum);
			{ float bs = v2len(b->vel); if (bs > 56) b->vel = v2scale(b->vel, 56 / bs); }
			ballWorld(g, b); // Ball nie von Autos in die Wand druecken lassen
			if (b->pos.y < BALL_R + 0.05f && fabsf(b->vel.y) < 1.0f) b->vel.x *= 1 - 0.25f * dt; // Rollreibung
			b->rot -= b->vel.x * dt / BALL_R;
		}
	}
}

static void scoreGoal(Game* g, int team) {
	g->score[team]++;
	g->lastGoalTeam = team;
	g->events |= EV_GOAL;
	g->eventPos = g->ball.pos;
	g->shake = 0.6f;
	int lt = g->ball.lastTouch;
	if (lt >= 0 && g->cars[lt].team == team) g->cars[lt].goals++;
	unsigned c1 = team == 0 ? 0x3C8CFF : 0xFF8A1E;
	g->goalShot = g->ball.shot;
	int fx = (lt >= 0 && g->cars[lt].team == team) ? g->cars[lt].goalFx : 0;
	V2 p = g->ball.pos;
	static const unsigned bright[6] = { 0xFF4FD8, 0xFFE94A, 0x7CFF5A, 0x3CC8FF, 0xFF6A3C, 0xFFFFFF };
	switch (fx % NUM_GOALFX) {
	case 0: explode(g, p, c1, 0xFFFFFF, 70, 14); break;                       // Klassisch
	case 1: for (int i = 0; i < 80; i++)                                     // Fontaene
		spawnParticle(g, v3(p.x, p.y, (game_randf(&g->rng) - 0.5f) * 2), v3((game_randf(&g->rng) - 0.5f) * 7, 12 + game_randf(&g->rng) * 14, (game_randf(&g->rng) - 0.5f) * 7),
		              1.0f + game_randf(&g->rng) * 0.8f, 0.3f, (i % 3) ? c1 : 0xFFFFFF);
		break;
	case 2: for (int i = 0; i < 60; i++) {                                   // Schockwelle
		float a = i * 2 * PI / 60;
		spawnParticle(g, v3(p.x, p.y, 0), v3(cosf(a) * 20, sinf(a) * 20, 0), 0.7f, 0.35f, (i & 1) ? c1 : 0xFFFFFF);
		spawnParticle(g, v3(p.x, p.y, 0), v3(cosf(a) * 10, sinf(a) * 10, 0), 0.6f, 0.25f, c1);
	} break;
	case 3: for (int b = 0; b < 5; b++) {                                    // Feuerwerk
		V2 at = v2(p.x + (game_randf(&g->rng) - 0.5f) * 6, p.y + 2 + game_randf(&g->rng) * 6);
		explode(g, at, bright[game_rand(&g->rng) % 6], bright[game_rand(&g->rng) % 6], 22, 9);
	} break;
	case 4: for (int i = 0; i < 110; i++)                                    // Konfetti
		spawnParticle(g, v3(p.x, p.y, (game_randf(&g->rng) - 0.5f) * 3), v3((game_randf(&g->rng) - 0.5f) * 16, 4 + game_randf(&g->rng) * 12, (game_randf(&g->rng) - 0.5f) * 10),
		              1.6f + game_randf(&g->rng), 0.17f, bright[game_rand(&g->rng) % 6]);
		break;
	}
	g->ball.hidden = 1;
	g->state = ST_GOAL;
	g->stateTimer = 3.0f;
}

void game_update(Game* g, float dt) {
	g->events = 0;
	g->gameTime += dt;
	if (g->shake > 0) g->shake = fmaxf(0, g->shake - dt);

	predictBall(g);
	for (int i = 0; i < g->ncars; i++) {
		Car* c = &g->cars[i];
		if (!c->human) botThink(g, c, dt);
		if (g->state == ST_COUNTDOWN || g->state == ST_END) {
			memset(&c->in, 0, sizeof(c->in));
		}
	}

	const int SUB = 2;
	for (int s = 0; s < SUB; s++) physicsStep(g, dt / SUB);

	// Boost laedt sich am Boden (und an Waenden) automatisch auf
	for (int i = 0; i < g->ncars; i++) {
		Car* c = &g->cars[i];
		if (c->grounded && !c->boosting && c->boost < 100) {
			c->boost = fminf(100, c->boost + 45.0f * dt);
			if (c->human && c->boost >= 100) g->events |= EV_PAD;
		}
	}
	for (int i = 0; i < g->ncars; i++) {
		Car* c = &g->cars[i];
		if (c->boosting) {
			V2 f = car_forward(c);
			V2 back = v2mad(c->pos, f, -CAR_HL - 0.2f);
			for (int k = 0; k < 2; k++) {
				float zz = (game_randf(&g->rng) - 0.5f) * 0.6f;
				spawnParticle(g, v3(back.x, back.y, zz),
				              v3(-f.x * 6 + c->vel.x * 0.3f + (game_randf(&g->rng) - 0.5f) * 2,
				                 -f.y * 6 + c->vel.y * 0.3f + (game_randf(&g->rng) - 0.5f) * 2, 0),
				              0.35f, 0.22f, trailColors[c->style.trail % NUM_TRAILS]);
			}
		}
	}
	updateParticles(g, dt);
	if (g->calloutTimer > 0) g->calloutTimer -= dt;
	if (!g->ball.shot && !g->ball.hidden && v2len(g->ball.vel) > 24 && (game_rand(&g->rng) & 1)) // Tempo-Spur
		spawnParticle(g, v3(g->ball.pos.x, g->ball.pos.y, (game_randf(&g->rng) - 0.5f) * 1.2f), v3(0, 0, 0), 0.3f, 0.35f, 0xDDE8FF);
	if (g->ball.shot) {
		static const unsigned shotCol[5] = { 0, 0xC77DFF, 0xFFC93C, 0xFF5A3C, 0x6FF2FF };
		if (v2len(g->ball.vel) < 15 || g->ball.hidden) g->ball.shot = SHOT_NONE;
		else for (int k = 0; k < 2; k++)
			spawnParticle(g, v3(g->ball.pos.x + (game_randf(&g->rng) - 0.5f) * 1.6f, g->ball.pos.y + (game_randf(&g->rng) - 0.5f) * 1.6f, (game_randf(&g->rng) - 0.5f) * 1.6f),
			              v3(-g->ball.vel.x * 0.1f, -g->ball.vel.y * 0.1f, 0), 0.45f, 0.3f, shotCol[g->ball.shot]);
	}

	switch (g->state) {
	case ST_COUNTDOWN: {
		g->stateTimer -= dt;
		int cnt = (int)ceilf(g->stateTimer);
		if (cnt != g->lastCount && cnt > 0) { g->lastCount = cnt; g->events |= EV_BEEP; }
		if (g->stateTimer <= 0) { g->state = ST_PLAY; g->events |= EV_GO; g->stateTimer = 0; }
	} break;
	case ST_PLAY: {
		if (g->stateTimer < 1) g->stateTimer += dt;
		if (g->overtime) g->timeLeft += dt;
		else {
			g->timeLeft -= dt;
			if (g->timeLeft <= 0) {
				g->timeLeft = 0;
				if (g->score[0] == g->score[1]) { g->overtime = 1; }
				else { g->state = ST_END; g->events |= EV_END; break; }
			}
		}
		float W = g->map.W;
		if (g->ball.pos.x > W + BALL_R * 0.9f) scoreGoal(g, 0);
		else if (g->ball.pos.x < -W - BALL_R * 0.9f) scoreGoal(g, 1);
	} break;
	case ST_GOAL:
		g->stateTimer -= dt;
		if (g->stateTimer <= 0) {
			if (g->overtime || (g->timeLeft <= 0 && g->score[0] != g->score[1])) {
				g->state = ST_END; g->events |= EV_END;
			} else game_kickoff(g);
		}
		break;
	case ST_END:
		break;
	}
}
