/*
 * boss_bubbles.c - Boss 1: BARON BUBBLES, "The Sudsy Aristocrat".
 * Arena: a steamy Victorian bathhouse.
 *  Phase 1 - from his claw-foot tub: bubble pipe volleys, soap bomb lobs
 *            (burst into foam that slides along the floor), rubber duck squads
 *            flying at three heights (jump / duck / ignore).
 *  Phase 2 - the tub rises on a foam geyser: foam tide waves sweep the floor,
 *            dripping tap rain, faster soap bombs.
 *  Phase 3 - he inflates into a giant bubble and ricochets around the bath,
 *            shedding bubble rings on every bounce.
 *  Death   - over-inflates and POPS, leaving a soggy baron in a towel.
 */
#include "boss.h"
#include "player.h"
#include "projectile.h"
#include "particles.h"
#include "audio.h"

enum { ST_IDLE, ST_BUBBLES, ST_SOAP, ST_DUCKS, ST_WAVE, ST_RAIN, ST_BOUNCE };
#define TUB_X 322.0f
#define P_RISE p[0]
#define P_CHEEK p[1]
#define P_ARM p[2]
#define P_WAVEX p[3]
#define P_BX p[4]
#define P_BY p[5]
#define P_BVX p[6]
#define P_BVY p[7]
#define P_SQ p[8]
#define P_INFL p[9]

static float head_y(void) { return FLOOR_Y - 84 - B.P_RISE; }
static void update_p4(void);
static void draw_p4(void);
static void draw(void);

static void init(void) {
	B.x = TUB_X; B.y = FLOOR_Y;
	B.P_WAVEX = -100;
	boss_set(ST_IDLE); B.timer = -40;
}

static void spawn_bubbles(void) {
	int n = (int)diff_mul(4, 5, 7);
	for (int i = 0; i < n; i++) {
		float y = FLOOR_Y - 20 - frand() * 110;
		Bullet* b = bullet_spawn(BK_BUBBLE, B.x - 50, head_y() + 22, -frange(1.0f, 1.8f) * boss_spd(), (y - (head_y() + 22)) / 60.0f, (i == n / 2) ? BF_PARRY | BF_SHOOTABLE : BF_SHOOTABLE);
		if (b) { b->r = frange(7, 11); b->hp = 4; b->life = 400; b->p[1] = frand() * 6; b->ay = 0; }
	}
	for (int i = 0; i < MAX_BULLETS; i++) if (g_bullets[i].active && g_bullets[i].kind == BK_BUBBLE && g_bullets[i].t == 0) g_bullets[i].ay = -g_bullets[i].vy / 60.0f;
	audio_sfx(SFX_POP, 0.7f);
}

static void throw_soap(int k) {
	float tx = player_cx() + frange(-30, 30) + k * 40 - 40;
	tx = clampf(tx, 20, 280);
	float sx = B.x - 30, sy = head_y() + 10;
	float t = 50 / boss_spd();
	float vx = (tx - sx) / t, vy = (FLOOR_Y - 8 - sy - 0.5f * 0.18f * t * t) / t;
	Bullet* b = bullet_spawn(BK_SOAPBOMB, sx, sy, vx, vy, BF_GRAVITY | BF_SHOOTABLE | BF_NOCULL | ((k == 1 && irand(2)) ? BF_PARRY : 0));
	if (b) { b->r = 7; b->hp = 6; b->vrot = 0.15f; }
}

static void spawn_ducks(void) {
	/* three lanes: high (stay low), mid (duck!), low (jump) */
	static const float lanes[3] = { FLOOR_Y - 70, FLOOR_Y - 26, FLOOR_Y - 8 };
	int skip = irand(3);
	for (int i = 0; i < 3; i++) {
		if (i == skip && !boss_expert()) continue;
		Bullet* b = bullet_spawn(BK_DUCK, TOP_W + 20 + i * 50, lanes[i], -2.6f * boss_spd(), 0, (i == 0) ? BF_PARRY : 0);
		if (b) { b->r = 8; }
	}
	audio_sfx(SFX_WHOOSH, 0.6f);
}

static void update(void) {
	B.P_CHEEK *= 0.9f; B.P_ARM *= 0.9f;
	B.fx = B.phase == 3 ? B.P_BX : B.x; B.fy = B.phase == 3 ? B.P_BY : head_y() + 20;
	if (B.intro) return;
	if (B.phase == 4) { update_p4(); return; }
	if (B.dying) {
		B.P_INFL = B.deathT < 90 ? B.deathT / 90.0f : 0;
		if (B.deathT < 90) { if ((B.deathT & 7) == 0) part_spawn(PT_BUBBLE, B.x + frange(-40, 40), head_y() + frange(-20, 40), 0, -1, 40, 4, C_WHITE); cam_shake(1); }
		if (B.deathT == 90) {
			for (int k = 0; k < 40; k++) part_spawn(PT_BUBBLE, B.x + frange(-30, 30), head_y() + frange(-30, 40), frange(-3, 3), frange(-4, 1), 60, frange(2, 7), C_WHITE);
			part_spawn(PT_FLASH, B.x, head_y() + 20, 0, 0, 20, 70, C_WHITE);
			audio_sfx(SFX_POP, 1.0f); audio_sfx(SFX_EXPLODE, 0.8f); cam_shake(8);
		}
		if (B.phase == 3) { B.P_BY = approachf(B.P_BY, FLOOR_Y - 60, 2); B.P_BX = approachf(B.P_BX, TOP_W * 0.6f, 2); }
		B.P_RISE = approachf(B.P_RISE, 0, 1.5f);
		return;
	}
	if (B.transition) {
		if (B.phase == 2) { B.P_RISE = lerpf(B.P_RISE, 58, 0.06f); if ((B.t & 3) == 0) part_spawn(PT_BUBBLE, B.x + frange(-30, 30), FLOOR_Y - frange(0, B.P_RISE), 0, -1, 30, 4, C_WHITE); }
		if (B.phase == 3) {
			B.P_INFL = 1 - B.transition / 80.0f;
			B.P_BX = B.x; B.P_BY = head_y() + 20; B.P_BVX = -2.2f * boss_spd(); B.P_BVY = -3;
			if (B.transition == 1) { B.P_INFL = 0; audio_sfx(SFX_POP, 1); part_burst(PT_BUBBLE, B.P_BX, B.P_BY, 20, 3, 4, C_WHITE); }
		}
		return;
	}
	B.timer++;

	if (B.phase < 3) {
		float hy = head_y();
		boss_hurt(B.x, hy + 26, 36);
		boss_hurt(B.x, hy - 6, 28);
		/* the tub itself blocks the right side (contact damage) */
		hz_rect(B.x - 46, FLOOR_Y - 34 - B.P_RISE, 92, 34);
		if (B.phase == 2) hz_rect(B.x - 30, FLOOR_Y - B.P_RISE, 60, B.P_RISE);
	}

	/* foam tide (phase 2): wave rolling to the left */
	if (B.P_WAVEX > -60) {
		B.P_WAVEX -= 3.2f * boss_spd();
		hz_rect(B.P_WAVEX - 18, FLOOR_Y - 20, 36, 20);
		if ((B.t & 3) == 0) part_spawn(PT_BUBBLE, B.P_WAVEX + frange(-15, 15), FLOOR_Y - 22, 0, -0.8f, 25, 3, C_WHITE);
	}

	switch (B.state) {
	case ST_IDLE: {
		int wait = boss_cd(B.phase == 1 ? 55 : 45);
		if (B.phase == 3) { boss_set(ST_BOUNCE); break; }
		if (B.timer >= wait) {
			int a = boss_pick(3);
			if (B.phase == 1) boss_set(a == 1 ? ST_BUBBLES : a == 2 ? ST_SOAP : ST_DUCKS);
			else boss_set(a == 1 ? ST_WAVE : a == 2 ? ST_SOAP : ST_RAIN);
		}
	} break;
	case ST_BUBBLES:
		B.P_CHEEK = 1.2f; /* telegraph: cheeks puff up */
		if (B.timer == 36) spawn_bubbles();
		if (B.timer == 36 + boss_cd(40) && boss_expert()) spawn_bubbles();
		if (B.timer > 80) boss_set(ST_IDLE);
		break;
	case ST_SOAP: {
		int n = B.phase == 1 ? 2 : 3;
		B.P_ARM = 1;
		if (B.timer >= 28 && (B.timer - 28) % boss_cd(26) == 0 && B.count < n) { throw_soap(B.count); B.count++; audio_sfx(SFX_WHOOSH, 0.5f); }
		if (B.timer > 28 + n * boss_cd(26) + 20) boss_set(ST_IDLE);
	} break;
	case ST_DUCKS:
		if (B.timer == 1) boss_warn(TOP_W - 36, FLOOR_Y - 84, 30, 84, 40);
		if (B.timer == 40) spawn_ducks();
		if (B.timer > 90) boss_set(ST_IDLE);
		break;
	case ST_WAVE:
		if (B.timer == 1) { boss_warn(0, FLOOR_Y - 22, TOP_W, 22, 45); audio_sfx(SFX_BELL, 0.4f); }
		if (B.timer < 45 && (B.timer & 3) == 0) part_spawn(PT_BUBBLE, B.x - 46, FLOOR_Y - frange(0, 20), -1, -0.5f, 20, 4, C_WHITE);
		if (B.timer == 45) { B.P_WAVEX = B.x - 40; audio_sfx(SFX_WHOOSH, 0.8f); }
		if (B.timer == 45 + 50 && boss_expert()) spawn_ducks();
		if (B.timer > 100) boss_set(ST_IDLE);
		break;
	case ST_RAIN:
		/* pipes in the ceiling drip */
		if (B.timer % boss_cd(14) == 0 && B.timer < 120) {
			float x = (B.count & 1) ? player_cx() + frange(-20, 20) : frange(20, 280);
			boss_warn(x - 6, 0, 12, 18, 20);
			Bullet* b = bullet_spawn(BK_DROP, x, -10, 0, 1.0f, BF_GRAVITY | BF_FLOORKILL | ((B.count % 5 == 4) ? BF_PARRY : 0));
			if (b) b->r = 5;
			B.count++;
		}
		if (B.timer == 60) throw_soap(1);
		if (B.timer > 140) boss_set(ST_IDLE);
		break;
	case ST_BOUNCE: {
		/* giant bubble ricochets with light gravity */
		B.P_BVY += 0.12f * boss_spd();
		B.P_BX += B.P_BVX; B.P_BY += B.P_BVY;
		float r = 38;
		int bounced = 0;
		if (B.P_BX < r) { B.P_BX = r; B.P_BVX = fabsf(B.P_BVX); bounced = 1; }
		if (B.P_BX > TOP_W - r) { B.P_BX = TOP_W - r; B.P_BVX = -fabsf(B.P_BVX); bounced = 1; }
		if (B.P_BY > FLOOR_Y - r) { B.P_BY = FLOOR_Y - r; B.P_BVY = -frange(5.8f, 7.0f) * sqrtf(boss_spd()); bounced = 1; B.P_SQ = 1; }
		if (B.P_BY < r + 6) { B.P_BY = r + 6; B.P_BVY = fabsf(B.P_BVY); }
		B.P_SQ *= 0.88f;
		boss_hurt(B.P_BX, B.P_BY, r - 4);
		hz_circle(B.P_BX, B.P_BY, r - 10);
		if (bounced) {
			B.count++;
			audio_sfx(SFX_SPRING, 0.6f);
			if (B.count % 2 == 0) {
				int n = (int)diff_mul(5, 6, 8);
				for (int k = 0; k < n; k++) {
					float a = -PI_F * (k + 0.5f) / n;
					Bullet* b = bullet_spawn(BK_BUBBLE, B.P_BX + cosf(a) * r, B.P_BY + sinf(a) * r, cosf(a) * 1.6f * boss_spd(), sinf(a) * 1.6f * boss_spd(), BF_SHOOTABLE | ((k == n / 2) ? BF_PARRY : 0));
					if (b) { b->r = 6; b->hp = 3; b->life = 260; }
				}
			}
		}
		if (B.timer % boss_cd(150) == 100) {
			Bullet* b = bullet_aimed(BK_BUBBLE, B.P_BX, B.P_BY, 1.4f, BF_PARRY);
			if (b) { b->r = 9; b->life = 300; }
		}
	} break;
	}
}

/* ---------------- drawing ---------------- */
static void draw_head(float x, float y, float s, int dazed) {
	ink_push(); ink_translate(x, y); ink_scale(s, s);
	float fl = boss_flash_mix();
	uint32_t skin = col_mix(HEXC(0xf2c49c), C_WHITE, fl);
	uint32_t blush = col_mix(HEXC(0xf0a088), C_WHITE, fl);
	float cheek = B.P_CHEEK;
	/* ears */
	float earL[8] = { -21, -6, -27, -4, -27, 6, -21, 8 }, earR[8] = { 21, -6, 27, -4, 27, 6, 21, 8 };
	ink_blob(earL, 4, skin, 1.4f); ink_blob(earR, 4, skin, 1.4f);
	/* jowly head with a double chin */
	float head[20] = { -19, -15, -9, -21, 9, -21, 19, -15, 23, -2, 21, 11, 12, 22, 0, 25, -12, 22, -21, 11 };
	ink_blob(head, 10, skin, 2.0f);
	float chin[6] = { -10, 19, 0, 23, 10, 19 }; ink_curve(chin, 3, 1.0f, 0.5f, 0.5f);
	/* puffable cheeks */
	float ck = 1 + cheek * 0.7f;
	float cL[10] = { -19, 2, -13, -2 * ck, -6, 3, -8, 12 * ck, -17, 12 * ck }, cR[10] = { 19, 2, 13, -2 * ck, 6, 3, 8, 12 * ck, 17, 12 * ck };
	ink_blob(cL, 5, blush, 1.0f); ink_blob(cR, 5, blush, 1.0f);
	/* eyes */
	float lx = clampf((player_cx() - x) / 150, -1, 1), ly = clampf((player_cy() - y) / 150, -1, 1);
	if (dazed) {
		for (int e = -1; e <= 1; e += 2) { ink_ring(e * 7.5f, -6, 3.6f, 1.3f, C_INK); ink_ring(e * 7.5f, -6, 1.6f, 1.0f, C_INK); }
	} else {
		ink_eye(-7.5f, -6, 4.6f, 6.0f, lx, ly, 0.12f);
		ink_eye(7.5f, -6, 4.6f, 6.0f, lx, ly, 0.12f);
		ink_ring(7.5f, -6, 6.8f, 1.9f, C_MUSTARD);
		ink_line(10, -10, 12, -7, 0.9f, col_alpha(C_WHITE, 0.9f));
		float ch[8] = { 13.5f, -2, 18, 6, 17, 14, 13, 20 }; ink_curve(ch, 4, 0.8f, 1, 1);
		float brL[6] = { -14, -11, -8, -16.5f, -2, -12.5f }, brR[6] = { 2, -12.5f, 8, -16.5f, 14, -12 };
		ink_curve(brL, 3, 3.2f, 0.7f, 1.0f); ink_curve(brR, 3, 3.2f, 1.0f, 0.7f);
		float wL[6] = { -14.5f, -9, -16, -6.5f, -14.5f, -3 }, wR[6] = { 14.5f, -9, 16, -6.5f, 14.5f, -3 };
		ink_curve(wL, 3, 0.8f, 1, 1); ink_curve(wR, 3, 0.8f, 1, 1);
	}
	/* bulbous red nose */
	float nose[10] = { -4.5f, 1, 0, -3, 4.5f, 1, 4, 6.5f, -4, 6.5f };
	ink_blob(nose, 5, HEXC(0xd8604e), 1.3f);
	ink_dot(-1.6f, 0.4f, 1.3f, col_alpha(C_WHITE, 0.8f));
	/* mouth */
	if (cheek > 0.4f) { ink_circle(0, 15, 2.4f, C_INK, 0); }
	else {
		float open = B.state == ST_SOAP ? 4.5f : 2.2f;
		float m[12] = { -7, 11, 0, 10, 7, 11, 5, 13 + open, 0, 14.5f + open, -5, 13 + open };
		ink_blob(m, 6, HEXC(0x3a0f12), 0.9f);
		ink_teeth(-5, 5, 10.6f, 2.0f, 4);
		ink_dot(1, 13 + open * 0.8f, 2.0f, C_PINK);
	}
	/* waxed handlebar moustache */
	float mL[14] = { -1, 8, -6, 5.5f, -13, 6, -18, 2, -20, -2, -16.5f, 0, -10, 10 };
	float mR[14] = { 1, 8, 6, 5.5f, 13, 6, 18, 2, 20, -2, 16.5f, 0, 10, 10 };
	ink_blob(mL, 7, HEXC(0x6a3e22), 1.2f); ink_blob(mR, 7, HEXC(0x6a3e22), 1.2f);
	/* top hat: tapered crown, curled brim, red band, a soap bubble tucked in */
	ink_push(); ink_translate(2, -19); ink_rotate(-0.16f + sinf(B.t * 0.05f) * 0.05f);
	float brim[16] = { -19, -2, -10, -4.5f, 10, -4.5f, 19, -2, 20, 1.5f, 10, 1.5f, -10, 1.5f, -20, 1.5f };
	ink_blob(brim, 8, HEXC(0x2a2230), 1.4f);
	float crown[12] = { -11, -3, -12.5f, -18, -12, -30, 12, -30, 12.5f, -18, 11, -3 };
	ink_blob(crown, 6, HEXC(0x2f2738), 1.6f);
	float band[8] = { -11.4f, -10, 11.4f, -10, 11.2f, -4.5f, -11.2f, -4.5f };
	ink_blob(band, 4, C_RED, 0.9f);
	ink_circle(9, -15, 3.2f, col_alpha(HEXC(0xbfe1ea), 0.85f), 0.8f);
	ink_dot(8, -16, 0.9f, C_WHITE);
	ink_pop();
	ink_pop();
}

static void draw_tub(float x, float y) {
	/* foam column under the tub in phase 2 */
	if (B.P_RISE > 1) {
		for (int i = 0; i < 6; i++) {
			float yy = FLOOR_Y - i * B.P_RISE / 6;
			ink_circle(x + sinf(B.t * 0.1f + i) * 8, yy, 22 - i, C_WHITE, 1.5f);
		}
	}
	float ty = y - B.P_RISE;
	/* lion claw feet */
	for (int k = -1; k <= 1; k += 2) {
		float f[12] = { x + k * 34 - 7, ty - 9, x + k * 34 + 5, ty - 9, x + k * 34 + 9, ty - 2, x + k * 34 + 7, ty + 1, x + k * 34 - 7, ty + 1, x + k * 34 - 9, ty - 3 };
		ink_blob(f, 6, C_MUSTARD, 1.3f);
		for (int c = 0; c < 3; c++) ink_dot(x + k * 34 - 4 + c * 4, ty, 1.2f, C_INK);
	}
	/* tub body */
	float tub[16] = { x - 52, ty - 40, x + 52, ty - 40, x + 50, ty - 24, x + 42, ty - 11, x + 24, ty - 5, x - 24, ty - 5, x - 42, ty - 11, x - 50, ty - 24 };
	ink_blob(tub, 8, HEXC(0xf4ecda), 2.2f);
	float stripe[6] = { x - 44, ty - 24, x, ty - 19, x + 44, ty - 24 };
	ink_set_shading(0); ink_tube(stripe, 3, 3, C_TEAL, 0); ink_set_shading(1);
	/* rolled rim */
	float rim[8] = { x - 55, ty - 43, x + 55, ty - 43, x + 55, ty - 37, x - 55, ty - 37 };
	ink_blob(rim, 4, C_WHITE, 1.6f);
	/* tap and chain */
	ink_limb(x + 44, ty - 43, x + 44, ty - 52, 3, 3, C_GREY, 1); ink_limb(x + 44, ty - 52, x + 36, ty - 52, 3, 2, C_GREY, 1);
}

static void draw(void) {
	if (B.phase == 4) {
		if (B.transition > 45) { B.phase = 3; B.transition = 0; ink_push(); ink_translate(frange(-2, 2), frange(-2, 2)); draw(); ink_pop(); B.phase = 4; B.transition = 46; return; }
		draw_p4(); return;
	}
	if (B.phase == 3 && !B.transition) {
		float x = B.P_BX, y = B.P_BY;
		float inf = B.dying ? 1 + B.P_INFL * 0.5f : 1;
		if (B.dying && B.deathT >= 90) {
			/* soggy little baron in a towel */
			ink_push(); ink_translate(TOP_W * 0.6f, FLOOR_Y);
			ink_ellipse(0, -14, 18, 14, C_WHITE, 1.8f);
			ink_line(-14, -14, 14, -14, 1, C_RED); ink_line(-14, -10, 14, -10, 1, C_RED);
			ink_pop();
			draw_head(TOP_W * 0.6f, FLOOR_Y - 38, 0.65f, 1);
			for (int k = 0; k < 3; k++) { float a = B.t * 0.1f + k * 2.1f; ink_star(TOP_W * 0.6f + cosf(a) * 16, FLOOR_Y - 62 + sinf(a) * 4, 3.5f, a, C_MUSTARD, 1); }
			return;
		}
		ink_push(); ink_translate(x, y);
		ink_scale((1 + B.P_SQ * 0.25f) * inf, (1 - B.P_SQ * 0.25f) * inf);
		ink_circle(0, 0, 40, col_alpha(HEXC(0xbfe1ea), 0.5f), 2.0f);
		ink_ellipse(-16, -18, 9, 5, col_alpha(C_WHITE, 0.8f), 0);
		ink_dot(20, 16, 3, col_alpha(C_WHITE, 0.8f));
		ink_pop();
		draw_head(x, y + 4, 0.9f * inf, 0);
		ink_ring(x, y, 40 * (1 + B.P_SQ * 0.2f) * inf, 1.2f, col_alpha(HEXC(0xe7b6ff), 0.7f));
		return;
	}
	float x = B.x, y = B.y;
	float inf = 1 + (B.dying ? B.P_INFL * 0.4f : 0);
	if (B.phase == 3 && B.transition) inf = 1 + B.P_INFL * 0.5f;
	if (B.dying && B.deathT >= 90) {
		draw_tub(x, y);
		ink_ellipse(x, y - 44 - B.P_RISE, 22, 12, C_WHITE, 1.6f);
		draw_head(x, y - 60 - B.P_RISE, 0.65f, 1);
		for (int k = 0; k < 3; k++) { float a = B.t * 0.1f + k * 2.1f; ink_star(x + cosf(a) * 16, y - 84 - B.P_RISE + sinf(a) * 4, 3.5f, a, C_MUSTARD, 1); }
		return;
	}
	float hy = head_y();
	float bob = sinf(B.t * 0.06f) * 2;
	/* body: striped bathing suit */
	uint32_t suit = col_mix(C_RED, C_WHITE, boss_flash_mix());
	ink_push(); ink_translate(x, hy + 34 + bob); ink_scale(inf * 1.2f, inf * 1.2f);
	float belly[16] = { -20, -22, 0, -25, 20, -22, 31, -6, 29, 12, 14, 24, -14, 24, -29, 12 };
	ink_blob(belly, 8, suit, 2.2f);
	ink_set_shading(0);
	for (int k = -2; k <= 2; k++) { float yy = k * 8.0f, wv = 27 - fabsf((float)k) * 4; float st[6] = { -wv, yy - 1, 0, yy + 3, wv, yy - 1 }; ink_tube(st, 3, 2.6f, C_CREAM, 0); }
	ink_set_shading(1);
	/* suspenders, belly button and a chest tuft */
	ink_line(-12, -22, -14, 20, 2.2f, C_NAVY); ink_line(12, -22, 14, 20, 2.2f, C_NAVY);
	ink_dot(-13, -2, 1.6f, C_MUSTARD); ink_dot(13, -2, 1.6f, C_MUSTARD);
	ink_stroke(-4, -21, -1, -18, 0, -22, 1.0f); ink_stroke(0, -22, 2, -18, 5, -21, 1.0f);
	ink_stroke(-2, 10, 0, 12, 2, 10, 0.8f);
	ink_pop();
	/* arms */
	float arm = B.P_ARM;
	ink_hose(x - 24, hy + 30, x - 44, hy + 26 - arm * 20, x - 40 - arm * 6, hy + 8 - arm * 26, 4, HEXC(0xf0c39a), 1.2f);
	ink_glove(x - 40 - arm * 6, hy + 6 - arm * 26, 6, -1.2f);
	if (B.state == ST_SOAP && B.timer < 30) ink_rect(x - 52 - arm * 6, hy - 6 - arm * 26, 16, 10, HEXC(0x9fd3c7), 1.2f);
	/* bubble pipe in the right hand */
	ink_hose(x + 24, hy + 30, x + 38, hy + 34, x + 30, hy + 18, 4, HEXC(0xf0c39a), 1.2f);
	ink_glove(x + 28, hy + 18, 6, 2.6f);
	ink_limb(x + 24, hy + 16, x + 8, hy + 13, 3, 3, C_BROWN, 1.0f);
	ink_circle(x + 28, hy + 10, 5, C_BROWN, 1.2f);
	draw_head(x, hy + bob - 6, inf * 1.3f, 0);
	draw_tub(x, y);
	/* suds on the rim */
	for (int k = 0; k < 7; k++) ink_circle(x - 42 + k * 14, y - 42 - B.P_RISE + sinf(B.t * 0.07f + k) * 1.5f, 7 + (k % 2) * 2, C_WHITE, 1.3f);
	/* foam wave */
	if (B.P_WAVEX > -60) {
		float wx = B.P_WAVEX;
		for (int k = 0; k < 4; k++) ink_circle(wx - 12 + k * 9, FLOOR_Y - 10 - (k % 2) * 6, 10 + (k == 1) * 4, C_WHITE, 1.6f);
		ink_ellipse(wx - 4, FLOOR_Y - 22, 9, 5, C_WHITE, 1.4f);
	}
}

static void draw_bg(void) {
	/* tiled bathhouse wall */
	gfx_set_depth(3);
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0x9fbfb2), HEXC(0x6f9488));
	ink_watercolor(11, TOP_W, TOP_H, HEXC(0x9fbfb2));
	for (int y = 0; y < 8; y++) for (int x = 0; x < 15; x++) {
		float px = x * 30 + (y & 1) * 15 - 10, py = y * 26;
		gfx_rect(px + 1, py + 1, 27, 23, col_alpha(C_CREAM, 0.12f));
	}
	ink_haze(HEXC(0x9fbfb2), 0.22f, TOP_W, TOP_H);
	gfx_set_depth(2);
	/* big round window with steam */
	ink_circle(110, 70, 46, HEXC(0xdfe9d6), 3);
	ink_line(64, 70, 156, 70, 3, C_INK); ink_line(110, 24, 110, 116, 3, C_INK);
	for (int k = 0; k < 3; k++) ink_circle(90 + k * 30 + sinf(G.frame * 0.01f + k) * 6, 60 - k * 8, 14, col_alpha(C_WHITE, 0.35f), 0);
	/* hanging towels & pipes */
	ink_haze(HEXC(0x9fbfb2), 0.12f, TOP_W, TOP_H);
	gfx_set_depth(1);
	ink_rect(0, 14, TOP_W, 7, C_MUSTARD, 1.5f);
	for (int k = 0; k < 4; k++) { float x = 200 + k * 45; ink_rect(x, 21, 26, 34 + (k % 2) * 8, k % 2 ? C_RED : C_CREAM, 1.5f); ink_line(x + 2, 40, x + 24, 40, 1, col_alpha(C_INK, 0.4f)); }
	for (int k = 0; k < 5; k++) ink_rect(20 + k * 80, 0, 8, 16, C_GREY, 1.2f);
	/* steam puffs */
	for (int k = 0; k < 6; k++) {
		float t = G.frame * 0.3f + k * 70;
		float y = FLOOR_Y - fmodf(t, 200);
		ink_dot(30 + k * 60 + sinf(t * 0.03f) * 10, y, 10 + fmodf(t, 200) * 0.06f, col_alpha(C_WHITE, 0.18f));
	}
	arena_floor(HEXC(0xe8e1cf), HEXC(0xc9c1aa), 1);
}

static void portrait(float x, float y, float s) {
	int st = B.state; B.state = 0; float ch = B.P_CHEEK; B.P_CHEEK = 0;
	draw_head(x, y, s, 0);
	B.state = st; B.P_CHEEK = ch;
}

/* ================= PHASE 4: Rubber Duck Rampage ================= */
enum { Q_IDLE = 20, Q_QUACK, Q_DUCKLINGS, Q_DRAIN, Q_CHARGE };
#define DX q[0]
#define DY q[1]   /* hop height */
#define DVY q[2]
#define BEAK q[3]
#define DRAINX q[4]
#define DRAINK q[5]
#define DEFL q[6]
#define HOMEX 300.0f

static void update_p4(void) {
	if (B.transition) {
		if (B.transition == 45) { B.DX = HOMEX; B.DY = 0; B.state = Q_IDLE; B.timer = -30; B.DRAINK = 0; }
		return;
	}
	B.BEAK *= 0.88f;
	if (B.dying) {
		B.DEFL = approachf(B.DEFL, 1, 0.01f);
		B.DY = approachf(B.DY, 0, 3);
		if (B.deathT % 6 == 0 && B.deathT < 120) { part_spawn(PT_BUBBLE, B.DX - 30, FLOOR_Y - 60, frange(-2, 0), frange(-2, -0.5f), 40, 4, C_WHITE); audio_sfx(SFX_WHOOSH, 0.3f); }
		return;
	}
	B.timer++;
	float x = B.DX, y = FLOOR_Y - B.DY;
	B.fx = x; B.fy = y - 50;
	boss_hurt(x - 32, y - 80, 18);   /* duck head */
	boss_hurt(x + 14, y - 92, 14);   /* the baron on top */
	boss_hurt(x, y - 34, 30);
	hz_rect(x - 44, y - 62, 88, 60);
	hz_circle(x - 32, y - 80, 14);
	/* bath drain vortex */
	if (B.DRAINK > 0) {
		float pull = B.DRAINK * 0.55f * boss_spd();
		if (P.body.onGround) P.body.x += P.body.x < B.DRAINX ? pull : -pull;
		hz_rect(B.DRAINX - 12, FLOOR_Y - 6, 24, 6);
		if ((B.t & 3) == 0) part_spawn(PT_BUBBLE, B.DRAINX + frange(-20, 20), FLOOR_Y - 2, 0, -0.5f, 20, 2, C_WHITE);
	}
	switch (B.state) {
	case Q_IDLE:
		B.DX = approachf(B.DX, HOMEX + sinf(B.t * 0.02f) * 30, 1.0f);
		if (B.timer >= boss_cd(40)) { int a = boss_pick(4); boss_set(Q_IDLE + a); }
		break;
	case Q_QUACK: {
		int tele = boss_cd(30);
		if (B.timer < tele) B.BEAK = 0.3f;
		if (B.timer >= tele && (B.timer - tele) % boss_cd(34) == 0 && B.count < (boss_expert() ? 3 : 2)) {
			B.BEAK = 1; audio_sfx(SFX_ROAR, 0.6f); cam_shake(2);
			int n = 16; int gap = irand(n - 4) + 2;
			for (int k = 0; k < n; k++) {
				if (k >= gap && k < gap + 3) continue; /* the way through */
				float a = PI_F * 0.5f + PI_F * k / (n - 1);
				Bullet* bl = bullet_spawn(BK_BALL, x - 46, y - 80, cosf(a) * 2.1f * boss_spd(), sinf(a) * 2.1f * boss_spd(), k == gap + 4 ? BF_PARRY : 0);
				if (bl) { bl->r = 5; bl->color = C_MUSTARD; bl->life = 300; }
			}
			part_spawn(PT_RING, x - 46, y - 80, 0, 0, 20, 30, C_MUSTARD);
			B.count++;
		}
		if (B.timer > tele + 3 * boss_cd(34) + 10) boss_set(Q_IDLE);
	} break;
	case Q_DUCKLINGS:
		if (B.timer % 26 == 10 && B.count < 3) {
			Bullet* bl = bullet_spawn(BK_DUCK, x - 40, y - 40, -1.6f * boss_spd(), -3, BF_GRAVITY | BF_BOUNCE | BF_SHOOTABLE | BF_NOCULL | (B.count == 1 ? BF_PARRY : 0));
			if (bl) { bl->r = 7; bl->hp = 5; bl->p[2] = 1.0f; bl->life = 500; }
			B.count++; audio_sfx(SFX_POP, 0.5f);
		}
		if (B.timer > 90) boss_set(Q_IDLE);
		break;
	case Q_DRAIN:
		if (B.timer == 1) { B.DRAINX = player_cx() < 150 ? 200 : 110; boss_warn(B.DRAINX - 20, FLOOR_Y - 8, 40, 8, 40); audio_sfx(SFX_BELL, 0.5f); }
		if (B.timer > 40 && B.timer < 210) B.DRAINK = approachf(B.DRAINK, 1, 0.04f); else B.DRAINK = approachf(B.DRAINK, 0, 0.05f);
		if (B.timer == 80 || B.timer == 140) throw_soap(B.timer == 140);
		if (B.timer > 230) boss_set(Q_IDLE);
		break;
	case Q_CHARGE: {
		/* the duck hops across the bath and back: run under it while it is airborne */
		int tele = boss_cd(40);
		if (B.timer < tele) { if (B.timer % 5 == 0) part_spawn(PT_SMOKE, x + 30, FLOOR_Y - 4, 1, -0.5f, 20, 4, C_WHITE); B.DX += sinf(B.timer * 0.8f) * 1.0f; break; }
		if (B.timer == tele) { B.ip[3] = -1; B.DVY = -6.5f; audio_sfx(SFX_SPRING, 0.8f); }
		float sp = 3.6f * boss_spd();
		B.DX = clampf(B.DX + B.ip[3] * sp, 60, HOMEX);
		B.DVY += 0.3f; B.DY -= B.DVY;
		if (B.DY <= 0) {
			B.DY = 0; B.DVY = -6.5f; cam_shake(4); audio_sfx(SFX_EXPLODE, 0.5f);
			part_burst(PT_DUST, x, FLOOR_Y, 6, 2, 4, C_WHITE);
			if (B.DX < 110 && B.ip[3] < 0) B.ip[3] = 1;
			else if (B.DX > HOMEX && B.ip[3] > 0) { B.DX = HOMEX; boss_set(Q_IDLE); }
		}
	} break;
	}
}

static void draw_duck(float x, float y, float defl) {
	uint32_t yel = col_mix(C_MUSTARD, C_WHITE, boss_flash_mix());
	float sq = 1 - defl * 0.6f;
	float waddle = sinf(B.t * 0.15f) * 0.05f;
	ink_shadow(x, FLOOR_Y, 48);
	ink_push(); ink_translate(x, y); ink_scale(1 + defl * 0.2f, sq); ink_rotate(waddle);
	/* tail + body */
	ink_tri(36, -40, 58, -64, 44, -26, yel, 2);
	ink_ellipse(0, -32, 48, 32, yel, 2.2f);
	ink_ellipse(6, -24, 36, 18, col_alpha(C_ORANGE, 0.35f), 0); /* belly shade */
	ink_ellipse(-8, -46, 22, 9, col_alpha(C_WHITE, 0.45f), 0);  /* shine */
	/* wing */
	ink_ellipse(12, -38, 20, 12, col_mix(yel, C_ORANGE, 0.2f), 1.6f);
	ink_hose(0, -38, 12, -30, 26, -36, 1.2f, col_alpha(C_INK, 0.5f), 0);
	/* head */
	ink_circle(-32, -78, 23, yel, 2.2f);
	ink_ellipse(-40, -86, 7, 4, col_alpha(C_WHITE, 0.6f), 0);
	float beak = B.BEAK;
	ink_tri(-52, -78, -74, -76 - beak * 6, -52, -70, C_ORANGE, 1.6f);
	ink_tri(-52, -72, -72, -68 + beak * 8, -52, -64, C_ORANGE, 1.6f);
	if (beak > 0.4f) ink_ellipse(-56, -71, 6, beak * 4, C_RED, 0);
	if (B.dying) { ink_line(-40, -86, -32, -78, 1.6f, C_INK); ink_line(-32, -86, -40, -78, 1.6f, C_INK); }
	else ink_eye(-36, -84, 5, 6.5f, -1, 0.2f, 0.25f);
	ink_limb(-28, -92, -18, -96, 2.5f, 2, C_INK, 0); /* angry brow */
	ink_pop();
	/* feet paddling */
	if (y >= FLOOR_Y - 1) for (int k = -1; k <= 1; k += 2) ink_ellipse(x + k * 18 + sinf(B.t * 0.3f + k) * 3, FLOOR_Y - 3, 12, 4, C_ORANGE, 1.3f);
}

static void draw_p4(void) {
	float x = B.DX, y = FLOOR_Y - B.DY;
	if (B.transition && B.transition <= 45) { float k = 1 - B.transition / 45.0f; ink_push(); ink_translate(x, FLOOR_Y); ink_scale(k, k); ink_translate(-x, -FLOOR_Y); }
	/* drain vortex */
	if (B.DRAINK > 0.02f) {
		ink_ellipse(B.DRAINX, FLOOR_Y + 2, 26 * B.DRAINK, 6 * B.DRAINK, col_alpha(C_INK, 0.8f), 0);
		for (int k = 0; k < 3; k++) { float a = B.t * 0.3f + k * 2.1f; ink_hose(B.DRAINX + cosf(a) * 20, FLOOR_Y + sinf(a) * 4, B.DRAINX, FLOOR_Y - 4, B.DRAINX + cosf(a + 1) * 6, FLOOR_Y + sinf(a + 1) * 2, 1.2f, col_alpha(C_WHITE, 0.8f * B.DRAINK), 0); }
		ink_dot(B.DRAINX, FLOOR_Y, 3, C_GREY);
	}
	draw_duck(x, y, B.DEFL);
	/* soggy angry baron riding on top */
	float by = y - 74 - (1 - B.DEFL) * 14 + sinf(B.t * 0.15f) * 1.5f;
	if (B.dying && B.deathT > 60) { float k = clampf((B.deathT - 60) / 30.0f, 0, 1); by = lerpf(by, FLOOR_Y - 30, k); x += k * 50; }
	ink_ellipse(x + 14, by + 6, 14, 10, C_RED, 1.6f);
	for (int k = -1; k <= 1; k++) ink_line(x + 2, by + 6 + k * 4, x + 26, by + 6 + k * 4, 1.4f, C_CREAM);
	ink_hose(x + 4, by + 2, x - 6, by - 6, x - 2, by - 14 - B.BEAK * 6, 3, HEXC(0xf0c39a), 1.1f);
	ink_glove(x - 2, by - 16 - B.BEAK * 6, 4.5f, -1.4f);
	{
		float cheek = B.P_CHEEK; B.P_CHEEK = 0.3f;
		int st = B.state; B.state = ST_IDLE;
		draw_head(x + 14, by - 12, 0.62f, B.dying && B.deathT > 60);
		B.state = st; B.P_CHEEK = cheek;
	}
	/* water drips off the baron */
	if ((B.t % 20) == 0) part_spawn(PT_INK, x + 14 + frange(-8, 8), by, 0, 0.5f, 20, 1.4f, HEXC(0x9fd3e0));
	if (B.dying && B.deathT > 90) for (int k = 0; k < 3; k++) { float a = B.t * 0.1f + k * 2.1f; ink_star(x + 14 + cosf(a) * 14, by - 34 + sinf(a) * 4, 3.5f, a, C_MUSTARD, 1); }
	if (B.transition && B.transition <= 45) ink_pop();
}

const BossDef BOSS_BUBBLES = {
	"Baron Bubbles", "The Sudsy Aristocrat", "\"A gentleman never fights... dry!\"", "The Steam Baths",
	1900, 115, SONG_BOSS1, 0, init, update, draw, draw_bg, NULL, portrait
};
