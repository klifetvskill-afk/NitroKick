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
static void update_p4(void);
static void draw_p4(void);
static void draw(void);

static void gear_out(void) {
	Bullet* b = bullet_spawn(BK_GEAR, B.x - 40, face_y() + 30, -frange(2.0f, 2.8f) * boss_spd(), -2, BF_GRAVITY | BF_ROLL | BF_BOUNCE | BF_NOCULL);
	if (b) { b->r = 11 + irand(5); b->life = 400; b->p[2] = 0.45f; b->color = HEXC(0xb08d57); }
	audio_sfx(SFX_SPRING, 0.5f);
}

static void update(void) {
	B.P_DOOR *= 0.95f; B.P_ARM *= 0.9f;
	B.fx = B.x; B.fy = face_y() + 20;
	if (B.intro) return;
	if (B.phase == 4) { B.P_PENDA *= 0.95f; B.P_STOPK = approachf(B.P_STOPK, 0, 0.1f); g_bulletsFrozen = 0; update_p4(); return; }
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
	if (B.phase == 4) {
		if (B.transition > 45) { B.phase = 3; B.transition = 0; ink_push(); ink_translate(frange(-2, 2), frange(-2, 2)); draw(); ink_pop(); B.phase = 4; B.transition = 46; return; }
		draw_p4(); return;
	}
	float x = B.x, fy = face_y();
	uint32_t wood = col_mix(HEXC(0x7a4b2c), C_WHITE, boss_flash_mix());
	int dead = B.dying && B.deathT > 60;
	/* spindly striped legs and big boots */
	{ float L1[6] = { x - 10, fy + 72, x - 16, fy + 90, x - 14, FLOOR_Y - 4 }, L2[6] = { x + 10, fy + 72, x + 16, fy + 90, x + 12, FLOOR_Y - 4 };
	  ink_tube(L1, 3, 4, C_INK, 0); ink_tube(L2, 3, 4, C_INK, 0); }
	for (int k = -1; k <= 1; k += 2) { float bt[10] = { x + k * 14 - 9, FLOOR_Y - 6, x + k * 14 + 2, FLOOR_Y - 9, x + k * 14 + 11, FLOOR_Y - 3, x + k * 14 + 9, FLOOR_Y + 1, x + k * 14 - 10, FLOOR_Y + 1 }; ink_blob(bt, 5, HEXC(0x3a2418), 1.2f); }
	/* grandfather-clock body with a gabled top, lab coat over it */
	float body[14] = { x - 26, fy + 18, x, fy + 10, x + 26, fy + 18, x + 27, fy + 50, x + 22, fy + 76, x - 22, fy + 76, x - 27, fy + 50 };
	ink_blob(body, 7, wood, 2.2f);
	float win[10] = { x - 13, fy + 34, x, fy + 28, x + 13, fy + 34, x + 13, fy + 66, x - 13, fy + 66 };
	ink_blob(win, 5, HEXC(0x2e1d12), 1.4f);
	float sp = sinf(B.t * 0.15f) * 0.5f;
	ink_line(x, fy + 32, x + sinf(sp) * 24, fy + 32 + cosf(sp) * 24, 1.6f, C_MUSTARD);
	ink_circle(x + sinf(sp) * 24, fy + 32 + cosf(sp) * 24, 4.6f, C_MUSTARD, 1.2f);
	ink_circle(x + 18, fy + 52, 2.2f, C_INK, 0); ink_tri(x + 17, fy + 52, x + 19, fy + 52, x + 18, fy + 57, C_INK, 0);
	float coatL[10] = { x - 28, fy + 18, x - 12, fy + 18, x - 20, fy + 44, x - 30, fy + 70, x - 34, fy + 40 };
	float coatR[10] = { x + 28, fy + 18, x + 12, fy + 18, x + 20, fy + 44, x + 30, fy + 70, x + 34, fy + 40 };
	ink_blob(coatL, 5, HEXC(0xf2ead8), 1.4f); ink_blob(coatR, 5, HEXC(0xf2ead8), 1.4f);
	/* arms */
	float arm = B.P_ARM;
	{ float A1[6] = { x - 26, fy + 26, x - 44, fy + 32, x - 42 - arm * 6, fy + 6 - arm * 18 }; ink_tube(A1, 3, 3.4f, HEXC(0xf2ead8), 1.1f); }
	ink_glove(x - 42 - arm * 6, fy + 4 - arm * 18, 6, -1.0f);
	{ float A2[6] = { x + 26, fy + 26, x + 42, fy + 40, x + 36, fy + 56 }; ink_tube(A2, 3, 3.4f, HEXC(0xf2ead8), 1.1f); }
	ink_glove(x + 36, fy + 58, 6, 1.4f);
	/* head: ears, bald dome with a cloud of white hair */
	for (int k = -1; k <= 1; k += 2) { float er[8] = { x + k * 25, fy - 6, x + k * 32, fy - 4, x + k * 31, fy + 7, x + k * 25, fy + 8 }; ink_blob(er, 4, HEXC(0xeac3a0), 1.3f); }
	for (int k = 0; k < 9; k++) { float an = PI_F * 0.95f + PI_F * 1.1f * k / 8; float r = 31 + (k % 2) * 3; float hb[10] = { cosf(an) * r - 7, sinf(an) * r * 0.9f - 6, cosf(an) * r, sinf(an) * r * 0.9f - 14, cosf(an) * r + 7, sinf(an) * r * 0.9f - 6, cosf(an) * r + 4, sinf(an) * r * 0.9f + 2, cosf(an) * r - 4, sinf(an) * r * 0.9f + 2 };
		for (int j = 0; j < 5; j++) { hb[j * 2] += x; hb[j * 2 + 1] += fy; }
		ink_blob(hb, 5, C_WHITE, 1.2f); }
	float face[16] = { x - 22, fy - 14, x - 10, fy - 24, x + 10, fy - 24, x + 22, fy - 14, x + 24, fy + 4, x + 14, fy + 18, x - 14, fy + 18, x - 24, fy + 4 };
	ink_blob(face, 8, HEXC(0xeac3a0), 2.0f);
	/* clock face set into the forehead */
	ink_circle(x, fy - 20, 9, wood, 1.5f); ink_circle(x, fy - 20, 6.8f, HEXC(0xf3e6c8), 1.0f);
	for (int k = 0; k < 12; k++) { float an = TAU_F * k / 12; ink_dot(x + cosf(an) * 5.4f, fy - 20 + sinf(an) * 5.4f, k % 3 == 0 ? 0.9f : 0.5f, C_INK); }
	{ float hh = B.t * 0.02f; ink_line(x, fy - 20, x + cosf(hh) * 4, fy - 20 + sinf(hh) * 4, 1.0f, C_INK); }
	if (dead) { ink_line(x - 6, fy - 26, x + 2, fy - 18, 1.2f, C_INK); ink_line(x + 2, fy - 18, x + 5, fy - 13, 1.2f, C_INK); }
	/* goggles with strap */
	ink_line(x - 25, fy - 4, x + 25, fy - 4, 3.2f, HEXC(0x5a3a22));
	float lx = clampf((player_cx() - x) / 150, -1, 1), ly = clampf((player_cy() - fy) / 150, -1, 1);
	for (int e = -1; e <= 1; e += 2) {
		ink_circle(x + e * 9.5f, fy - 3, 8.2f, C_MUSTARD, 1.7f);
		ink_circle(x + e * 9.5f, fy - 3, 6.2f, HEXC(0xd6ece6), 0.9f);
		if (dead) ink_ring(x + e * 9.5f, fy - 3, 3, 1.2f, C_INK);
		else ink_eye(x + e * 9.5f, fy - 3, 4.4f, 4.6f, lx, ly, B.state == ST_STOP ? 0.3f : 0);
		ink_line(x + e * 9.5f - 3.5f, fy - 7.5f, x + e * 9.5f - 1, fy - 5.5f, 0.9f, col_alpha(C_WHITE, 0.85f));
	}
	{ float b1[6] = { x - 18, fy - 12, x - 10, fy - 18 - B.P_ARM * 2, x - 3, fy - 13 }, b2[6] = { x + 3, fy - 13, x + 10, fy - 18 - B.P_ARM * 2, x + 18, fy - 12 };
	  ink_tube(b1, 3, 3.4f, C_WHITE, 0.9f); ink_tube(b2, 3, 3.4f, C_WHITE, 0.9f); }
	/* nose */
	float nose[8] = { x - 4, fy + 2, x, fy - 1, x + 4.5f, fy + 3, x, fy + 9 };
	ink_blob(nose, 4, HEXC(0xe0a080), 1.3f);
	/* mouth & walrus moustache */
	if (B.state != ST_IDLE && !dead) { float m[10] = { x - 6, fy + 12, x + 6, fy + 12, x + 5, fy + 17, x, fy + 18.5f, x - 5, fy + 17 }; ink_blob(m, 5, HEXC(0x3a0f12), 0.8f); ink_teeth(x - 4.5f, x + 4.5f, fy + 12.2f, 1.6f, 4); }
	float mL[10] = { x, fy + 9, x - 9, fy + 8, x - 17, fy + 15, x - 13, fy + 17, x - 3, fy + 13 };
	float mR[10] = { x, fy + 9, x + 9, fy + 8, x + 17, fy + 15, x + 13, fy + 17, x + 3, fy + 13 };
	ink_blob(mL, 5, C_WHITE, 1.1f); ink_blob(mR, 5, C_WHITE, 1.1f);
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
	ink_watercolor(13, TOP_W, TOP_H, HEXC(0x5a4632));
	/* huge background clock face */
	ink_circle(200, 100, 110, col_alpha(HEXC(0xd8c59a), 0.35f), 3);
	for (int k = 0; k < 12; k++) { float a = TAU_F * k / 12; ink_rect(200 + cosf(a) * 92 - 4, 100 + sinf(a) * 92 - 6, 8, 12, col_alpha(C_INK, 0.35f), 0); }
	ink_haze(HEXC(0x5a4632), 0.22f, TOP_W, TOP_H);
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

/* ================= PHASE 4: Cuckoo Rider ================= */
enum { Q_IDLE = 20, Q_DIVE, Q_SPRINGS, Q_FEATHERS };
#define CX q[0]
#define CY q[1]
#define FLAP q[2]
#define TX q[3]
#define TY q[4]
#define FALL q[5]
#define ROT q[6]
#define PATH q[7]

static void update_p4(void) {
	if (B.transition) {
		if (B.transition == 45) { B.CX = B.x; B.CY = face_y(); B.state = Q_IDLE; B.timer = -20; B.PATH = 0; }
		return;
	}
	B.FLAP += 0.35f;
	if (B.dying) {
		/* gears fly off, the bird spins and crashes */
		if (B.deathT < 70) { B.ROT += 0.25f; B.CY += 2.0f; B.CX += 1.0f; if (B.deathT % 6 == 0) part_spawn(PT_DEBRIS, B.CX, B.CY, frange(-3, 3), frange(-4, -1), 60, 5, irand(2) ? C_MUSTARD : C_GREY); }
		if (B.CY > FLOOR_Y - 26) { B.CY = FLOOR_Y - 26; if (B.FALL == 0) { B.FALL = 1; cam_shake(8); audio_sfx(SFX_EXPLODE, 0.9f); part_burst(PT_SMOKE, B.CX, FLOOR_Y - 10, 12, 2.5f, 8, C_CREAM); for (int k = 0; k < 6; k++) part_spawn(PT_DEBRIS, B.CX, FLOOR_Y - 20, frange(-4, 4), frange(-6, -2), 70, 6, C_MUSTARD); } B.ROT = approachf(B.ROT, 0.6f, 0.1f); }
		if (B.deathT % 20 == 0 && B.deathT > 90) audio_sfx(SFX_SPRING, 0.5f);
		return;
	}
	B.timer++;
	B.fx = B.CX; B.fy = B.CY;
	boss_hurt(B.CX, B.CY, 30);
	boss_hurt(B.CX, B.CY - 50, 14);
	hz_circle(B.CX, B.CY, 24);
	switch (B.state) {
	case Q_IDLE:
		/* figure-eight flight over the clock room */
		B.PATH += 0.012f * boss_spd();
		B.CX = lerpf(B.CX, 210 + sinf(B.PATH) * 140, 0.06f);
		B.CY = lerpf(B.CY, 80 + sinf(B.PATH * 2) * 34, 0.06f);
		B.ROT = lerpf(B.ROT, cosf(B.PATH) * 0.15f, 0.1f);
		if (B.timer >= boss_cd(44)) { int a = boss_pick(3); boss_set(Q_IDLE + a); }
		break;
	case Q_DIVE: {
		int tele = boss_cd(38);
		if (B.timer < tele) {
			B.TX = player_cx(); B.TY = FLOOR_Y - 14;
			B.CY = lerpf(B.CY, 50, 0.05f);
			if (B.timer == 1) audio_sfx(SFX_BELL, 0.6f);
		} else if (B.timer < tele + 26) {
			float dx = B.TX - B.CX, dy = B.TY - B.CY, l = sqrtf(dx * dx + dy * dy) + 0.1f;
			float sp = 8.0f * boss_spd();
			if (l > sp) { B.CX += dx / l * sp; B.CY += dy / l * sp; }
			B.ROT = atan2f(dy, dx) * 0.3f;
			if (B.timer == tele) audio_sfx(SFX_WHOOSH, 1);
			if (l < 12 && B.count == 0) { B.count = 1; cam_shake(5); part_burst(PT_DUST, B.CX, FLOOR_Y, 10, 3, 5, C_SEPIA); audio_sfx(SFX_EXPLODE, 0.6f);
				for (int k = -1; k <= 1; k += 2) { Bullet* bl = bullet_spawn(BK_GEAR, B.CX, FLOOR_Y - 12, k * 2.6f * boss_spd(), -2, BF_GRAVITY | BF_ROLL | BF_BOUNCE | BF_NOCULL); if (bl) { bl->r = 10; bl->p[2] = 0.4f; bl->life = 300; } } }
		} else { B.CY = lerpf(B.CY, 80, 0.06f); B.ROT *= 0.9f; }
		if (B.timer > tele + 70) { boss_set(Q_IDLE); if (boss_expert() && irand(2)) boss_set(Q_DIVE); }
	} break;
	case Q_SPRINGS:
		B.PATH += 0.012f; B.CX = lerpf(B.CX, 210 + sinf(B.PATH) * 140, 0.06f); B.CY = lerpf(B.CY, 70, 0.05f);
		if (B.timer % boss_cd(22) == 0 && B.count < 4) {
			Bullet* bl = bullet_spawn(BK_SPRING, B.CX, B.CY + 16, frange(-1.5f, 1.5f), 1, BF_GRAVITY | BF_BOUNCE | BF_NOCULL | (B.count == 2 ? BF_PARRY : 0));
			if (bl) { bl->r = 7; bl->p[2] = 0.98f; bl->life = 330; bl->vrot = 0.1f; }
			B.count++; audio_sfx(SFX_SPRING, 0.5f);
		}
		if (B.timer > 110) boss_set(Q_IDLE);
		break;
	case Q_FEATHERS:
		B.CY = lerpf(B.CY, 70, 0.05f);
		if (B.timer == 25 || B.timer == 55 || (boss_expert() && B.timer == 85)) {
			int n = (int)diff_mul(9, 11, 13);
			float off = frand() * 0.3f;
			for (int k = 0; k < n; k++) {
				float a = PI_F * 0.12f + PI_F * 0.76f * k / (n - 1) + off;
				Bullet* bl = bullet_spawn(BK_NEEDLE, B.CX, B.CY, cosf(a) * 2.7f * boss_spd(), sinf(a) * 2.7f * boss_spd(), k == n / 2 ? BF_PARRY : 0);
				if (bl) { bl->r = 4; bl->color = C_GREY; }
			}
			audio_sfx(SFX_SPREAD, 0.7f);
		}
		if (B.timer > 110) boss_set(Q_IDLE);
		break;
	}
}

static void draw_p4(void) {
	float x = B.CX, y = B.CY;
	float k = B.transition ? 1 - B.transition / 45.0f : 1;
	/* dive telegraph: dotted aim line */
	if (B.state == Q_DIVE && B.timer < boss_cd(38) && !B.dying)
		for (int s = 1; s < 14; s++) { float t = s / 14.0f; ink_dot(lerpf(x, B.TX, t), lerpf(y, B.TY, t), 2, col_alpha(C_RED, (B.timer / 4) % 2 ? 0.9f : 0.4f)); }
	ink_push(); ink_translate(x, y); ink_scale(1.3f * k * (player_cx() < x ? 1 : -1), 1.3f * k); ink_rotate(B.ROT);
	uint32_t wood = col_mix(HEXC(0xa2876a), C_WHITE, boss_flash_mix());
	float flap = B.dying && B.FALL ? 0 : sinf(B.FLAP) * 14;
	/* far wing */
	ink_tri(4, -6, 30, -30 - flap, 30, -2, col_mix(wood, C_INK, 0.25f), 1.6f);
	/* pendulum tail */
	ink_limb(22, 6, 40 + sinf(B.t * 0.1f) * 4, 26, 3, 3, C_MUSTARD, 1);
	ink_circle(40 + sinf(B.t * 0.1f) * 4, 28, 5, C_MUSTARD, 1.2f);
	/* body */
	ink_ellipse(0, 0, 28, 20, wood, 2.2f);
	for (int i = -1; i <= 1; i++) ink_hose(-14 + i * 8, -10, -10 + i * 8, 0, -14 + i * 8, 10, 1.0f, col_alpha(C_INK, 0.4f), 0);
	ink_gear(6, 6, 7, 8, B.t * 0.15f, C_MUSTARD);
	/* head with beak and goofy eye */
	ink_circle(-26, -12, 14, wood, 2);
	ink_tri(-38, -14, -54, -10 + sinf(B.t * 0.2f) * 3, -38, -6, C_MUSTARD, 1.5f);
	if (B.dying) { ink_line(-30, -18, -24, -12, 1.4f, C_INK); ink_line(-24, -18, -30, -12, 1.4f, C_INK); }
	else ink_eye(-28, -16, 4.5f, 5, -1, 0.3f, 0);
	ink_tri(-26, -26, -20, -34, -16, -24, C_RED, 1.2f); /* crest */
	/* near wing */
	ink_tri(-4, -4, 22, -34 - flap, 26, 0, wood, 1.8f);
	ink_line(4, -8, 20, -26 - flap * 0.8f, 1, col_alpha(C_INK, 0.5f));
	/* legs gripping nothing */
	ink_limb(-6, 18, -10, 28, 2, 2, C_INK, 0); ink_limb(6, 18, 4, 28, 2, 2, C_INK, 0);
	/* the professor riding on top */
	ink_rect(-2, -34, 16, 16, HEXC(0x7a4b2c), 1.5f);
	ink_circle(6, -42, 9, HEXC(0x7a4b2c), 1.6f);
	ink_circle(6, -42, 6.5f, C_CREAM, 1);
	for (int i = 0; i < 5; i++) { float a = PI_F + PI_F * i / 4; ink_circle(6 + cosf(a) * 10, -44 + sinf(a) * 8, 4, C_WHITE, 1); }
	ink_circle(3, -43, 3, C_MUSTARD, 1); ink_circle(9, -43, 3, C_MUSTARD, 1);
	ink_dot(3, -43, 1.2f, C_INK); ink_dot(9, -43, 1.2f, C_INK);
	ink_hose(-2, -30, -12, -40, -8, -50, 2, C_INK, 0);
	ink_glove(-8, -51, 3.5f, -1.2f);
	ink_pop();
	if (B.dying && B.FALL) for (int i = 0; i < 3; i++) { float a = B.t * 0.1f + i * 2.1f; ink_star(x + cosf(a) * 20, y - 54 + sinf(a) * 5, 3.5f, a, C_MUSTARD, 1); }
}

const BossDef BOSS_CLOCKWORK = {
	"Professor Clockwork", "The Mad Horologist", "\"Your time... is UP!\"", "The Clock Tower",
	2150, 125, SONG_BOSS3, 0, init, update, draw, draw_bg, draw_fg, portrait
};
