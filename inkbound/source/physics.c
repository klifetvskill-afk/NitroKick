/* physics.c - Physics Engine implementation */
#include "physics.h"
#include "collision.h"

World g_world;

void world_clear(float w, float h) {
	memset(&g_world, 0, sizeof(g_world));
	g_world.gravity = 0.34f;
	g_world.width = w; g_world.height = h;
	g_world.killY = h + 40;
}

int world_add(float x, float y, float w, float h, int flags, int style) {
	if (g_world.n >= MAX_SOLIDS) return -1;
	Solid* s = &g_world.s[g_world.n];
	memset(s, 0, sizeof(*s));
	s->x = s->bx = x; s->y = s->by = y; s->w = w; s->h = h;
	s->flags = flags; s->style = style;
	return g_world.n++;
}

int world_add_mover(float x, float y, float w, float h, int flags, int style, float rx, float ry, float speed, float phase) {
	int i = world_add(x, y, w, h, flags | SF_MOVING, style);
	if (i >= 0) { Solid* s = &g_world.s[i]; s->rangeX = rx; s->rangeY = ry; s->speed = speed; s->phase = phase; }
	return i;
}

void world_update(void) {
	g_world.frame++;
	for (int i = 0; i < g_world.n; i++) {
		Solid* s = &g_world.s[i];
		s->dx = s->dy = 0;
		if (s->flags & SF_DEAD) continue;
		if (s->flags & SF_MOVING) {
			float t = g_world.frame * s->speed + s->phase;
			float nx = s->bx + sinf(t) * s->rangeX, ny = s->by + sinf(t) * s->rangeY;
			s->dx = nx - s->x; s->dy = ny - s->y;
			s->x = nx; s->y = ny;
		}
		if ((s->flags & SF_CRUMBLE) && s->timer > 0) {
			s->timer++;
			if (s->timer > 40) { s->dy = (s->timer - 40) * 0.25f; s->y += s->dy; }
			if (s->timer > 110) { s->flags |= SF_DEAD; }
		}
		if ((s->flags & SF_CRUMBLE) && (s->flags & SF_DEAD)) {
			/* respawn after a while */
			if (++s->timer > 300) { s->flags &= ~SF_DEAD; s->timer = 0; s->x = s->bx; s->y = s->by; }
		}
	}
}

static int blocks(const Solid* s) { return !(s->flags & (SF_DEAD | SF_SECRET | SF_HAZARD)) && (s->flags & (SF_SOLID | SF_ONEWAY)); }

void body_move(Body* b) {
	/* ride the platform we stood on last frame */
	if (b->onGround && b->ground >= 0 && b->ground < g_world.n) {
		Solid* g = &g_world.s[b->ground];
		b->x += g->dx; b->y += g->dy;
	}
	if (b->dropThrough > 0) b->dropThrough--;
	b->hitWall = b->hitCeil = 0;
	float hw = b->w * 0.5f;

	/* --- X axis --- */
	b->x += b->vx;
	for (int i = 0; i < g_world.n; i++) {
		Solid* s = &g_world.s[i];
		if (!blocks(s) || !(s->flags & SF_SOLID)) continue;
		if (!aabb_overlap(b->x - hw, b->y - b->h, b->w, b->h - 0.01f, s->x, s->y, s->w, s->h)) continue;
		if (b->x < s->x + s->w * 0.5f) b->x = s->x - hw; else b->x = s->x + s->w + hw;
		b->hitWall = 1; b->vx = 0;
	}
	if (b->x < hw) { b->x = hw; b->hitWall = 1; }
	if (b->x > g_world.width - hw) { b->x = g_world.width - hw; b->hitWall = 1; }

	/* --- Y axis --- */
	float oldBottom = b->y;
	b->y += b->vy;
	b->onGround = 0; b->ground = -1;
	for (int i = 0; i < g_world.n; i++) {
		Solid* s = &g_world.s[i];
		if (!blocks(s)) continue;
		if (!aabb_overlap(b->x - hw, b->y - b->h, b->w, b->h, s->x, s->y, s->w, s->h)) continue;
		if (s->flags & SF_ONEWAY) {
			/* only land from above */
			if (b->vy >= 0 && oldBottom - s->dy <= s->y + 1.5f && !b->dropThrough) {
				b->y = s->y; b->vy = 0; b->onGround = 1; b->ground = i;
			}
			continue;
		}
		if (b->vy >= 0 && oldBottom - s->dy <= s->y + 4) {
			b->y = s->y; b->vy = 0; b->onGround = 1; b->ground = i;
		} else if (b->vy < 0) {
			b->y = s->y + s->h + b->h; b->vy = 0; b->hitCeil = 1;
		}
	}
	/* crumble trigger */
	if (b->onGround && (g_world.s[b->ground].flags & SF_CRUMBLE) && g_world.s[b->ground].timer == 0) g_world.s[b->ground].timer = 1;
}

int world_touch_flags(float x, float y, float w, float h, int flags) {
	for (int i = 0; i < g_world.n; i++) {
		Solid* s = &g_world.s[i];
		if ((s->flags & SF_DEAD) || !(s->flags & flags)) continue;
		if (aabb_overlap(x, y, w, h, s->x, s->y, s->w, s->h)) return i;
	}
	return -1;
}

int world_point_solid(float x, float y) {
	for (int i = 0; i < g_world.n; i++) {
		Solid* s = &g_world.s[i];
		if (!blocks(s)) continue;
		if (x >= s->x && x <= s->x + s->w && y >= s->y && y <= s->y + s->h) return 1;
	}
	return 0;
}

float world_ground_below(float x, float y) {
	float best = 1e9f;
	for (int i = 0; i < g_world.n; i++) {
		Solid* s = &g_world.s[i];
		if (!blocks(s)) continue;
		if (x >= s->x && x <= s->x + s->w && s->y >= y - 0.5f && s->y < best) best = s->y;
	}
	return best;
}
