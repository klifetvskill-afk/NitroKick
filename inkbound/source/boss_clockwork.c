/*
 * boss_clockwork.c - Boss 3: PROFESSOR CLOCKWORK, "The Mad Horologist".
 * Arena: inside a clock tower, with three floating brass platforms.
 *  Phase 1 - rolling gears along the floor, cuckoo birds that home in.
 *  Phase 2 - a giant pendulum swings through the room; countdown time bombs.
 *  Phase 3 - TIME STOP: bullets freeze mid-air (sepia flash) and resume;
 *            the minute hand sweeps across the room.
 *  Death   - springs and cogs burst out, the clock face cracks, cuckoo!
 */
#include "boss.h"
#include "player.h"
#include "projectile.h"
#include "particles.h"
#include "audio.h"

enum { ST_IDLE, ST_GEARS, ST_BIRDS, ST_BOMBS, ST_STOP, ST_SWEEP };
#define P_PEND   p[0]   /* pendulum angle */
#define P_PENDA  p[1]   /* pendulum amplitude */
#define P_DOOR   p[2]
#define P_HAND   p[3]   /* minute hand angle */
#define P_STOPK  p[4]
#define P_ARM    p[5]
#define PIVOT_X 200.0f
#define PIVOT_Y -20.0f
#define PEND_L 190.0f

static void init(void) {
	B.x = 338; B.y = FLOOR_Y;
	world_add(40, 150, 64, 8, SF_ONEWAY, 2);
	world_add(168, 120, 64, 8, SF_ONEWAY, 2);
	world_add(260, 154, 50, 8, SF_ONEWAY, 2);
	B.P_HAND = -PI_F / 2;
	boss_set(ST_IDLE); B.timer = -30;
}

static float face_y(void) { return B.y - 90 + sinf(B.t * 0.08f) * 1.5f; }

static void gear_out(void) {
	Bullet* b = bullet_spawn(BK_GEAR, B.x - 40, face_y() + 30, -frange(2.0f, 2.8f) * boss_spd(), -2, BF_GRAVITY | BF_ROLL | BF_BOUNCE | BF_NOCULL);
	if (b) { b->r = 11 + irand(5); b->life = 400; b->p[2] = 0.45f; b->color = HEXC(0xb08d57); }
	audio_sfx(SFX_SPRING, 0.5f);
}

static void update(void) {
	B.P_DOOR *= 0.95f; B.P_ARM *= 0.9f;
	if (B.intro) return;
	if (B.dying) {
		g_bulletsFrozen = 0;
		B.P_STOPK = approachf(B.P_STOPK, 0, 0.1f);
		if (B.deathT % 9 == 0 && B.deathT < 120) { part_spawn(PT_DEBRIS, B.x + frange(-20, 20), face_y(), frange(-3, 3), frange(-5, -2), 60, 6, B.deathT & 8 ? C_MUSTARD : C_GREY); audio_sfx(SFX_SPRING, 0.5f); }
		boss_explosions(B.x, face_y(), 30, 30);
		B.P_PENDA *= 0.97f;
		return;
	}
	/* pendulum (phase 2+) */
	if (B.phase >= 2) {
		B.P_PENDA = approachf(B.P_PENDA, B.phase == 2 ? 1.0f : 0.75f, 0.01f);
		B.P_PEND = sinf(B.t * 0.022f * boss_spd()) * B.P_PENDA;
		float bx = PIVOT_X + sinf(B.P_PEND) * PEND_L, by = PIVOT_Y + cosf(B.P_PEND) * PEND_L;
		if (B.P_PENDA > 0.5f && !B.transition) hz_circle(bx, by, 17);
		if (fabsf(B.P_PEND) < 0.03f && B.P_PENDA > 0.5f) audio_sfx(SFX_TICK, 0.25f);
	}
	if (B.transition) { g_bulletsFrozen = 0; return; }
	B.timer++;
	float fy = face_y();
	boss_hurt(B.x, fy, 26);
	boss_hurt(B.x, fy + 50, 22);
	hz_rect(B.x - 22, fy - 20, 44, FLOOR_Y - fy + 20);

	switch (B.state) {
	case ST_IDLE:
		if (B.timer >= boss_cd(B.phase == 1 ? 55 : 50)) {
			int a = boss_pick(2);
			if (B.phase == 1) boss_set(a == 1 ? ST_GEARS : ST_BIRDS);
			else if (B.phase == 2) boss_set(a == 1 ? ST_BOMBS : (irand(2) ? ST_GEARS : ST_BIRDS));
			else boss_set(a == 1 ? ST_STOP : ST_SWEEP);
		}
		break;
	case ST_GEARS: {
		int n = B.phase == 1 ? (int)diff_mul(2, 3, 4) : 2;
		B.P_ARM = 1;
		if (B.timer >= 20 && (B.timer - 20) % boss_cd(34) == 0 && B.count < n) { gear_out(); B.count++; }
		if (B.timer > 20 + n * boss_cd(34) + 20) boss_set(ST_IDLE);
	} break;
	case ST_BIRDS: {
		B.P_DOOR = 1;
		int n = (int)diff_mul(2, 3, 4);
		if (B.timer == 1) audio_sfx(SFX_BELL, 0.5f);
		if (B.timer >= 25 && (B.timer - 25) % 14 == 0 && B.count < n) {
			Bullet* b = bullet_spawn(BK_BIRD, B.x - 10, fy + 2, -2.0f * boss_spd(), frange(-1.5f, 0.5f), BF_HOMING | BF_SHOOTABLE | ((B.count == n - 1) ? BF_PARRY : 0));
			if (b) { b->r = 7; b->hp = 5; b->life = 300; b->p[0] = 0.025f; }
			B.count++;
		}
		if (B.timer > 90) boss_set(ST_IDLE);
	} break;
	case ST_BOMBS: {
		int n = (int)diff_mul(2, 3, 3);
		B.P_ARM = 1;
		if (B.timer >= 20 && (B.timer - 20) % 22 == 0 && B.count < n) {
			float tx = B.count == 0 ? player_cx() : frange(30, 290);
			float t = 45, sx = B.x - 30, sy = fy - 10;
			Bullet* b = bullet_spawn(BK_TIMEBOMB, sx, sy, (tx - sx) / t, (FLOOR_Y - 20 - sy - 0.5f * 0.18f * t * t) / t, BF_GRAVITY | BF_NOCULL | BF_SHOOTABLE | ((B.count == 1) ? BF_PARRY : 0));
			if (b) { b->r = 8; b->hp = 10; b->p[0] = boss_cd(180); b->life = 999; }
			B.count++; audio_sfx(SFX_WHOOSH, 0.4f);
		}
		if (B.timer > 120) boss_set(ST_IDLE);
	} break;
	case ST_STOP: {
		/* fire a ring, freeze it, rearrange, release */
		int T = boss_cd(30);
		if (B.timer == 1) audio_sfx(SFX_BELL, 0.7f);
		if (B.timer == T || B.timer == T + 16 || (boss_expert() && B.timer == T + 32)) {
			int n = (int)diff_mul(9, 11, 12);
			float off = frand();
			for (int k = 0; k < n; k++) {
				float a = TAU_F * (k + off) / n;
				Bullet* b = bullet_spawn(BK_SPARKBALL, B.x, fy, cosf(a) * 2.6f, sinf(a) * 2.6f, k == 0 ? BF_PARRY : 0);
				if (b) { b->r = 4.5f; b->color = C_MUSTARD; b->life = 400; }
			}
			audio_sfx(SFX_SHOT, 0.6f);
		}
		if (B.timer == T + 50) { g_bulletsFrozen = 1; audio_sfx(SFX_MAGIC, 0.9f); cam_shake(3); }
		if (g_bulletsFrozen) {
			B.P_STOPK = approachf(B.P_STOPK, 1, 0.1f);
			/* while time is stopped, re-aim every frozen bullet at the player */
			if (B.timer == T + 90) for (int i = 0; i < MAX_BULLETS; i++) {
				Bullet* b = &g_bullets[i];
				if (!b->active || b->kind != BK_SPARKBALL) continue;
				float dx = player_cx() - b->x, dy = player_cy() - b->y, l = sqrtf(dx * dx + dy * dy) + 0.1f;
				float sp = 2.2f * boss_spd();
				b->vx = dx / l * sp; b->vy = dy / l * sp;
			}
		}
		if (B.timer == T + 50 + boss_cd(70)) { g_bulletsFrozen = 0; audio_sfx(SFX_TICK, 1); }
		if (!g_bulletsFrozen) B.P_STOPK = approachf(B.P_STOPK, 0, 0.1f);
		if (B.timer > T + 50 + boss_cd(70) + 40) boss_set(ST_IDLE);
	} break;
	case ST_SWEEP: {
		/* minute hand sweeps a quarter circle downwards across the room */
		int tele = boss_cd(40);
		float start = -PI_F * 0.55f, end = -PI_F * 1.05f;
		float dir = 1;
		if (B.timer < tele) { B.P_HAND = start; }
		else {
			float k = clampf((B.timer - tele) / (90.0f / boss_spd()), 0, 1);
			B.P_HAND = lerpf(start, end, k) * dir;
			for (int s = 1; s <= 9; s++) { float r = s * 28.0f; hz_circle(B.x + cosf(B.P_HAND) * r, fy - sinf(B.P_HAND) * r * -1, 5); }
			if (B.timer == tele) audio_sfx(SFX_WHOOSH, 0.9f);
		}
		if (B.timer == tele + 40 && boss_expert()) gear_out();
		if (B.timer > tele + 110) { boss_set(ST_IDLE); B.P_HAND = -PI_F / 2; }
	} break;
	}
}

static void draw_pendulum(void) {
	if (B.phase < 2 && !(B.phase == 1 && B.transition)) return;
	float a = B.P_PEND;
	float bx = PIVOT_X + sinf(a) * PEND_L, by = PIVOT_Y + cosf(a) * PEND_L;
	ink_limb(PIVOT_X, PIVOT_Y, bx, by, 4, 4, C_MUSTARD, 1.5f);
	ink_circle(bx, by, 18, C_MUSTARD, 2);
	ink_circle(bx, by, 11, HEXC(0xe9c46a), 0);
	ink_shine(bx - 6, by - 6, 4);
}

static void draw(void) {
	float x = B.x, fy = face_y();
	uint32_t wood = col_mix(HEXC(0x7a4b2c), C_WHITE, boss_flash_mix());
	int dead = B.dying && B.deathT > 60;
	/* legs (spindly) */
	ink_limb(x - 10, fy + 70, x - 14, FLOOR_Y - 2, 4, 3, C_INK, 0);
	ink_limb(x + 10, fy + 70, x + 12, FLOOR_Y - 2, 4, 3, C_INK, 0);
	ink_ellipse(x - 18, FLOOR_Y - 3, 8, 3.5f, C_INK, 0); ink_ellipse(x + 16, FLOOR_Y - 3, 8, 3.5f, C_INK, 0);
	/* grandfather clock body */
	ink_rect(x - 24, fy + 20, 48, 54, wood, 2);
	ink_rect(x - 14, fy + 30, 28, 34, HEXC(0x3b2617), 1.5f);
	/* little pendulum inside */
	float sp = sinf(B.t * 0.15f) * 0.5f;
	ink_line(x, fy + 30, x + sinf(sp) * 22, fy + 30 + cosf(sp) * 22, 1.5f, C_MUSTARD);
	ink_circle(x + sinf(sp) * 22, fy + 30 + cosf(sp) * 22, 4, C_MUSTARD, 1);
	/* arms */
	float arm = B.P_ARM;
	ink_hose(x - 22, fy + 26, x - 40, fy + 30, x - 40 - arm * 6, fy + 6 - arm * 18, 3, C_INK, 0);
	ink_glove(x - 40 - arm * 6, fy + 4 - arm * 18, 5.5f, -1.0f);
	ink_hose(x + 22, fy + 26, x + 38, fy + 40, x + 34, fy + 54, 3, C_INK, 0);
	ink_glove(x + 34, fy + 56, 5.5f, 1.4f);
	/* head = clock face */
	ink_circle(x, fy, 28, wood, 2.2f);
	ink_circle(x, fy, 22, dead ? HEXC(0xd8cdb0) : C_CREAM, 1.5f);
	for (int k = 0; k < 12; k++) { float a = TAU_F * k / 12; ink_dot(x + cosf(a) * 19, fy + sinf(a) * 19, 1.3f, C_INK); }
	if (dead) { ink_line(x - 12, fy - 14, x + 4, fy + 2, 1.5f, C_INK); ink_line(x + 4, fy + 2, x + 14, fy + 16, 1.5f, C_INK); }
	/* goggle eyes */
	float lx = clampf((player_cx() - x) / 150, -1, 1), ly = clampf((player_cy() - fy) / 150, -1, 1);
	ink_circle(x - 9, fy - 4, 7, C_MUSTARD, 1.5f); ink_circle(x + 9, fy - 4, 7, C_MUSTARD, 1.5f);
	if (dead) { ink_ring(x - 9, fy - 4, 3, 1.2f, C_INK); ink_ring(x + 9, fy - 4, 3, 1.2f, C_INK); }
	else { ink_eye(x - 9, fy - 4, 4.5f, 4.5f, lx, ly, 0); ink_eye(x + 9, fy - 4, 4.5f, 4.5f, lx, ly, 0); }
	/* moustache & mouth */
	ink_hose(x, fy + 10, x - 8, fy + 8, x - 14, fy + 13, 2.5f, C_WHITE, 1);
	ink_hose(x, fy + 10, x + 8, fy + 8, x + 14, fy + 13, 2.5f, C_WHITE, 1);
	/* wild white hair */
	for (int k = 0; k < 7; k++) { float a = PI_F + PI_F * k / 6; ink_circle(x + cosf(a) * 30, fy + sinf(a) * 26 - 4, 8, C_WHITE, 1.3f); }
	/* hands of the clock face */
	float h = B.t * 0.02f;
	ink_line(x, fy + 4, x + cosf(h) * 8, fy + 4 + sinf(h) * 8, 1.5f, C_INK);
	/* cuckoo door */
	ink_rect(x - 6, fy - 40, 12, 10, wood, 1.5f);
	if (B.P_DOOR > 0.2f || dead) {
		ink_rect(x - 5, fy - 39, 10, 8, C_INK, 0);
		ink_circle(x, fy - 40 - (dead ? 8 : B.P_DOOR * 6), 4, HEXC(0xa2876a), 1);
		ink_tri(x - 3, fy - 41 - B.P_DOOR * 6, x - 9, fy - 39 - B.P_DOOR * 6, x - 3, fy - 38 - B.P_DOOR * 6, C_MUSTARD, 0.8f);
	}
	/* wind-up key */
	ink_push(); ink_translate(x + 26, fy + 40); ink_rotate(B.t * 0.08f);
	ink_rect(-2, -2, 10, 4, C_MUSTARD, 1); ink_circle(10, -4, 4, C_MUSTARD, 1); ink_circle(10, 4, 4, C_MUSTARD, 1);
	ink_pop();
	/* minute hand attack */
	if (B.state == ST_SWEEP) {
		float a = B.P_HAND;
		float ex = x + cosf(a) * 260, ey = fy + sinf(a) * 260;
		if (B.timer < boss_cd(40)) {
			for (int s = 1; s < 18; s += 2) ink_dot(x + cosf(a) * s * 15, fy - sinf(a) * s * -15, 2, col_alpha(C_RED, 0.7f));
		} else {
			ink_limb(x, fy, ex, ey, 8, 3, C_INK, 1.5f);
			ink_limb(x, fy, ex, ey, 4, 1, C_MUSTARD, 0);
		}
	}
	draw_pendulum();
	if (dead) for (int k = 0; k < 3; k++) { float a = B.t * 0.1f + k * 2.1f; ink_star(x + cosf(a) * 22, fy - 34 + sinf(a) * 5, 3.5f, a, C_MUSTARD, 1); }
}

static void draw_bg(void) {
	gfx_set_depth(3);
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0x5a4632), HEXC(0x2e2218));
	/* huge background clock face */
	ink_circle(200, 100, 110, col_alpha(HEXC(0xd8c59a), 0.35f), 3);
	for (int k = 0; k < 12; k++) { float a = TAU_F * k / 12; ink_rect(200 + cosf(a) * 92 - 4, 100 + sinf(a) * 92 - 6, 8, 12, col_alpha(C_INK, 0.35f), 0); }
	gfx_set_depth(2);
	for (int k = 0; k < 4; k++) ink_gear(40 + k * 110, 40 + (k % 2) * 140, 30, 10, G.frame * 0.006f * (k % 2 ? 1 : -1), col_alpha(HEXC(0x8a6a3a), 0.7f));
	gfx_set_depth(0);
	/* platforms */
	for (int i = 0; i < g_world.n; i++) {
		Solid* s = &g_world.s[i];
		if (s->style != 2) continue;
		ink_rect(s->x, s->y, s->w, s->h, C_MUSTARD, 1.5f);
		ink_gear(s->x + 6, s->y + 10, 6, 6, G.frame * 0.05f, HEXC(0xb08d57));
		ink_gear(s->x + s->w - 6, s->y + 10, 6, 6, -G.frame * 0.05f, HEXC(0xb08d57));
	}
	arena_floor(HEXC(0x9a7b4f), HEXC(0x6b5236), 1);
}

static void draw_fg(void) {
	if (B.P_STOPK > 0.01f) {
		boss_tint(B.P_STOPK * 0.25f, HEXC(0x4a6a8a));
		ink_text(200, 30, 18, col_alpha(C_CREAM, B.P_STOPK), ALIGN_CENTER, "- TIME STOP -");
	}
}

static void portrait(float x, float y, float s) {
	ink_push(); ink_translate(x, y); ink_scale(s, s);
	for (int k = 0; k < 7; k++) { float a = PI_F + PI_F * k / 6; ink_circle(cosf(a) * 30, sinf(a) * 26 - 4, 8, C_WHITE, 1.3f); }
	ink_circle(0, 0, 28, HEXC(0x7a4b2c), 2.2f); ink_circle(0, 0, 22, C_CREAM, 1.5f);
	ink_circle(-9, -4, 7, C_MUSTARD, 1.5f); ink_circle(9, -4, 7, C_MUSTARD, 1.5f);
	ink_eye(-9, -4, 4.5f, 4.5f, 0, 0, 0); ink_eye(9, -4, 4.5f, 4.5f, 0, 0, 0);
	ink_hose(0, 10, -8, 8, -14, 13, 2.5f, C_WHITE, 1); ink_hose(0, 10, 8, 8, 14, 13, 2.5f, C_WHITE, 1);
	ink_pop();
}

const BossDef BOSS_CLOCKWORK = {
	"Professor Clockwork", "The Mad Horologist", "\"Your time... is UP!\"", "The Clock Tower",
	1750, 105, SONG_BOSS3, 0, init, update, draw, draw_bg, draw_fg, portrait
};
