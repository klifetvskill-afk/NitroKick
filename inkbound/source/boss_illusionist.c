/*
 * boss_illusionist.c - Boss 5 (final): THE GRAND ILLUSIONIST, "Master of Mirage".
 * Arena: the big top of a travelling circus.
 *  Phase 1 - card fans, dove flocks, vanishing teleports.
 *  Phase 2 - Hall of Mirrors: three copies float on stage; only the real one
 *            casts a shadow and takes damage. Fakes throw harmless ghost cards.
 *  Phase 3 - Grand Finale: he becomes a giant living top hat with huge
 *            gloves that slam the floor, sweeping spotlights and rabbits.
 *  Death   - takes a bow and is swallowed by his own hat. Ta-da!
 */
#include "boss.h"
#include "player.h"
#include "projectile.h"
#include "particles.h"
#include "audio.h"

enum { ST_IDLE, ST_CARDS, ST_DOVES, ST_TELE, ST_MIRROR, ST_SLAM, ST_LIGHTS, ST_RABBITS };
#define P_GX     p[0]  /* glove positions (phase 3) */
#define P_GY     p[1]
#define P_FADE   p[2]
#define P_TX     p[3]
#define P_TY     p[4]
#define P_C0     p[5]  /* mirror copies x */
#define P_C1     p[6]
#define P_C2     p[7]
#define P_HATY   p[8]
#define P_LIGHTX p[9]
#define P_BOW    p[10]

static void init(void) {
	B.x = 300; B.y = FLOOR_Y - 60;
	B.P_TX = 300; B.P_TY = FLOOR_Y - 60;
	B.P_FADE = 1;
	B.ip[0] = 1; /* index of the real copy */
	boss_set(ST_IDLE); B.timer = -30;
}

static float copy_x(int i) { return i == 0 ? B.P_C0 : (i == 1 ? B.P_C1 : B.P_C2); }
static void update_p4(void);
static void draw_p4(void);
static void draw(void);

static void throw_cards(float x, float y, int fake) {
	int n = fake ? 3 : (int)diff_mul(3, 5, 6);
	float base = atan2f(player_cy() - y, player_cx() - x);
	for (int k = 0; k < n; k++) {
		float a = base + (k - (n - 1) * 0.5f) * 0.22f;
		Bullet* b = bullet_spawn(BK_CARD, x, y, cosf(a) * 3.0f * boss_spd(), sinf(a) * 3.0f * boss_spd(), fake ? BF_FAKE : ((k == n / 2 && irand(2)) ? BF_PARRY : 0));
		if (b) { b->r = 5; b->vrot = 0.3f; }
	}
	audio_sfx(SFX_SHOT, 0.5f);
}

static void update(void) {
	B.fx = B.x; B.fy = B.y - 20;
	if (B.intro) return;
	if (B.phase == 4) { update_p4(); return; }
	if (B.dying) {
		B.P_BOW = approachf(B.P_BOW, 1, 0.03f);
		if (B.deathT > 70) B.P_HATY = approachf(B.P_HATY, 1, 0.02f);
		if (B.deathT == 150) { part_burst(PT_SMOKE, B.x, FLOOR_Y - 30, 16, 2.5f, 8, C_CREAM); part_burst(PT_CONFETTI, B.x, FLOOR_Y - 40, 30, 4, 4, C_PINK); audio_sfx(SFX_MAGIC, 1); }
		B.y = approachf(B.y, FLOOR_Y - 60, 2);
		return;
	}
	if (B.transition) {
		B.x = approachf(B.x, 260, 3); B.y = approachf(B.y, FLOOR_Y - 60, 3); B.P_FADE = 1;
		if (B.phase == 3 && B.transition == 40) { part_burst(PT_SMOKE, B.x, B.y, 20, 3, 8, C_CREAM); audio_sfx(SFX_MAGIC, 1); B.P_GX = B.x - 60; B.P_GY = 80; }
		return;
	}
	B.timer++;
	if (B.phase == 1) {
		if (B.P_FADE > 0.5f) boss_hurt(B.x, B.y - 12, 30);
	} else if (B.phase == 2) {
		float rx = copy_x(B.ip[0]);
		boss_hurt(rx, B.y - 12, 30);
	} else {
		B.x = lerpf(B.x, 250 + sinf(B.t * 0.01f) * 40, 0.03f);
		B.y = FLOOR_Y - 70;
		boss_hurt(B.x, B.y - 10, 36);
		hz_rect(B.x - 32, B.y - 40, 64, FLOOR_Y - B.y + 40);
	}

	switch (B.state) {
	case ST_IDLE:
		B.x = lerpf(B.x, B.P_TX, 0.08f); B.y = lerpf(B.y, B.P_TY + sinf(B.t * 0.05f) * 6, 0.08f);
		if (B.phase == 2) { B.P_C0 = lerpf(B.P_C0, 90, 0.08f); B.P_C1 = lerpf(B.P_C1, 200, 0.08f); B.P_C2 = lerpf(B.P_C2, 310, 0.08f); }
		if (B.timer >= boss_cd(B.phase == 1 ? 50 : 45)) {
			int a = boss_pick(3);
			if (B.phase == 1) boss_set(a == 1 ? ST_CARDS : a == 2 ? ST_DOVES : ST_TELE);
			else if (B.phase == 2) boss_set(a == 1 ? ST_MIRROR : a == 2 ? ST_DOVES : ST_MIRROR);
			else boss_set(a == 1 ? ST_SLAM : a == 2 ? ST_LIGHTS : ST_RABBITS);
		}
		break;
	case ST_CARDS:
		if (B.timer == 20 || B.timer == 45 || (boss_expert() && B.timer == 70)) throw_cards(B.x - 16, B.y - 6, 0);
		if (B.timer > 85) boss_set(ST_IDLE);
		break;
	case ST_DOVES: {
		int n = (int)diff_mul(3, 4, 6);
		if (B.timer >= 20 && (B.timer - 20) % 12 == 0 && B.count < n) {
			float y = FLOOR_Y - 20 - (B.count % 3) * 36;
			float sx = B.phase == 2 ? copy_x(B.ip[0]) : B.x;
			Bullet* b = bullet_spawn(BK_DOVE, sx, B.y - 30, -2.4f * boss_spd(), (y - (B.y - 30)) / 40.0f, (B.count == n - 1) ? BF_PARRY : 0);
			if (b) { b->r = 6; b->ay = -b->vy / 40.0f; }
			B.count++; audio_sfx(SFX_WHOOSH, 0.4f);
		}
		for (int i = 0; i < MAX_BULLETS; i++) { Bullet* b = &g_bullets[i]; if (b->active && b->kind == BK_DOVE && b->t >= 40) { b->ay = 0; b->vy = 0; } }
		if (B.timer > 20 + n * 12 + 30) boss_set(ST_IDLE);
	} break;
	case ST_TELE:
		if (B.timer < 20) B.P_FADE = 1 - B.timer / 20.0f;
		if (B.timer == 20) {
			part_burst(PT_SMOKE, B.x, B.y, 10, 2, 7, C_CREAM); audio_sfx(SFX_MAGIC, 0.7f);
			B.P_TX = player_cx() < 200 ? frange(250, 340) : frange(60, 150);
			B.P_TY = FLOOR_Y - frange(50, 110);
			B.x = B.P_TX; B.y = B.P_TY;
		}
		if (B.timer > 30) B.P_FADE = clampf((B.timer - 30) / 15.0f, 0, 1);
		if (B.timer == 45) { part_burst(PT_STAR, B.x, B.y, 8, 3, 4, C_MUSTARD); throw_cards(B.x, B.y, 0); }
		if (B.timer > 60) boss_set(ST_IDLE);
		break;
	case ST_MIRROR:
		/* shuffle: copies spin around and the real one is swapped */
		if (B.timer == 1) { B.ip[0] = irand(3); audio_sfx(SFX_MAGIC, 0.6f); }
		if (B.timer < 40) {
			float a = B.timer * 0.16f;
			B.P_C0 = 200 + cosf(a) * 110; B.P_C1 = 200 + cosf(a + 2.09f) * 110; B.P_C2 = 200 + cosf(a + 4.19f) * 110;
		}
		if (B.timer == 50 || B.timer == 80) for (int i = 0; i < 3; i++) throw_cards(copy_x(i), B.y - 6, i != B.ip[0]);
		if (B.timer > 100) boss_set(ST_IDLE);
		break;
	case ST_SLAM: {
		/* a glove rises above the player, then slams */
		int tele = boss_cd(36);
		if (B.timer < tele) { B.P_GX = lerpf(B.P_GX, player_cx(), 0.12f); B.P_GY = lerpf(B.P_GY, 50, 0.1f); if (B.timer == tele - 18) boss_warn(B.P_GX - 18, FLOOR_Y - 30, 36, 30, 18); }
		else if (B.timer < tele + 10) { B.P_GY = approachf(B.P_GY, FLOOR_Y - 18, 16); if (B.P_GY >= FLOOR_Y - 18 && B.count == 0) { B.count = 1; cam_shake(6); audio_sfx(SFX_EXPLODE, 0.8f); part_burst(PT_DUST, B.P_GX, FLOOR_Y, 10, 3, 5, C_SEPIA);
			for (int k = -1; k <= 1; k += 2) { Bullet* b = bullet_spawn(BK_STAR, B.P_GX, FLOOR_Y - 8, k * 2.5f * boss_spd(), 0, k == 1 ? BF_PARRY : 0); if (b) b->r = 6; } } }
		else B.P_GY = approachf(B.P_GY, 80, 3);
		if (B.timer >= tele) hz_circle(B.P_GX, B.P_GY, 16);
		if (B.timer > tele + 45) { boss_set(ST_IDLE); if (boss_expert() && irand(2)) boss_set(ST_SLAM); }
	} break;
	case ST_LIGHTS: {
		int n = (int)diff_mul(2, 3, 3);
		int tele = boss_cd(42);
		if (B.timer == 1) {
			B.ip[1] = irand(400);
			for (int k = 0; k < n; k++) { float x = fmodf(B.ip[1] + k * 130.0f, 360) + 10; boss_warn(x, 0, 30, FLOOR_Y, tele); B.ip[2 + k] = (int)x; }
			audio_sfx(SFX_BELL, 0.5f);
		}
		if (B.timer >= tele && B.timer < tele + 40) for (int k = 0; k < n; k++) hz_rect((float)B.ip[2 + k], 0, 30, FLOOR_Y);
		if (B.timer == tele) audio_sfx(SFX_MAGIC, 0.8f);
		if (B.timer > tele + 50) boss_set(ST_IDLE);
	} break;
	case ST_RABBITS:
		if (B.timer % boss_cd(26) == 5 && B.count < 3) {
			Bullet* b = bullet_spawn(BK_RABBIT, B.x - 20, B.y - 50, -frange(1.4f, 2.2f) * boss_spd(), -4, BF_GRAVITY | BF_BOUNCE | BF_NOCULL | BF_SHOOTABLE | (B.count == 1 ? BF_PARRY : 0));
			if (b) { b->r = 7; b->hp = 6; b->p[2] = 1.0f; b->life = 400; }
			B.count++; audio_sfx(SFX_SPRING, 0.5f);
		}
		if (B.timer > 100) boss_set(ST_IDLE);
		break;
	}
	/* rabbits keep hopping with the same height */
	for (int i = 0; i < MAX_BULLETS; i++) { Bullet* b = &g_bullets[i]; if (b->active && b->kind == BK_RABBIT && b->vy < 0 && b->vy > -1 && b->y > FLOOR_Y - 20) b->vy = -4.5f; }
}

static void draw_magician(float x, float y, float alpha, int real, float bow) {
	float fl = real ? boss_flash_mix() : 0;
	float a = alpha;
	if (!real) a *= 0.55f + 0.25f * sinf(B.t * 0.4f + x);
	if (real) ink_shadow(x, FLOOR_Y, 22);
	ink_set_alpha(a);
	ink_push(); ink_translate(x, y); ink_rotate(bow * 0.5f); ink_scale(1.25f, 1.25f);
	float w1 = sinf(B.t * 0.1f) * 3, w2 = cosf(B.t * 0.1f) * 3;
	/* cape: dark outside, red lining, billowing */
	float cape[12] = { -9, -26, 9, -26, 24, 6, 28 + w1, 34, 0, 30, -28 + w2, 34 };
	ink_blob(cape, 6, HEXC(0x2a1420), 1.8f);
	float lining[10] = { -7, -22, 7, -22, 18, 10, 0, 26, -18, 10 };
	ink_blob(lining, 5, HEXC(0xa02434), 0);
	/* legs */
	{ float L1[6] = { -4, 14, -6, 24, -8, 34 }, L2[6] = { 4, 14, 6, 24, 8, 34 }; ink_tube(L1, 3, 4, C_INK, 0); ink_tube(L2, 3, 4, C_INK, 0); }
	ink_ellipse(-10, 34, 5, 2.4f, C_INK, 0.8f); ink_ellipse(10, 34, 5, 2.4f, C_INK, 0.8f);
	/* tail-coat */
	float coat[14] = { -10, -16, 10, -16, 12, 0, 9, 14, 3, 22, -3, 22, -9, 14 };
	ink_blob(coat, 7, col_mix(HEXC(0x231c2a), C_WHITE, fl), 1.6f);
	float shirt[8] = { -3.6f, -16, 3.6f, -16, 1.8f, 4, -1.8f, 4 };
	ink_blob(shirt, 4, C_WHITE, 0.6f);
	float lapL[8] = { -3.6f, -16, -9, -12, -5, 2, -1.8f, 4 }, lapR[8] = { 3.6f, -16, 9, -12, 5, 2, 1.8f, 4 };
	ink_blob(lapL, 4, HEXC(0x3a3046), 0.8f); ink_blob(lapR, 4, HEXC(0x3a3046), 0.8f);
	ink_dot(0, -4, 0.9f, C_INK); ink_dot(0, 0, 0.9f, C_INK);
	{ float bt1[8] = { 0, -14, -5.5f, -16.5f, -5.5f, -11.5f, 0, -13 }, bt2[8] = { 0, -14, 5.5f, -16.5f, 5.5f, -11.5f, 0, -13 }; ink_blob(bt1, 4, C_RED, 0.6f); ink_blob(bt2, 4, C_RED, 0.6f); }
	/* arms: one on the hip, one raising the wand */
	{ float A1[6] = { -9, -12, -20, -6, -18, 6 }; ink_tube(A1, 3, 3.4f, HEXC(0x231c2a), 1); }
	ink_glove(-18, 7, 4.6f, 2.5f);
	{ float A2[6] = { 9, -12, 20, -20, 24, -30 }; ink_tube(A2, 3, 3.4f, HEXC(0x231c2a), 1); }
	ink_glove(24, -31, 4.6f, -1);
	ink_limb(24, -31, 34, -46, 2.6f, 2.6f, C_INK, 0.8f);
	ink_limb(32.5f, -43.6f, 34, -46, 2.8f, 2.8f, C_WHITE, 0.6f);
	if ((B.t / 6) % 3 == 0) ink_star(35, -48, 3.2f, B.t * 0.2f, C_MUSTARD, 0.6f);
	/* long angular head with goatee */
	float face[14] = { -9, -44, 9, -44, 11, -34, 8, -24, 3, -15, -3, -15, -8, -24 };
	ink_blob(face, 7, col_mix(HEXC(0xe8d6c0), C_WHITE, fl), 1.6f);
	{ float gt[8] = { -3.5f, -17, 3.5f, -17, 1, -9, -1, -9 }; ink_blob(gt, 4, HEXC(0x2a1a14), 0.8f); }
	{ float s1[6] = { -9, -42, -11, -34, -9.5f, -27 }, s2[6] = { 9, -42, 11, -34, 9.5f, -27 }; ink_tube(s1, 3, 2.6f, HEXC(0x2a1a14), 0); ink_tube(s2, 3, 2.6f, HEXC(0x2a1a14), 0); }
	for (int e = -1; e <= 1; e += 2) {
		ink_ellipse(e * 4.4f, -35, 3.4f, 2.9f, C_WHITE, 1.0f);
		for (int k = 0; k < 8; k++) { float t = k / 8.0f, an = B.t * 0.2f * e + t * 9; ink_dot(e * 4.4f + cosf(an) * t * 2.6f, -35 + sinf(an) * t * 2.2f, 0.6f, k % 2 ? C_PINK : C_INK); }
		float br[6] = { e * 1.0f, -38, e * 4.5f, -41.5f, e * 9.0f, -40.5f }; ink_curve(br, 3, 1.5f, e < 0 ? 1.2f : 0.5f, e < 0 ? 0.5f : 1.2f);
	}
	{ float nose[8] = { -1.2f, -34, 2.4f, -33, 3.4f, -27, 0, -28 }; ink_blob(nose, 4, col_mix(HEXC(0xd8b8a0), C_WHITE, fl), 0.9f); }
	{ float m1[8] = { 0, -24.5f, -6, -27, -11, -23.5f, -12, -25.5f }, m2[8] = { 0, -24.5f, 6, -27, 11, -23.5f, 12, -25.5f }; ink_curve(m1, 4, 1.8f, 1, 0.6f); ink_curve(m2, 4, 1.8f, 1, 0.6f); }
	{ float mo[8] = { -4, -21.5f, 4, -21.5f, 2.5f, -19, -2.5f, -19 }; ink_blob(mo, 4, HEXC(0x2a0c0a), 0.6f); ink_teeth(-3, 3, -21.6f, 1.1f, 4); }
	/* tall top hat */
	float brim[8] = { -15, -46, 15, -46, 15, -43, -15, -43 };
	ink_blob(brim, 4, C_INK, 1);
	float hat[10] = { -10, -45, -11, -60, -10, -76, 10, -76, 11, -60 };
	ink_blob(hat, 5, HEXC(0x231c2a), 1.2f);
	{ float band[8] = { -10.4f, -52, 10.4f, -52, 10.2f, -46, -10.2f, -46 }; ink_blob(band, 4, C_PURPLE, 0.7f); }
	ink_pop();
	ink_set_alpha(1);
}

static void draw(void) {
	if (B.phase == 4) {
		if (B.transition > 45) { B.phase = 3; B.transition = 0; ink_push(); ink_translate(frange(-2, 2), frange(-2, 2)); draw(); ink_pop(); B.phase = 4; B.transition = 46; return; }
		draw_p4(); return;
	}
	if (B.dying) {
		float k = B.P_HATY;
		if (k < 0.95f) draw_magician(B.x, B.y + k * 40, 1 - k, 1, B.P_BOW);
		/* the hat swallowing him */
		ink_push(); ink_translate(B.x, FLOOR_Y - 10 - (1 - k) * 60); ink_rotate(k * B.deathT * 0.05f * (B.deathT < 150));
		if (B.deathT < 150) { ink_rect(-26, -6, 52, 8, C_INK, 1.5f); ink_rect(-18, -50 * k, 36, 50 * k, C_INK, 1.5f); }
		ink_pop();
		if (B.deathT >= 150) { ink_limb(B.x - 10, FLOOR_Y - 3, B.x + 14, FLOOR_Y - 6, 2.5f, 2.5f, C_INK, 0.8f); ink_dot(B.x + 14, FLOOR_Y - 6, 2.5f, C_WHITE);
			ink_title_card(B.x - 30, FLOOR_Y - 70, 60, 22); ink_text(B.x, FLOOR_Y - 64, 11, C_RED, ALIGN_CENTER, "TA-DA!"); }
		return;
	}
	if (B.phase == 1 || B.transition) { draw_magician(B.x, B.y, B.P_FADE, 1, 0); return; }
	if (B.phase == 2) { for (int i = 0; i < 3; i++) draw_magician(copy_x(i), B.y, 1, i == B.ip[0], 0); return; }
	/* phase 3: giant living top hat */
	float x = B.x, y = B.y;
	uint32_t body = col_mix(C_INK, C_WHITE, boss_flash_mix());
	ink_shadow(x, FLOOR_Y, 40);
	ink_rect(x - 44, FLOOR_Y - 12, 88, 12, body, 2);
	ink_rect(x - 32, y - 66, 64, FLOOR_Y - 12 - (y - 66), body, 2);
	ink_rect(x - 32, y - 14, 64, 14, C_PURPLE, 1.5f);
	/* eyes in the hat band */
	float lx = clampf((player_cx() - x) / 150, -1, 1);
	ink_eye(x - 12, y - 7, 6, 6, lx, 0, 0.2f + 0.2f * sinf(B.t * 0.05f));
	ink_eye(x + 12, y - 7, 6, 6, lx, 0, 0.2f + 0.2f * sinf(B.t * 0.05f));
	/* toothy grin in the hat */
	ink_ellipse(x, y + 26, 22, 10, C_RED, 1.5f);
	for (int k = 0; k < 5; k++) ink_tri(x - 18 + k * 8, y + 18, x - 14 + k * 8, y + 25, x - 10 + k * 8, y + 18, C_CREAM, 0.8f);
	ink_dot(x + 22, y - 50, 4, col_alpha(C_WHITE, 0.25f));
	/* giant gloves */
	ink_glove(B.P_GX, B.P_GY, 16, PI_F / 2);
	ink_glove(x + 52, y + 20 + sinf(B.t * 0.07f) * 8, 13, 0.5f);
	/* spotlights */
	if (B.state == ST_LIGHTS && B.timer >= boss_cd(42) && B.timer < boss_cd(42) + 40) {
		int n = (int)diff_mul(2, 3, 3);
		for (int k = 0; k < n; k++) { float lx2 = (float)B.ip[2 + k]; gfx_tri3(lx2 + 15, -10, col_alpha(C_CREAM, 0.8f), lx2 - 6, FLOOR_Y, col_alpha(C_CREAM, 0.5f), lx2 + 36, FLOOR_Y, col_alpha(C_CREAM, 0.5f)); }
	}
}

static void draw_bg(void) {
	gfx_set_depth(3);
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0x3a2440), HEXC(0x1c1220));
	ink_watercolor(15, TOP_W, TOP_H, HEXC(0x3a2440));
	/* tent stripes converging to the top */
	for (int k = 0; k < 12; k++) {
		float x0 = k * 40.0f - 20;
		if (k % 2) gfx_tri(200, -40, x0, FLOOR_Y, x0 + 40, FLOOR_Y, col_alpha(C_RED, 0.35f));
	}
	ink_haze(HEXC(0x3a2440), 0.22f, TOP_W, TOP_H);
	gfx_set_depth(2);
	/* audience silhouettes */
	for (int k = 0; k < 20; k++) { float x = k * 21.0f + 5; float bob = sinf(G.frame * 0.05f + k) * 1.5f; ink_dot(x, 186 + bob, 9, HEXC(0x140c16)); ink_dot(x, 172 + bob, 6, HEXC(0x140c16)); }
	ink_haze(HEXC(0x3a2440), 0.12f, TOP_W, TOP_H);
	gfx_set_depth(1);
	/* bunting */
	for (int k = 0; k < 14; k++) ink_tri(k * 30, 10, k * 30 + 15, 24, k * 30 + 30, 10, k % 3 == 0 ? C_MUSTARD : (k % 3 == 1 ? C_RED : C_CREAM), 1);
	ink_line(0, 10, TOP_W, 10, 1.5f, C_INK);
	arena_floor(HEXC(0xb8422e), HEXC(0x7a2a20), 1);
	gfx_rect(0, FLOOR_Y + 2, TOP_W, 3, C_MUSTARD);
}

static void portrait(float x, float y, float s) {
	ink_push(); ink_translate(x, y); ink_scale(s, s);
	ink_ellipse(0, 0, 11, 13, HEXC(0xe8d6c0), 1.6f);
	ink_ring(-4.5f, -2, 3.5f, 1.2f, C_INK); ink_ring(4.5f, -2, 3.5f, 1.2f, C_INK);
	ink_hose(0, 6, -7, 3, -13, 8, 1.8f, C_INK, 0); ink_hose(0, 6, 7, 3, 13, 8, 1.8f, C_INK, 0);
	ink_rect(-15, -14, 30, 4, C_INK, 1); ink_rect(-10, -40, 20, 27, C_INK, 1); ink_rect(-10, -20, 20, 5, C_PURPLE, 0);
	ink_pop();
}

/* ================= PHASE 4: The Final Trick ================= */
enum { Q_IDLE = 20, Q_SPIRAL, Q_SAWS, Q_BEAM, Q_DOVES };
#define FCX 230.0f
#define FCY 82.0f
#define BEAMX q[0]
#define BEAMK q[1]
#define HAND q[2]
#define CRACK q[3]
#define SPIRAL q[4]
#define APPEAR q[5]

static void update_p4(void) {
	if (B.transition) {
		if (B.transition == 45) { B.state = Q_IDLE; B.timer = -30; B.APPEAR = 0; B.BEAMK = 0; }
		return;
	}
	B.APPEAR = approachf(B.APPEAR, 1, 0.025f);
	B.SPIRAL += 0.05f;
	if (B.dying) {
		B.CRACK = approachf(B.CRACK, 1, 0.012f);
		B.BEAMK = 0;
		if (B.deathT > 90 && B.deathT % 5 == 0 && B.deathT < 150) part_spawn(PT_DEBRIS, FCX + frange(-60, 60), FCY + frange(-50, 50), frange(-1, 1), frange(0, 2), 80, 7, irand(2) ? HEXC(0xbfe1ea) : C_CREAM);
		if (B.deathT == 150) { part_burst(PT_CONFETTI, FCX, FCY, 40, 4, 4, C_PINK); audio_sfx(SFX_MAGIC, 1); }
		return;
	}
	B.timer++;
	float fy = FCY + sinf(B.t * 0.03f) * 6;
	B.fx = FCX; B.fy = fy;
	boss_hurt(FCX, fy, 36);
	/* the beam */
	if (B.BEAMK > 0.5f) hz_rect(B.BEAMX - 11, fy, 22, FLOOR_Y - fy);
	switch (B.state) {
	case Q_IDLE:
		if (B.timer >= boss_cd(36)) { int a = boss_pick(4); boss_set(Q_IDLE + a); }
		break;
	case Q_SPIRAL:
		if (B.timer > 20 && B.timer < 150 && B.timer % 6 == 0) {
			for (int arm = 0; arm < 3; arm++) {
				float a = B.timer * 0.07f * (B.ip[0] ? 1 : -1) + arm * TAU_F / 3;
				Bullet* bl = bullet_spawn(BK_CARD, FCX, fy, cosf(a) * 2.0f * boss_spd(), sinf(a) * 2.0f * boss_spd(), (B.count % 10 == 9) ? BF_PARRY : 0);
				if (bl) { bl->r = 5; bl->vrot = 0.25f; }
				B.count++;
			}
		}
		if (B.timer == 1) B.ip[0] = irand(2);
		if (B.timer > 170) boss_set(Q_IDLE);
		break;
	case Q_SAWS:
		/* giant spinning card-saws roll along the stage */
		if (B.timer % boss_cd(42) == 10 && B.count < 3) {
			int fromLeft = B.count == 1;
			Bullet* bl = bullet_spawn(BK_CARD, fromLeft ? -20 : TOP_W + 20, FLOOR_Y - 13, (fromLeft ? 2.8f : -2.8f) * boss_spd(), 0, BF_NOCULL);
			if (bl) { bl->r = 12; bl->vrot = fromLeft ? 0.35f : -0.35f; bl->life = 260; bl->p[3] = 1; }
			boss_warn(fromLeft ? 0 : TOP_W - 30, FLOOR_Y - 26, 30, 26, 20);
			B.count++; audio_sfx(SFX_WHOOSH, 0.6f);
		}
		if (B.timer > 150) boss_set(Q_IDLE);
		break;
	case Q_BEAM: {
		/* hypnotic beam from the eyes slowly follows the player */
		int tele = boss_cd(40);
		if (B.timer == 1) { B.BEAMX = player_cx(); audio_sfx(SFX_MAGIC, 0.7f); }
		if (B.timer < tele) { B.BEAMK = 0.3f; B.BEAMX = lerpf(B.BEAMX, player_cx(), 0.05f); }
		else if (B.timer < tele + 110) { B.BEAMK = 1; B.BEAMX = approachf(B.BEAMX, player_cx(), 1.05f * boss_spd()); if (B.timer % 10 == 0) audio_sfx(SFX_TICK, 0.3f); }
		else B.BEAMK = 0;
		if (B.timer == tele + 40) { Bullet* bl = bullet_aimed(BK_STAR, FCX, fy, 2.0f, BF_PARRY); if (bl) bl->r = 6; }
		if (B.timer > tele + 120) boss_set(Q_IDLE);
	} break;
	case Q_DOVES:
		B.HAND = sinf(B.timer * 0.1f);
		if (B.timer % 14 == 5 && B.count < (int)diff_mul(4, 5, 7)) {
			int fromLeft = B.count & 1;
			float y = FLOOR_Y - 18 - irand(3) * 34;
			Bullet* bl = bullet_spawn(BK_DOVE, fromLeft ? -10 : TOP_W + 10, y, (fromLeft ? 2.6f : -2.6f) * boss_spd(), 0, (B.count == 3) ? BF_PARRY : 0);
			if (bl) bl->r = 6;
			B.count++; audio_sfx(SFX_WHOOSH, 0.3f);
		}
		if (B.timer > 110) boss_set(Q_IDLE);
		break;
	}
}

static void draw_p4(void) {
	float a = B.transition ? 1 - B.transition / 45.0f : B.APPEAR;
	float fy = FCY + sinf(B.t * 0.03f) * 6;
	float crack = B.CRACK;
	float fl = boss_flash_mix();
	/* beam (behind the face) */
	if (B.BEAMK > 0.01f && !B.dying) {
		if (B.BEAMK < 0.5f) { ink_line(B.BEAMX, fy, B.BEAMX, FLOOR_Y, 1.2f, col_alpha(C_PINK, (B.timer / 4) % 2 ? 0.9f : 0.3f)); }
		else {
			gfx_tri3(FCX - 10, fy, col_alpha(C_PINK, 0.8f), B.BEAMX - 13, FLOOR_Y, col_alpha(C_PINK, 0.5f), B.BEAMX + 13, FLOOR_Y, col_alpha(C_PINK, 0.5f));
			gfx_tri3(FCX + 10, fy, col_alpha(C_PINK, 0.8f), FCX - 10, fy, col_alpha(C_PINK, 0.8f), B.BEAMX + 13, FLOOR_Y, col_alpha(C_PINK, 0.5f));
			for (int k = 0; k < 4; k++) ink_ring(B.BEAMX, FLOOR_Y - fmodf(B.t * 3 + k * 30, 120), 10, 1.2f, col_alpha(C_WHITE, 0.6f));
		}
	}
	ink_push(); ink_translate(FCX, fy); ink_scale(a, a);
	/* giant top hat */
	ink_rect(-58, -64, 116, 12, C_INK, 2);
	ink_rect(-40, -132, 80, 70, C_INK, 2);
	ink_rect(-40, -80, 80, 12, C_PURPLE, 1.5f);
	ink_ellipse(24, -120, 6, 10, col_alpha(C_WHITE, 0.2f), 0);
	/* face */
	uint32_t skin = col_mix(HEXC(0xe8d6c0), C_WHITE, fl);
	ink_ellipse(0, 0, 58, 64, skin, 2.6f);
	ink_ellipse(-34, 18, 12, 8, col_alpha(C_PINK, 0.35f), 0); ink_ellipse(34, 18, 12, 8, col_alpha(C_PINK, 0.35f), 0);
	/* hypnotic spiral eyes */
	for (int e = -1; e <= 1; e += 2) {
		ink_circle(e * 22, -12, 15, C_WHITE, 2);
		for (int k = 0; k < 18; k++) { float t = k / 18.0f, ang = B.SPIRAL * 6 * e + t * 12; ink_dot(e * 22 + cosf(ang) * t * 13, -12 + sinf(ang) * t * 13, 1.6f, k % 2 ? C_PINK : C_INK); }
	}
	ink_limb(-40, -34, -10, -28, 4, 3, C_INK, 0); ink_limb(10, -28, 40, -34, 3, 4, C_INK, 0);
	/* curly moustache & grin */
	ink_hose(0, 22, -20, 14, -38, 26, 5, C_INK, 0); ink_hose(0, 22, 20, 14, 38, 26, 5, C_INK, 0);
	ink_circle(-38, 22, 4, C_INK, 0); ink_circle(38, 22, 4, C_INK, 0);
	ink_ellipse(0, 40, 22, 10 + (B.state == Q_SPIRAL ? 4 : 0), C_RED, 1.6f);
	for (int k = 0; k < 6; k++) ink_rect(-18 + k * 6, 31, 5, 6, C_CREAM, 0.6f);
	/* mirror cracks on death */
	if (crack > 0.05f) {
		for (int k = 0; k < 6; k++) { float an = k * 1.05f + 0.3f, l = 70 * crack; ink_line(0, 0, cosf(an) * l, sinf(an) * l, 2, C_INK); ink_line(cosf(an) * l * 0.5f, sinf(an) * l * 0.5f, cosf(an + 0.4f) * l * 0.7f, sinf(an + 0.4f) * l * 0.7f, 1.2f, C_INK); }
	}
	ink_pop();
	/* gloved hands conducting the show */
	float h = sinf(B.t * 0.05f) * 8 + B.HAND * 12;
	ink_glove(FCX - 100 * a, fy + 40 + h, 13 * a, 0.3f);
	ink_glove(FCX + 100 * a, fy + 40 - h, 13 * a, PI_F - 0.3f);
	if (B.dying && B.deathT >= 150) { ink_title_card(FCX - 36, FLOOR_Y - 60, 72, 24); ink_text(FCX, FLOOR_Y - 54, 12, C_RED, ALIGN_CENTER, "TA-DA!"); }
}

const BossDef BOSS_ILLUSIONIST = {
	"The Grand Illusionist", "Master of Mirage", "\"Now you see me... now you're DONE!\"", "The Big Top",
	2450, 140, SONG_BOSS5, 0, init, update, draw, draw_bg, NULL, portrait
};
