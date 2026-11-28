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
	if (B.intro) return;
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
		if (B.P_FADE > 0.5f) boss_hurt(B.x, B.y, 22);
	} else if (B.phase == 2) {
		float rx = copy_x(B.ip[0]);
		boss_hurt(rx, B.y, 22);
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
	uint32_t flash = real ? 0 : 0;
	(void)flash;
	float fl = real ? boss_flash_mix() : 0;
	float a = alpha;
	if (!real) a *= 0.55f + 0.25f * sinf(B.t * 0.4f + x);
	if (real) ink_shadow(x, FLOOR_Y, 20);
	ink_push(); ink_translate(x, y); ink_rotate(bow * 0.5f);
	/* cape */
	float cape[10] = { -10, -26, 10, -26, 26, 30 + sinf(B.t * 0.1f) * 3, 0, 36, -26, 30 + cosf(B.t * 0.1f) * 3 };
	ink_poly(cape, 5, col_alpha(HEXC(0x5a1a2a), a), 1.8f);
	/* body (tux) */
	ink_ellipse(0, 4, 13, 22, col_alpha(col_mix(C_INK, C_WHITE, fl), a), 1.5f);
	ink_tri(-5, -16, 0, 6, 5, -16, col_alpha(C_WHITE, a), 0);
	ink_tri(0, -14, -5, -10, 0, -8, col_alpha(C_RED, a), 0); ink_tri(0, -14, 5, -10, 0, -8, col_alpha(C_RED, a), 0);
	/* arms & wand */
	ink_hose(-10, -10, -24, -6, -22, 8, 3, col_alpha(C_INK, a), 0);
	ink_glove(-22, 8, 5, 2.5f);
	ink_hose(10, -10, 22, -18, 26, -28, 3, col_alpha(C_INK, a), 0);
	ink_glove(26, -28, 5, -1);
	ink_limb(26, -28, 36, -44, 2.5f, 2.5f, col_alpha(C_INK, a), 0.8f);
	ink_dot(36, -44, 2.5f, col_alpha(C_WHITE, a));
	/* head */
	uint32_t skin = col_alpha(col_mix(HEXC(0xe8d6c0), C_WHITE, fl), a);
	ink_ellipse(0, -30, 11, 13, skin, 1.6f);
	ink_ring(-4.5f, -32, 3.5f, 1.2f, col_alpha(C_INK, a));
	ink_ring(4.5f, -32, 3.5f, 1.2f, col_alpha(C_INK, a));
	ink_dot(-4.5f + sinf(B.t * 0.2f), -32, 1.2f, col_alpha(C_INK, a));
	ink_dot(4.5f + sinf(B.t * 0.2f), -32, 1.2f, col_alpha(C_INK, a));
	ink_hose(0, -24, -7, -27, -13, -22, 1.8f, col_alpha(C_INK, a), 0);
	ink_hose(0, -24, 7, -27, 13, -22, 1.8f, col_alpha(C_INK, a), 0);
	ink_hose(-5, -20, 0, -17, 5, -20, 1.2f, col_alpha(C_INK, a), 0);
	/* tall top hat */
	ink_rect(-15, -44, 30, 4, col_alpha(C_INK, a), 1);
	ink_rect(-10, -72, 20, 29, col_alpha(C_INK, a), 1);
	ink_rect(-10, -50, 20, 5, col_alpha(C_PURPLE, a), 0);
	ink_pop();
}

static void draw(void) {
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
	/* tent stripes converging to the top */
	for (int k = 0; k < 12; k++) {
		float x0 = k * 40.0f - 20;
		if (k % 2) gfx_tri(200, -40, x0, FLOOR_Y, x0 + 40, FLOOR_Y, col_alpha(C_RED, 0.35f));
	}
	gfx_set_depth(2);
	/* audience silhouettes */
	for (int k = 0; k < 20; k++) { float x = k * 21.0f + 5; float bob = sinf(G.frame * 0.05f + k) * 1.5f; ink_dot(x, 186 + bob, 9, HEXC(0x140c16)); ink_dot(x, 172 + bob, 6, HEXC(0x140c16)); }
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

const BossDef BOSS_ILLUSIONIST = {
	"The Grand Illusionist", "Master of Mirage", "\"Now you see me... now you're DONE!\"", "The Big Top",
	2000, 120, SONG_BOSS5, 0, init, update, draw, draw_bg, NULL, portrait
};
