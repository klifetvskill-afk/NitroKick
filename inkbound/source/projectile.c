/* projectile.c - Projectile System implementation (see projectile.h) */
#include "projectile.h"
#include "game.h"
#include "player.h"
#include "particles.h"
#include "audio.h"

Shot g_shots[MAX_SHOTS];
Bullet g_bullets[MAX_BULLETS];
Hazard g_hz[MAX_HAZARDS];
int g_hzCount;
Hurt g_hurt[MAX_HURT];
int g_hurtCount;
int g_bulletsFrozen;
void (*g_onDamage)(Owner own, int idx, float dmg, float x, float y);

void proj_clear(void) {
	memset(g_shots, 0, sizeof(g_shots));
	memset(g_bullets, 0, sizeof(g_bullets));
	g_hzCount = g_hurtCount = 0;
	g_bulletsFrozen = 0;
}

Shot* shot_spawn(ShotType t, float x, float y, float vx, float vy, float dmg) {
	for (int i = 0; i < MAX_SHOTS; i++) {
		Shot* s = &g_shots[i];
		if (s->active) continue;
		memset(s, 0, sizeof(*s));
		s->active = 1; s->type = t; s->x = s->ox = x; s->y = s->oy = y; s->vx = vx; s->vy = vy; s->dmg = dmg;
		s->r = 4; s->life = 60;
		return s;
	}
	return NULL;
}

Bullet* bullet_spawn(int kind, float x, float y, float vx, float vy, int flags) {
	for (int i = 0; i < MAX_BULLETS; i++) {
		Bullet* b = &g_bullets[i];
		if (b->active) continue;
		memset(b, 0, sizeof(*b));
		b->active = 1; b->kind = kind; b->x = x; b->y = y; b->vx = vx; b->vy = vy; b->flags = flags;
		b->r = 5; b->life = 600; b->color = C_RED;
		if (flags & BF_PARRY) b->color = C_PINK;
		return b;
	}
	return NULL;
}

Bullet* bullet_aimed(int kind, float x, float y, float speed, int flags) {
	float dx = player_cx() - x, dy = player_cy() - y, l = sqrtf(dx * dx + dy * dy);
	if (l < 1) l = 1;
	return bullet_spawn(kind, x, y, dx / l * speed, dy / l * speed, flags);
}

static void explode_bullet(Bullet* b);

void bullet_kill(Bullet* b, int effect) {
	if (!b->active) return;
	b->active = 0;
	if (effect) {
		part_burst(PT_INK, b->x, b->y, 5, 2.0f, 1.6f, b->color);
		part_spawn(PT_SMOKE, b->x, b->y, 0, -0.2f, 18, b->r * 0.8f, C_CREAM);
	}
}

void bullets_clear(int effect) {
	for (int i = 0; i < MAX_BULLETS; i++) if (g_bullets[i].active) bullet_kill(&g_bullets[i], effect);
}

void hz_clear(void) { g_hzCount = 0; }
void hz_rect(float x, float y, float w, float h) {
	if (g_hzCount >= MAX_HAZARDS) return;
	Hazard* z = &g_hz[g_hzCount++]; z->circle = 0; z->x = x; z->y = y; z->w = w; z->h = h;
}
void hz_circle(float x, float y, float r) {
	if (g_hzCount >= MAX_HAZARDS) return;
	Hazard* z = &g_hz[g_hzCount++]; z->circle = 1; z->x = x; z->y = y; z->r = r;
}
void hurt_clear(void) { g_hurtCount = 0; }
void hurt_circle(float x, float y, float r, Owner own, int idx) {
	if (g_hurtCount >= MAX_HURT) return;
	Hurt* h = &g_hurt[g_hurtCount++]; h->circle = 1; h->x = x; h->y = y; h->r = r; h->own = own; h->idx = idx;
}
void hurt_rect(float x, float y, float w, float h, Owner own, int idx) {
	if (g_hurtCount >= MAX_HURT) return;
	Hurt* t = &g_hurt[g_hurtCount++]; t->circle = 0; t->x = x; t->y = y; t->w = w; t->h = h; t->own = own; t->idx = idx;
}

/* returns 1 if the shot (circle) touches any hurtbox; applies damage */
static int shot_hits(Shot* s) {
	int hit = 0;
	for (int i = 0; i < g_hurtCount; i++) {
		Hurt* h = &g_hurt[i];
		int o = h->circle ? circle_overlap(s->x, s->y, s->r, h->x, h->y, h->r) : circle_aabb(s->x, s->y, s->r, h->x, h->y, h->w, h->h);
		if (!o) continue;
		if (g_onDamage) g_onDamage(h->own, h->idx, s->dmg, s->x, s->y);
		hit = 1;
		if (!s->pierce) break;
	}
	/* shootable bullets */
	for (int i = 0; i < MAX_BULLETS; i++) {
		Bullet* b = &g_bullets[i];
		if (!b->active || !(b->flags & BF_SHOOTABLE)) continue;
		if (!circle_overlap(s->x, s->y, s->r, b->x, b->y, b->r)) continue;
		b->hp -= s->dmg;
		hit = 1;
		if (b->hp <= 0) {
			if (b->kind == BK_TIMEBOMB || b->kind == BK_SOAPBOMB) explode_bullet(b);
			bullet_kill(b, 1);
			audio_sfx(SFX_POP, 0.6f);
			player_add_energy(6);
		}
		if (!s->pierce) break;
	}
	return hit;
}

static void shot_impact_fx(Shot* s) {
	int big = s->type >= SH_EX_QUILL;
	part_burst(PT_INK, s->x, s->y, big ? 8 : 3, big ? 3.0f : 1.6f, big ? 2.4f : 1.4f, C_NAVY);
	part_spawn(PT_FLASH, s->x, s->y, 0, 0, 6, big ? 10 : 5, C_WHITE);
}

/* deactivate a shot; the Splatter EX bursts into droplets */
static void shot_die(Shot* s) {
	s->active = 0;
	if (s->type == SH_EX_SPLAT) {
		for (int k = 0; k < 8; k++) {
			float a = TAU_F * k / 8;
			Shot* o = shot_spawn(SH_SPLAT, s->x, s->y, cosf(a) * 5, sinf(a) * 5, 3.0f);
			if (o) { o->r = 3; o->life = 16; }
		}
		part_spawn(PT_RING, s->x, s->y, 0, 0, 14, 20, C_NAVY);
	}
}

static void update_shots(void) {
	float cl = G.camX - 40, cr = G.camX + TOP_W + 40, ct = G.camY - 60, cb = G.camY + TOP_H + 40;
	for (int i = 0; i < MAX_SHOTS; i++) {
		Shot* s = &g_shots[i];
		if (!s->active) continue;
		s->t++;
		if (s->hitCd > 0) s->hitCd--;
		switch (s->type) {
		case SH_NIB: case SH_EX_NIB: {
			/* boomerang: decelerate, then home back to the player */
			float turn = s->t > 18 ? 1 : 0;
			if (turn) {
				float dx = player_cx() - s->x, dy = player_cy() - s->y, l = sqrtf(dx * dx + dy * dy);
				if (l < 10 && s->t > 26) { s->active = 0; continue; }
				float sp = s->type == SH_EX_NIB ? 4.8f : 5.2f;
				s->vx = lerpf(s->vx, dx / (l + 0.1f) * sp, 0.12f);
				s->vy = lerpf(s->vy, dy / (l + 0.1f) * sp, 0.12f);
			} else { s->vx *= 0.93f; s->vy *= 0.93f; }
		} break;
		case SH_SPLAT: s->vx *= 0.97f; s->vy *= 0.97f; break;
		case SH_BOMB: case SH_EX_BOMB: s->vy += s->type == SH_EX_BOMB ? 0.0f : 0.05f; break;
		case SH_EX_SPLAT: s->vx *= 0.985f; break;
		case SH_SUPER: if ((s->t & 3) == 0) part_spawn(PT_INK, s->x - s->vx * 3 + frange(-20, 20), s->y + frange(-40, 40), -s->vx * 0.4f, frange(-2, 0), 20, 3, C_NAVY); break;
		default: break;
		}
		s->x += s->vx; s->y += s->vy;
		if (--s->life <= 0 || s->x < cl || s->x > cr || s->y < ct || s->y > cb) {
			if (s->type == SH_BOMB && s->charge > 0.99f) shot_impact_fx(s);
			shot_die(s); continue;
		}
		/* solid walls stop normal shots */
		if (s->type != SH_SUPER && s->type != SH_NIB && s->type != SH_EX_NIB && world_point_solid(s->x, s->y)) {
			shot_impact_fx(s); shot_die(s); continue;
		}
		if (s->hitCd > 0) continue;
		if (shot_hits(s)) {
			shot_impact_fx(s);
			if (s->hitEvery > 0) s->hitCd = s->hitEvery;
			else shot_die(s);
		}
	}
}

/* ---- bullets ---- */
static void explode_bullet(Bullet* b) {
	cam_shake(3);
	audio_sfx(SFX_EXPLODE, 0.7f);
	part_burst(PT_SMOKE, b->x, b->y, 8, 2.2f, 6, C_CREAM);
	part_spawn(PT_RING, b->x, b->y, 0, 0, 16, 30, C_INK);
	switch (b->kind) {
	case BK_TIMEBOMB: {
		int n = (int)diff_mul(6, 8, 10);
		for (int k = 0; k < n; k++) { float a = TAU_F * k / n + 0.3f; Bullet* o = bullet_spawn(BK_SPARKBALL, b->x, b->y - 4, cosf(a) * 2.2f, sinf(a) * 2.2f, 0); if (o) { o->r = 4; o->life = 120; } }
	} break;
	case BK_SOAPBOMB:
		for (int k = -1; k <= 1; k += 2) { Bullet* o = bullet_spawn(BK_FOAM, b->x, FLOOR_Y - 8, k * 2.0f, 0, BF_NOCULL); if (o) { o->r = 9; o->life = 140; } }
		break;
	case BK_FRUIT:
		for (int k = 0; k < 5; k++) bullet_spawn(BK_SEED, b->x, b->y - 4, frange(-2.5f, 2.5f), frange(-4.5f, -2.5f), BF_GRAVITY | BF_FLOORKILL);
		break;
	default: break;
	}
}

static void update_bullets(void) {
	float cl = G.camX - 60, cr = G.camX + TOP_W + 60, ct = G.camY - 120, cb = G.camY + TOP_H + 60;
	for (int i = 0; i < MAX_BULLETS; i++) {
		Bullet* b = &g_bullets[i];
		if (!b->active) continue;
		if (g_bulletsFrozen && !(b->flags & BF_FROZEN)) b->flags |= BF_FROZEN;
		if (b->flags & BF_FROZEN) { if (!g_bulletsFrozen) b->flags &= ~BF_FROZEN; else { b->t++; continue; } }
		b->t++;
		b->vx += b->ax; b->vy += b->ay;
		if (b->flags & BF_GRAVITY) b->vy += 0.18f;
		if (b->flags & BF_HOMING) {
			float dx = player_cx() - b->x, dy = player_cy() - b->y, l = sqrtf(dx * dx + dy * dy) + 0.01f;
			float sp = sqrtf(b->vx * b->vx + b->vy * b->vy);
			float turn = b->p[0] > 0 ? b->p[0] : 0.04f;
			b->vx = lerpf(b->vx, dx / l * sp, turn); b->vy = lerpf(b->vy, dy / l * sp, turn);
		}
		/* kind specific motion */
		switch (b->kind) {
		case BK_BUBBLE: b->y += sinf(b->t * 0.08f + b->p[1]) * 0.5f; if (b->ay != 0 && b->t >= 60) { b->ay = 0; b->vy = 0; } break;
		case BK_SPORE: b->vx *= 0.985f; b->vy *= 0.985f; if (b->r < b->p[0]) b->r += 0.08f; break;
		case BK_DOVE: case BK_BIRD: b->y += sinf(b->t * 0.25f) * 0.6f; break;
		case BK_TIMEBOMB:
			if (b->t > (int)b->p[0]) { explode_bullet(b); b->active = 0; continue; }
			if ((b->t % 60) == 0) audio_sfx(SFX_TICK, 0.5f);
			break;
		default: break;
		}
		b->x += b->vx; b->y += b->vy; b->rot += b->vrot;
		/* floor interaction */
		if (b->flags & (BF_GRAVITY | BF_ROLL | BF_FLOORKILL)) {
			float fy = world_ground_below(b->x, b->y - b->r - 6);
			if (b->y + b->r >= fy && b->vy >= 0) {
				if (b->kind == BK_SOAPBOMB || b->kind == BK_FRUIT) { explode_bullet(b); b->active = 0; continue; }
				if (b->flags & BF_FLOORKILL) { bullet_kill(b, 1); continue; }
				b->y = fy - b->r;
				if (b->flags & BF_BOUNCE) b->vy = -fabsf(b->vy) * (b->p[2] > 0 ? b->p[2] : 0.7f);
				else b->vy = 0;
				if (b->flags & BF_ROLL) b->vrot = b->vx / b->r;
			}
		}
		if (--b->life <= 0) { bullet_kill(b, 1); continue; }
		if (!(b->flags & BF_NOCULL) && (b->x < cl || b->x > cr || b->y < ct || b->y > cb)) { b->active = 0; continue; }
		if ((b->flags & BF_NOCULL) && (b->x < G.camX - 200 || b->x > G.camX + TOP_W + 200)) { b->active = 0; continue; }
	}
}

void proj_update(void) {
	update_shots();
	update_bullets();
}

/* ---------------- drawing ---------------- */
void proj_draw_shots(void) {
	for (int i = 0; i < MAX_SHOTS; i++) {
		Shot* s = &g_shots[i];
		if (!s->active) continue;
		float ang = atan2f(s->vy, s->vx);
		ink_push(); ink_translate(s->x, s->y);
		switch (s->type) {
		case SH_QUILL:
			ink_rotate(ang);
			ink_ellipse(-3, 0, 7, 2.8f, C_NAVY, 1.0f);
			ink_ellipse(1, 0, 3.5f, 3.2f, C_BLUE, 0.8f);
			ink_dot(0, -1, 1.1f, C_WHITE);
			break;
		case SH_SPLAT:
			ink_circle(0, 0, s->r, C_NAVY, 0.8f); ink_dot(-1, -1, 1, C_WHITE); break;
		case SH_NIB: case SH_EX_NIB: {
			float sc = s->type == SH_EX_NIB ? 2.0f : 1.0f;
			ink_scale(sc, sc); ink_rotate(s->t * 0.45f);
			ink_tri(-6, -4, 7, 0, -6, 4, C_MUSTARD, 1.0f);
			ink_line(-3, 0, 5, 0, 0.8f, C_INK);
			ink_dot(-3, 0, 1.2f, C_INK);
		} break;
		case SH_BOMB: {
			float r = s->r;
			ink_circle(0, 0, r, C_NAVY, 1.2f);
			ink_shine(-r * 0.35f, -r * 0.35f, r * 0.3f);
			if (s->charge > 0.99f) ink_ring(0, 0, r + 2 + sinf(s->t * 0.5f) * 1.5f, 1.2f, col_alpha(C_MUSTARD, 0.9f));
		} break;
		case SH_EX_QUILL:
			ink_rotate(ang);
			ink_ellipse(-8, 0, 16, 6, C_NAVY, 1.6f);
			ink_ellipse(4, 0, 7, 7, C_BLUE, 1.2f);
			ink_eye(5, -1, 2.5f, 3, 1, 0, 0.3f);
			break;
		case SH_EX_SPLAT:
			ink_rotate(s->t * 0.2f);
			ink_circle(0, 0, s->r, C_NAVY, 1.4f);
			for (int k = 0; k < 5; k++) { float a = TAU_F * k / 5; ink_dot(cosf(a) * s->r, sinf(a) * s->r, s->r * 0.35f, C_NAVY); }
			ink_shine(-3, -3, 2);
			break;
		case SH_EX_BOMB:
			ink_rotate(s->t * 0.1f);
			ink_circle(0, 0, s->r, C_NAVY, 1.8f);
			ink_star(0, 0, s->r * 0.7f, s->t * 0.1f, C_MUSTARD, 1.0f);
			break;
		case SH_SUPER: {
			/* giant rolling ink wave */
			float w = sinf(s->t * 0.4f) * 3;
			float face = s->vx >= 0 ? 1.0f : -1.0f;
			float sz = s->charge > 0.1f ? s->charge : 1.0f;
			ink_translate(0, (1 - sz) * 50);
			ink_scale(face * sz, sz);
			float pts[12] = { -40, 60, -40, -10 + w, -10, -55, 20, -48 + w, 34, -25, 28, 60 };
			ink_poly(pts, 6, C_NAVY, 2.5f);
			ink_ellipse(14, -38, 12, 8, C_BLUE, 0);
			ink_eye(4, -20, 7, 9, 1, 0, 0.2f);
			ink_eye(20, -20, 7, 9, 1, 0, 0.2f);
			ink_ellipse(12, 6, 12, 8, C_INK, 0);
			ink_ellipse(12, 9, 8, 4, C_RED, 0);
		} break;
		}
		ink_pop();
	}
}

void bullet_draw_one(const Bullet* b) {
	uint32_t c = b->color;
	int parry = (b->flags & BF_PARRY) != 0;
	float fake = (b->flags & BF_FAKE) ? 0.45f : 1.0f;
	if (parry) c = C_PINK;
	c = col_alpha(c, fake);
	ink_push(); ink_translate(b->x, b->y);
	switch (b->kind) {
	case BK_BALL: case BK_SPARKBALL:
		ink_circle(0, 0, b->r, c, 1.2f); ink_shine(-b->r * 0.3f, -b->r * 0.35f, b->r * 0.3f); break;
	case BK_BUBBLE:
		ink_circle(0, 0, b->r, col_alpha(parry ? C_PINK : HEXC(0xbfe1ea), 0.85f * fake), 1.2f);
		ink_ellipse(-b->r * 0.35f, -b->r * 0.4f, b->r * 0.3f, b->r * 0.2f, col_alpha(C_WHITE, fake), 0);
		ink_dot(b->r * 0.4f, b->r * 0.3f, b->r * 0.12f, col_alpha(C_WHITE, fake));
		break;
	case BK_SOAPBOMB:
		ink_rotate(b->rot);
		ink_rect(-b->r, -b->r * 0.6f, b->r * 2, b->r * 1.2f, parry ? C_PINK : HEXC(0x9fd3c7), 1.4f);
		ink_line(-b->r * 0.6f, 0, b->r * 0.6f, 0, 1, C_INK);
		ink_dot(0, -b->r * 0.9f, 2 + (b->t / 4 % 2), C_MUSTARD);
		break;
	case BK_FOAM: {
		float w = sinf(b->t * 0.3f);
		ink_circle(-6, 2, b->r * 0.8f + w, C_WHITE, 1.3f);
		ink_circle(5, 0, b->r + w * 0.5f, C_WHITE, 1.3f);
		ink_circle(0, -5, b->r * 0.7f, C_WHITE, 1.3f);
	} break;
	case BK_DUCK:
		ink_scale(b->vx < 0 ? -1.0f : 1.0f, 1);
		ink_ellipse(0, 2, 9, 6, parry ? C_PINK : C_MUSTARD, 1.3f);
		ink_circle(5, -5, 5, parry ? C_PINK : C_MUSTARD, 1.3f);
		ink_tri(9, -6, 14, -4, 9, -2, C_ORANGE, 0.8f);
		ink_dot(6, -6, 1.2f, C_INK);
		if ((b->t / 3) % 2) ink_ellipse(-10, 4, 4, 1.5f, col_alpha(C_CREAM, 0.7f), 0);
		break;
	case BK_DROP:
		ink_ellipse(0, 1, b->r * 0.8f, b->r, col_alpha(parry ? C_PINK : HEXC(0x9fd3e0), fake), 1.0f);
		ink_tri(-b->r * 0.6f, -b->r * 0.3f, 0, -b->r * 1.8f, b->r * 0.6f, -b->r * 0.3f, col_alpha(parry ? C_PINK : HEXC(0x9fd3e0), fake), 0);
		break;
	case BK_BUTTON:
		ink_rotate(b->rot);
		ink_circle(0, 0, b->r, c, 1.3f);
		ink_dot(-1.5f, -1.5f, 1, C_INK); ink_dot(1.5f, -1.5f, 1, C_INK); ink_dot(-1.5f, 1.5f, 1, C_INK); ink_dot(1.5f, 1.5f, 1, C_INK);
		break;
	case BK_NEEDLE:
		ink_rotate(atan2f(b->vy, b->vx));
		ink_limb(-9, 0, 9, 0, 3, 1, C_GREY, 1.0f);
		ink_dot(-7, 0, 1, C_CREAM);
		break;
	case BK_PUPPET: {
		/* tiny wooden puppet soldier */
		float sw = sinf(b->t * 0.3f) * 3;
		ink_limb(-2, 4, -3 - sw, 11, 2, 2, C_BROWN, 1.0f);
		ink_limb(2, 4, 3 + sw, 11, 2, 2, C_BROWN, 1.0f);
		ink_ellipse(0, 0, 5, 6, parry ? C_PINK : C_RED, 1.2f);
		ink_circle(0, -8, 4.5f, HEXC(0xe6c79a), 1.2f);
		ink_dot(-1.5f, -8.5f, 0.9f, C_INK); ink_dot(1.5f, -8.5f, 0.9f, C_INK);
		ink_rect(-3.5f, -15, 7, 4, C_NAVY, 1);
	} break;
	case BK_GEAR:
		ink_gear(0, 0, b->r * 0.78f, 8, b->rot, parry ? C_PINK : HEXC(0xb08d57)); break;
	case BK_BIRD: {
		float flap = sinf(b->t * 0.6f) * 5;
		ink_scale(b->vx < 0 ? -1.0f : 1.0f, 1);
		ink_tri(-2, -1, -9, -6 - flap, -6, 2, C_GREY, 1.0f);
		ink_ellipse(0, 0, 7, 4.5f, parry ? C_PINK : HEXC(0xa2876a), 1.2f);
		ink_circle(6, -3, 3.5f, parry ? C_PINK : HEXC(0xa2876a), 1.1f);
		ink_tri(8, -4, 13, -2, 8, -1, C_MUSTARD, 0.8f);
		ink_dot(7, -4, 1, C_INK);
		ink_gear(-3, 1, 2.2f, 5, b->t * 0.3f, C_MUSTARD);
	} break;
	case BK_TIMEBOMB: {
		int left = (int)((b->p[0] - b->t) / 60) + 1;
		float pulse = (b->p[0] - b->t) < 60 ? sinf(b->t * 0.8f) * 1.5f : 0;
		ink_circle(0, 0, b->r + pulse, parry ? C_PINK : C_INK, 1.0f);
		ink_circle(0, 0, b->r * 0.72f, C_CREAM, 0);
		ink_line(0, 0, sinf(b->t * 0.1f) * b->r * 0.6f, -cosf(b->t * 0.1f) * b->r * 0.6f, 1.2f, C_RED);
		ink_rect(-2, -b->r - 4, 4, 4, C_MUSTARD, 1);
		char buf[4]; buf[0] = (char)('0' + clampi(left, 0, 9)); buf[1] = 0;
		float sx, sy; ink_apply(0, b->r + 5, &sx, &sy);
		gfx_text(sx, sy, 9, C_RED, ALIGN_CENTER, buf);
	} break;
	case BK_SPRING:
		ink_rotate(b->rot);
		for (int k = -2; k <= 2; k++) ink_ellipse(0, k * 2.5f, b->r, 1.6f, C_GREY, 0.8f);
		break;
	case BK_SEED:
		ink_rotate(atan2f(b->vy, b->vx));
		ink_ellipse(0, 0, b->r * 1.2f, b->r * 0.7f, parry ? C_PINK : HEXC(0x7c6a2a), 1.0f); break;
	case BK_SPORE: {
		float a = clampf(b->life / 40.0f, 0, 1);
		ink_circle(0, 0, b->r, col_alpha(parry ? C_PINK : HEXC(0x9bb04a), 0.55f * a), 0);
		ink_circle(b->r * 0.3f, -b->r * 0.2f, b->r * 0.6f, col_alpha(parry ? C_PINK : HEXC(0xb6c95a), 0.6f * a), 0);
		ink_dot(-b->r * 0.3f, b->r * 0.2f, b->r * 0.2f, col_alpha(C_INK, 0.4f * a));
	} break;
	case BK_FRUIT:
		ink_rotate(b->rot);
		ink_circle(0, 0, b->r, parry ? C_PINK : HEXC(0x8b5a2b), 1.3f);
		ink_dot(-b->r * 0.3f, -b->r * 0.1f, b->r * 0.25f, HEXC(0x5a3a18));
		ink_limb(0, -b->r, 2, -b->r - 4, 2, 1.5f, C_GREEN, 0.8f);
		break;
	case BK_THORN:
		ink_rotate(atan2f(b->vy, b->vx));
		ink_tri(-6, -3, 7, 0, -6, 3, parry ? C_PINK : C_GREEN, 1.0f); break;
	case BK_CARD:
		ink_rotate(b->rot);
		if (b->r > 6) { float cs = b->r / 6.0f; ink_scale(cs, cs); }
		ink_rect(-4.5f, -6.5f, 9, 13, col_alpha(parry ? C_PINK : C_WHITE, fake), 1.1f);
		if (!parry) { ink_dot(0, 0, 2, col_alpha((b->t / 30) % 2 ? C_RED : C_INK, fake)); }
		break;
	case BK_DOVE: {
		float flap = sinf(b->t * 0.5f) * 5;
		ink_scale(b->vx < 0 ? -1.0f : 1.0f, 1);
		ink_ellipse(0, 0, 8, 4.5f, col_alpha(parry ? C_PINK : C_WHITE, fake), 1.2f);
		ink_tri(-1, -2, -6, -9 - flap, 4, -2, col_alpha(parry ? C_PINK : C_WHITE, fake), 1.0f);
		ink_circle(7, -3, 3, col_alpha(parry ? C_PINK : C_WHITE, fake), 1.0f);
		ink_dot(8, -4, 0.9f, C_INK);
	} break;
	case BK_RABBIT:
		ink_scale(b->vx < 0 ? -1.0f : 1.0f, 1);
		ink_ellipse(0, 0, 8, 6, col_alpha(parry ? C_PINK : C_WHITE, fake), 1.2f);
		ink_circle(6, -5, 4.5f, col_alpha(parry ? C_PINK : C_WHITE, fake), 1.2f);
		ink_ellipse(5, -13, 1.8f, 5, col_alpha(parry ? C_PINK : C_WHITE, fake), 1.0f);
		ink_ellipse(8, -12, 1.8f, 5, col_alpha(parry ? C_PINK : C_WHITE, fake), 1.0f);
		ink_dot(8, -6, 1, C_INK); ink_dot(10.5f, -4, 1, C_PINK);
		break;
	case BK_STAR: ink_star(0, 0, b->r * 1.3f, b->t * 0.15f, col_alpha(parry ? C_PINK : C_MUSTARD, fake), 1.1f); break;
	case BK_ACORN:
		ink_rotate(b->rot);
		ink_ellipse(0, 1.5f, b->r * 0.85f, b->r, parry ? C_PINK : HEXC(0xa86b32), 1.2f);
		ink_ellipse(0, -b->r * 0.45f, b->r, b->r * 0.5f, HEXC(0x6b4a24), 1.1f);
		break;
	case BK_BRICK:
		ink_rotate(b->rot);
		ink_rect(-6, -3.5f, 12, 7, parry ? C_PINK : HEXC(0xa24f36), 1.2f);
		ink_line(-1, -3, -1, 3, 0.8f, C_INK);
		break;
	case BK_FLAME: {
		float f = sinf(b->t * 0.6f) * 1.5f;
		ink_ellipse(0, 1, b->r, b->r, parry ? C_PINK : C_ORANGE, 1.0f);
		ink_tri(-b->r, 0, 0, -b->r * 2.2f - f, b->r, 0, parry ? C_PINK : C_ORANGE, 0);
		ink_ellipse(0, 1, b->r * 0.5f, b->r * 0.6f, C_MUSTARD, 0);
	} break;
	case BK_WAX:
		ink_ellipse(0, 0, b->r * 0.8f, b->r * 1.1f, parry ? C_PINK : HEXC(0xf3e2b3), 1.1f); break;
	case BK_NOTE:
		ink_ellipse(-2, 3, 3.5f, 2.6f, parry ? C_PINK : C_INK, 0.8f);
		ink_limb(1, 3, 1, -7, 1.3f, 1.3f, C_INK, 0);
		ink_limb(1, -7, 5, -4, 1.3f, 1.3f, C_INK, 0);
		break;
	default: ink_circle(0, 0, b->r, c, 1.0f); break;
	}
	ink_pop();
}

void proj_draw_bullets(void) {
	for (int i = 0; i < MAX_BULLETS; i++) if (g_bullets[i].active) bullet_draw_one(&g_bullets[i]);
}
