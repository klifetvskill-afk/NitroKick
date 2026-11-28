/*
 * boss_marionette.c - Boss 2: MADAME MARIONETTE, "Prima Donna on a String".
 * Arena: a velvet puppet theatre.
 *  Phase 1 - Long Reach: an arm extends across the stage at high (duck!) or
 *            low (jump!) height; button tosses; stomp on the player's spot.
 *  Phase 2 - Cutting Strings: needles with thread fall in warned columns,
 *            pirouette dash across the stage.
 *  Phase 3 - Unstrung: the strings snap; her floating head spits marching
 *            puppet soldiers while her detached hands fly like boomerangs.
 *  Death   - head clatters to the floor, the curtain falls.
 */
#include "boss.h"
#include "player.h"
#include "projectile.h"
#include "particles.h"
#include "audio.h"

enum { ST_IDLE, ST_REACH, ST_BUTTONS, ST_STOMP, ST_NEEDLES, ST_SPIN, ST_PUPPETS, ST_HANDS };
#define P_ARMLEN p[0]
#define P_ARMY   p[1]
#define P_HOVER  p[2]
#define P_TX     p[3]
#define P_HX     p[4]  /* hand positions (phase 3) */
#define P_HY     p[5]
#define P_HVX    p[6]
#define P_HVY    p[7]
#define P_CURT   p[8]
#define P_SPINA  p[9]
#define P_DROP   p[10]

static void init(void) {
	B.x = 300; B.y = FLOOR_Y - 46;
	B.P_TX = 300;
	boss_set(ST_IDLE); B.timer = -30;
}

static float body_y(void) { return B.y + sinf(B.t * 0.05f) * 4 * (B.phase < 3); }
static void update_p4(void);
static void draw_p4(void);
static void draw(void);

static void update(void) {
	B.fx = B.x; B.fy = B.phase >= 3 ? B.y : body_y() - 10;
	if (B.intro) return;
	if (B.phase == 4) { update_p4(); return; }
	if (B.dying) {
		B.P_DROP = approachf(B.P_DROP, 1, 0.03f);
		if (B.deathT > 60) B.P_CURT = approachf(B.P_CURT, 1, 0.012f);
		if (B.deathT == 40) { audio_sfx(SFX_EXPLODE, 0.6f); part_burst(PT_DEBRIS, B.x, FLOOR_Y - 10, 12, 3, 5, C_BROWN); cam_shake(5); }
		return;
	}
	if (B.transition) {
		if (B.phase == 3 && B.transition == 40) {
			audio_sfx(SFX_SPRING, 1); part_burst(PT_SPARK, B.x, 20, 14, 4, 1.5f, C_CREAM);
			B.P_HX = B.x - 30; B.P_HY = B.y; B.P_HVX = 0; B.P_HVY = 0;
		}
		B.x = approachf(B.x, 300, 2);
		return;
	}
	B.timer++;
	float by = body_y();
	if (B.phase < 3) {
		boss_hurt(B.x, by - 30, 21);
		boss_hurt(B.x, by + 10, 22);
		hz_rect(B.x - 15, by - 38, 30, 90);
	} else {
		B.y = lerpf(B.y, 80 + sinf(B.t * 0.03f) * 20, 0.05f);
		B.x = lerpf(B.x, 260 + sinf(B.t * 0.013f) * 90, 0.02f);
		boss_hurt(B.x, B.y, 20);
		hz_circle(B.x, B.y, 14);
	}

	switch (B.state) {
	case ST_IDLE:
		B.x = approachf(B.x, B.P_TX, 1.5f);
		if (B.timer >= boss_cd(B.phase == 1 ? 50 : 40)) {
			int a = boss_pick(B.phase == 3 ? 2 : 3);
			if (B.phase == 1) boss_set(a == 1 ? ST_REACH : a == 2 ? ST_BUTTONS : ST_STOMP);
			else if (B.phase == 2) boss_set(a == 1 ? ST_NEEDLES : a == 2 ? ST_SPIN : ST_REACH);
			else boss_set(a == 1 ? ST_PUPPETS : ST_HANDS);
			B.ip[0] = irand(2); /* reach: 0 low, 1 high */
		}
		break;
	case ST_REACH: {
		float hy = B.ip[0] ? FLOOR_Y - 30 : FLOOR_Y - 9;
		B.P_ARMY = hy;
		int tele = boss_cd(38);
		if (B.timer == 1) { boss_warn(0, hy - 8, B.x - 20, 16, tele); audio_sfx(SFX_BELL, 0.3f); }
		if (B.timer < tele) B.P_ARMLEN = -10 * smoothf(B.timer / (float)tele);
		else if (B.timer < tele + 14) { B.P_ARMLEN = lerpf(B.P_ARMLEN, B.x - 10, 0.35f); if (B.timer == tele) audio_sfx(SFX_WHOOSH, 0.8f); }
		else B.P_ARMLEN = approachf(B.P_ARMLEN, 0, 6);
		if (B.P_ARMLEN > 20) {
			hz_rect(B.x - 20 - B.P_ARMLEN, hy - 5, B.P_ARMLEN, 10);
			hz_circle(B.x - 20 - B.P_ARMLEN, hy, 8);
		}
		if (B.timer > tele + 50) { boss_set(ST_IDLE); if (boss_expert() && B.phase == 1 && irand(2)) { boss_set(ST_REACH); B.ip[0] ^= 1; } }
	} break;
	case ST_BUTTONS:
		if (B.timer >= 25 && B.timer % boss_cd(18) == 0 && B.count < 3) {
			for (int k = -1; k <= 1; k++) {
				Bullet* b = bullet_aimed(BK_BUTTON, B.x - 20, by - 10, 2.6f * boss_spd(), (B.count == 1 && k == 0) ? BF_PARRY : 0);
				if (b) { float a = k * 0.25f, vx = b->vx, vy = b->vy; b->vx = vx * cosf(a) - vy * sinf(a); b->vy = vx * sinf(a) + vy * cosf(a); b->r = 5; b->vrot = 0.2f; b->color = HEXC(0x5a7bbf); }
			}
			B.count++; audio_sfx(SFX_SHOT, 0.4f);
		}
		if (B.timer > 100) boss_set(ST_IDLE);
		break;
	case ST_STOMP: {
		/* lifted up, glides over the player, slams down */
		int T1 = 40, T2 = T1 + boss_cd(30), T3 = T2 + 14, T4 = T3 + 40;
		if (B.timer < T1) { B.y = approachf(B.y, 40, 4); B.x = lerpf(B.x, player_cx(), 0.06f); }
		else if (B.timer < T2) { if (B.timer == T1) boss_warn(B.x - 20, FLOOR_Y - 60, 40, 60, T2 - T1); }
		else if (B.timer < T3) { B.y = approachf(B.y, FLOOR_Y - 46, 12); if (B.y >= FLOOR_Y - 46) { if (B.count == 0) { cam_shake(6); audio_sfx(SFX_EXPLODE, 0.6f); part_burst(PT_DUST, B.x, FLOOR_Y, 10, 3, 5, C_SEPIA);
			for (int k = -1; k <= 1; k += 2) { Bullet* b = bullet_spawn(BK_BUTTON, B.x, FLOOR_Y - 6, k * 2.4f * boss_spd(), 0, 0); if (b) { b->r = 5; b->vrot = 0.3f * k; b->color = HEXC(0x5a7bbf); } }
			B.count = 1; } } }
		else if (B.timer < T4) { B.y = approachf(B.y, FLOOR_Y - 46, 2); B.P_TX = clampf(B.x, 160, 340); }
		else boss_set(ST_IDLE);
		if (B.timer >= T2 && B.timer < T3 + 6) hz_rect(B.x - 22, B.y - 30, 44, 80);
	} break;
	case ST_NEEDLES: {
		int n = (int)diff_mul(3, 4, 5);
		if (B.timer == 1) {
			for (int k = 0; k < n; k++) {
				float x = (k == 0) ? player_cx() : frange(20, 380);
				boss_warn(x - 6, 0, 12, FLOOR_Y, boss_cd(45));
				Bullet* b = bullet_spawn(BK_NEEDLE, x, -20 - k * 30, 0, 0, BF_FLOORKILL | ((k == n - 1) ? BF_PARRY : 0));
				if (b) { b->r = 5; b->p[0] = boss_cd(45) + k * 6; b->ay = 0; b->flags |= BF_NOCULL; }
			}
		}
		/* release needles after the warning */
		for (int i = 0; i < MAX_BULLETS; i++) {
			Bullet* b = &g_bullets[i];
			if (b->active && b->kind == BK_NEEDLE && b->vy == 0 && b->t >= b->p[0]) { b->vy = 7.5f * boss_spd(); audio_sfx(SFX_WHOOSH, 0.3f); }
			if (b->active && b->kind == BK_NEEDLE && b->vy == 0) b->vx = 0;
		}
		if (B.timer > 110) boss_set(ST_IDLE);
	} break;
	case ST_SPIN: {
		/* pirouette dash from right to left and back */
		if (B.timer < 30) { B.P_SPINA += 0.2f; B.y = approachf(B.y, FLOOR_Y - 40, 2); }
		else {
			B.P_SPINA += 0.5f;
			float dir = B.count == 0 ? -1.0f : 1.0f;
			B.x += dir * 5.0f * boss_spd();
			if ((B.t & 2) == 0) part_spawn(PT_CONFETTI, B.x, B.y + 20, -dir, frange(-1, 0), 30, 3, B.t & 4 ? C_PINK : C_CREAM);
			if (B.x < 40 && B.count == 0) { B.count = 1; B.timer = 20; }
			if (B.x > 300 && B.count == 1) { B.P_TX = 300; boss_set(ST_IDLE); }
		}
		if (B.timer >= 30) hz_rect(B.x - 16, B.y - 20, 32, 66);
	} break;
	case ST_PUPPETS:
		if (B.timer % boss_cd(40) == 10 && B.count < 3) {
			Bullet* b = bullet_spawn(BK_PUPPET, B.x, B.y + 10, -1.0f, -2, BF_GRAVITY | BF_SHOOTABLE | BF_NOCULL | ((B.count == 2) ? BF_PARRY : 0));
			if (b) { b->r = 7; b->hp = 7; b->life = 600; b->p[0] = 1; }
			B.count++; audio_sfx(SFX_SPRING, 0.5f);
		}
		if (B.timer > 130) boss_set(ST_IDLE);
		break;
	case ST_HANDS:
		break;
	}
	/* puppets march towards the player */
	for (int i = 0; i < MAX_BULLETS; i++) {
		Bullet* b = &g_bullets[i];
		if (!b->active || b->kind != BK_PUPPET) continue;
		if (b->y >= FLOOR_Y - b->r - 1) b->vx = (player_cx() < b->x ? -1.0f : 1.0f) * 1.1f * boss_spd();
	}
	/* phase 3: flying hands (always active) */
	if (B.phase == 3) {
		float tx = player_cx(), ty = player_cy();
		int cyc = B.t % boss_cd(150);
		if (cyc < 50) { tx = B.x - 40; ty = B.y + 10; }
		else if (cyc == 50) { boss_warn(B.P_HX - 10, B.P_HY - 10, 20, 20, 20); }
		float acc = cyc < 70 ? 0.3f : 0.22f * boss_spd();
		B.P_HVX += clampf(tx - B.P_HX, -1, 1) * acc; B.P_HVY += clampf(ty - B.P_HY, -1, 1) * acc;
		B.P_HVX *= 0.95f; B.P_HVY *= 0.95f;
		B.P_HX += B.P_HVX; B.P_HY += B.P_HVY;
		hz_circle(B.P_HX, B.P_HY, 8);
	}
}

static void draw_strings(float x, float y) {
	if (B.phase == 3 && !B.transition) return;
	if (B.transition && B.phase == 3 && B.transition < 40) return;
	uint32_t c = col_alpha(C_CREAM, 0.8f);
	ink_line(x - 14, y - 30, x - 30, 6, 0.8f, c);
	ink_line(x + 14, y - 30, x + 30, 6, 0.8f, c);
	ink_line(x, y - 40, x, 6, 0.8f, c);
	ink_push(); ink_translate(x, 6); ink_rotate(sinf(B.t * 0.05f) * 0.1f);
	ink_rect(-36, -4, 72, 8, C_BROWN, 1.5f); ink_rect(-4, -10, 8, 22, C_BROWN, 1.5f);
	ink_pop();
}

static void draw_head(float x, float y, float s, float rot) {
	ink_push(); ink_translate(x, y); ink_scale(s, s); ink_rotate(rot);
	uint32_t wood = col_mix(HEXC(0xf6dcc0), C_WHITE, boss_flash_mix());
	uint32_t hair = HEXC(0x2a1612);
	/* hair: tall bun with a pink ribbon, bob that frames the face */
	float bun[10] = { -7, -22, -4, -31, 4, -31, 7, -22, 0, -19 };
	ink_blob(bun, 5, hair, 1.5f);
	float rbL[8] = { 0, -21, -11, -27, -12, -17, -3, -18 }, rbR[8] = { 0, -21, 11, -27, 12, -17, 3, -18 };
	ink_blob(rbL, 4, C_PINK, 1.0f); ink_blob(rbR, 4, C_PINK, 1.0f); ink_circle(0, -20.5f, 2.2f, col_mix(C_PINK, C_INK, 0.2f), 0.8f);
	float bob[16] = { -16, -12, -8, -20, 8, -20, 16, -12, 19, 4, 14, 14, -14, 14, -19, 4 };
	ink_blob(bob, 8, hair, 1.6f);
	/* porcelain/wood face, heart-shaped */
	float face[14] = { -12, -8, -5, -13, 5, -13, 12, -8, 12, 4, 5, 14, -5, 14 };
	ink_blob(face, 7, wood, 1.5f);
	float fr[10] = { -13, -6, -6, -13, 2, -12, 9, -14, 13, -9 };
	ink_blob(fr, 5, hair, 0); /* fringe */
	ink_circle(-7.5f, 5.5f, 3.4f, col_alpha(C_PINK, 0.6f), 0); ink_circle(7.5f, 5.5f, 3.4f, col_alpha(C_PINK, 0.6f), 0);
	float lx = clampf((player_cx() - x) / 150, -1, 1);
	int closed = B.dying && B.deathT > 40;
	if (closed) { float c1[6] = { -9, -1, -5.5f, 1.5f, -2, -1 }, c2[6] = { 2, -1, 5.5f, 1.5f, 9, -1 }; ink_curve(c1, 3, 1.4f, 1, 1); ink_curve(c2, 3, 1.4f, 1, 1); }
	else {
		float lid = B.state == ST_REACH ? 0.45f : 0.15f;
		ink_eye(-5.4f, -1.5f, 3.4f, 4.6f, lx, 0, lid);
		ink_eye(5.4f, -1.5f, 3.4f, 4.6f, lx, 0, lid);
		for (int e = -1; e <= 1; e += 2) for (int k = 0; k < 3; k++) { float l[6] = { e * (7.6f + k * 0.6f), -4.6f + k * 1.2f, e * (9.4f + k * 0.9f), -6.2f + k * 1.2f, e * (10.6f + k * 1.2f), -6.0f + k * 1.5f }; ink_curve(l, 3, 0.8f, 1, 0.4f); }
		float b1[6] = { -9, -8, -5.5f, -10.5f, -2, -8.5f }, b2[6] = { 2, -8.5f, 5.5f, -10.5f, 9, -8 };
		ink_curve(b1, 3, 1.0f, 0.6f, 1); ink_curve(b2, 3, 1.0f, 1, 0.6f);
	}
	/* rosebud lips */
	float open = B.state == ST_PUPPETS ? 2.6f : 0;
	float lips[10] = { -3.4f, 8.4f, 0, 7.4f, 3.4f, 8.4f, 1.6f, 10.6f + open, -1.6f, 10.6f + open };
	ink_blob(lips, 5, C_RED, 0.7f);
	if (open > 0) ink_dot(0, 9.6f, 1.2f, C_INK);
	/* jaw hinge lines (it is a puppet!) */
	float j1[6] = { -5.5f, 7.5f, -6, 10.5f, -5.2f, 13.5f }, j2[6] = { 5.5f, 7.5f, 6, 10.5f, 5.2f, 13.5f };
	ink_curve(j1, 3, 0.9f, 1, 1); ink_curve(j2, 3, 0.9f, 1, 1);
	/* tiara */
	float tia[12] = { -9, -13, -6, -17, -3, -15, 0, -21, 3, -15, 9, -13 };
	ink_blob(tia, 6, C_MUSTARD, 1.0f);
	ink_dot(0, -16.5f, 1.7f, C_PINK); ink_dot(-0.5f, -17.2f, 0.5f, C_WHITE);
	ink_pop();
}

static void draw_hand(float x, float y, float a) { ink_glove(x, y, 6, a); }

static void draw(void) {
	if (B.phase == 4) {
		if (B.transition > 45) { B.phase = 3; B.transition = 0; ink_push(); ink_translate(frange(-2, 2), frange(-2, 2)); draw(); ink_pop(); B.phase = 4; B.transition = 46; return; }
		draw_p4(); return;
	}
	float x = B.x, y = body_y();
	if (B.dying) {
		/* pile of limbs on the floor */
		float d = B.P_DROP;
		float fy = lerpf(y, FLOOR_Y - 8, d);
		ink_limb(x - 30, FLOOR_Y - 4, x - 6, FLOOR_Y - 6, 5, 4, HEXC(0xf3d7b5), 1.2f);
		ink_limb(x + 6, FLOOR_Y - 5, x + 34, FLOOR_Y - 3, 5, 4, HEXC(0xf3d7b5), 1.2f);
		ink_ellipse(x, lerpf(y + 10, FLOOR_Y - 10, d), 22, 10, C_PINK, 1.5f);
		draw_head(x + 14 * d, fy - 12, 1, d * 1.4f);
		return;
	}
	draw_strings(x, y);
	if (B.phase == 3 && !B.transition) {
		draw_head(x, y, 1.15f, sinf(B.t * 0.08f) * 0.3f);
		draw_hand(B.P_HX, B.P_HY, B.t * 0.3f);
		draw_hand(x + 26, y + 18 + sinf(B.t * 0.1f) * 5, 1.2f);
		return;
	}
	uint32_t wood = HEXC(0xf3d7b5);
	float spin = (B.state == ST_SPIN) ? sinf(B.P_SPINA) : 1;
	ink_push(); ink_translate(x, y); ink_scale(1.3f, 1.3f); ink_translate(-x, -y);
	/* legs */
	float kick = (B.state == ST_STOMP && B.timer > 40) ? 6 : 0;
	ink_limb(x - 5, y + 14, x - 8, y + 40 + kick, 4, 3, wood, 1.2f);
	ink_limb(x + 5, y + 14, x + 6 + sinf(B.t * 0.1f) * 3, y + 40 + kick, 4, 3, wood, 1.2f);
	ink_ellipse(x - 9, y + 42 + kick, 4.5f, 2.6f, C_RED, 1); ink_ellipse(x + 7, y + 42 + kick, 4.5f, 2.6f, C_RED, 1);
	ink_line(x - 12, y + 40 + kick, x - 6, y + 40 + kick, 0.7f, C_PINK); ink_line(x + 4, y + 40 + kick, x + 10, y + 40 + kick, 0.7f, C_PINK);
	/* knee joints */
	ink_circle(x - 6.5f, y + 27 + kick * 0.5f, 3, wood, 1); ink_dot(x - 6.5f, y + 27 + kick * 0.5f, 0.8f, C_INK);
	ink_circle(x + 5.5f, y + 27 + kick * 0.5f, 3, wood, 1); ink_dot(x + 5.5f, y + 27 + kick * 0.5f, 0.8f, C_INK);
	/* tutu: layered petals */
	ink_push(); ink_translate(x, y + 12); ink_scale(spin * 1.15f, 1.1f);
	{
		float tu[20];
		for (int k = 0; k < 10; k++) { float an = PI_F * k / 9; float r = (k % 2) ? 30 : 24; tu[k * 2] = -cosf(an) * r; tu[k * 2 + 1] = (k % 2 ? 7 : 3) - sinf(an) * 9; }
		ink_blob(tu, 10, col_mix(C_PINK, C_WHITE, 0.25f + boss_flash_mix()), 1.5f);
	}
	float tutu[16];
	for (int k = 0; k < 8; k++) { float a = PI_F * k / 7; tutu[k * 2] = -cosf(a) * 26; tutu[k * 2 + 1] = (k % 2) ? 6 : 2 - sinf(a) * 8; }
	ink_poly(tutu, 8, col_mix(C_PINK, C_WHITE, 0.3f + boss_flash_mix()), 1.5f);
	ink_scale(0.8f, 0.75f);
	ink_poly(tutu, 8, col_mix(C_PINK, C_WHITE, 0.55f + boss_flash_mix()), 1.0f);
	for (int k = -2; k <= 2; k++) ink_stroke(k * 7.0f, 2, k * 8.5f, 4, k * 10.0f, 6, 0.5f);
	ink_pop();
	/* torso (bodice) */
	{
		float bw = 10 * fabsf(spin) + 2;
		float bod[12] = { x - bw, y - 16, x + bw, y - 16, x + bw * 0.9f, y - 4, x + bw * 0.6f, y + 12, x - bw * 0.6f, y + 12, x - bw * 0.9f, y - 4 };
		ink_blob(bod, 6, col_mix(C_RED, C_WHITE, boss_flash_mix()), 1.6f);
	}
	for (int k = 0; k < 4; k++) { float yy = y - 10 + k * 4; ink_line(x - 3, yy, x + 3, yy + 2, 0.8f, C_MUSTARD); ink_line(x + 3, yy, x - 3, yy + 2, 0.8f, C_MUSTARD); }
	ink_stroke(x - 9, y - 14, x, y - 10, x + 9, y - 14, 1.0f);
	/* shoulder ball joints with pins */
	ink_circle(x - 9, y - 12, 3.4f, wood, 1.1f); ink_dot(x - 9, y - 12, 0.9f, C_INK);
	ink_circle(x + 9, y - 12, 3.4f, wood, 1.1f); ink_dot(x + 9, y - 12, 0.9f, C_INK);
	/* arms */
	if (B.state == ST_REACH) {
		float hx = x - 20 - B.P_ARMLEN, hy = B.P_ARMY;
		ink_hose(x - 8, y - 12, (x + hx) * 0.5f, hy - 6, hx + 6, hy, 4, wood, 1.2f);
		draw_hand(hx, hy, PI_F);
	} else {
		float raise = B.state == ST_BUTTONS ? -14 : 0;
		ink_limb(x - 8, y - 12, x - 22, y + raise, 4, 3, wood, 1.2f);
		draw_hand(x - 24, y + raise, 2.6f);
	}
	ink_limb(x + 8, y - 12, x + 22, y - 2 + sinf(B.t * 0.07f) * 4, 4, 3, wood, 1.2f);
	draw_hand(x + 24, y - 2 + sinf(B.t * 0.07f) * 4, 0.4f);
	draw_head(x, y - 32, 1, sinf(B.t * 0.04f) * 0.1f);
	ink_pop();
}

static void draw_bg(void) {
	gfx_set_depth(3);
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0x3a1f2a), HEXC(0x1e1016));
	ink_watercolor(12, TOP_W, TOP_H, HEXC(0x3a1f2a));
	/* spotlight cone */
	gfx_tri3(200, -10, col_alpha(C_CREAM, 0.25f), 80, FLOOR_Y, col_alpha(C_CREAM, 0.05f), 340, FLOOR_Y, col_alpha(C_CREAM, 0.05f));
	ink_haze(HEXC(0x3a1f2a), 0.22f, TOP_W, TOP_H);
	gfx_set_depth(2);
	/* painted backdrop: moon & cardboard trees */
	ink_circle(300, 60, 22, HEXC(0xf1dfa8), 2);
	for (int k = 0; k < 5; k++) { float x = 30 + k * 85; ink_tri(x - 22, 175, x, 95 + (k % 2) * 16, x + 22, 175, HEXC(0x2d4a3a), 1.5f); ink_rect(x - 3, 175, 6, 12, C_BROWN, 1); }
	ink_haze(HEXC(0x3a1f2a), 0.12f, TOP_W, TOP_H);
	gfx_set_depth(1);
	/* curtains on both sides + valance */
	for (int s = 0; s < 2; s++) {
		float x0 = s ? TOP_W - 42 : 0;
		for (int k = 0; k < 3; k++) ink_rect(x0 + k * 14, 0, 14, FLOOR_Y, k % 2 ? HEXC(0x9c2430) : HEXC(0xb3303c), 1.2f);
	}
	for (int k = 0; k < 10; k++) ink_ellipse(20 + k * 40, 6, 22, 14, HEXC(0xa52a35), 1.5f);
	for (int k = 0; k < 10; k++) ink_dot(20 + k * 40, 17, 3, C_MUSTARD);
	arena_floor(HEXC(0x8a5a35), HEXC(0x6b4226), 0);
	/* footlights */
	for (int k = 0; k < 8; k++) { ink_ellipse(30 + k * 48, FLOOR_Y + 10, 8, 4, C_MUSTARD, 1); ink_dot(30 + k * 48, FLOOR_Y + 8, 6, col_alpha(C_CREAM, 0.25f)); }
}

static void draw_fg(void) {
	if (B.P_CURT > 0) {
		float h = B.P_CURT * TOP_H;
		for (int k = 0; k < 10; k++) ink_rect(k * 40, -2, 40, h, k % 2 ? HEXC(0x9c2430) : HEXC(0xb3303c), 1.5f);
	}
}

static void portrait(float x, float y, float s) { draw_head(x, y, s, 0); }

/* ================= PHASE 4: The Puppeteer's Hands ================= */
enum { Q_IDLE = 20, Q_SLAM, Q_SWEEP, Q_SPIRAL };
#define LX q[0]
#define LY q[1]
#define RX q[2]
#define RY q[3]
#define HX q[4]
#define HY q[5]
#define SPIN q[6]
#define LIMP q[7]

static void update_p4(void) {
	if (B.transition) {
		if (B.transition == 45) { B.LX = 60; B.LY = -40; B.RX = 340; B.RY = -40; B.HX = B.x; B.HY = B.y; B.state = Q_IDLE; B.timer = -20; }
		return;
	}
	if (B.dying) {
		B.LIMP = approachf(B.LIMP, 1, 0.02f);
		B.LY = approachf(B.LY, FLOOR_Y - 16, 3); B.RY = approachf(B.RY, FLOOR_Y - 16, 3.4f);
		B.HY = approachf(B.HY, FLOOR_Y - 14, 2.5f);
		if (B.deathT == 50) { cam_shake(6); audio_sfx(SFX_EXPLODE, 0.8f); part_burst(PT_DEBRIS, B.HX, FLOOR_Y - 10, 10, 3, 5, HEXC(0xf3d7b5)); }
		if (B.deathT > 80) B.P_CURT = approachf(B.P_CURT, 1, 0.012f);
		return;
	}
	B.timer++;
	B.fx = B.HX; B.fy = B.HY;
	/* the cracked head floats in a lazy figure eight */
	B.HX = lerpf(B.HX, 200 + sinf(B.t * 0.013f) * 110, 0.03f);
	B.HY = lerpf(B.HY, 70 + sinf(B.t * 0.026f) * 22, 0.04f);
	boss_hurt(B.HX, B.HY, 20);
	hz_circle(B.HX, B.HY, 14);
	hz_circle(B.LX, B.LY, 22);
	hz_circle(B.RX, B.RY, 22);
	switch (B.state) {
	case Q_IDLE:
		B.LX = lerpf(B.LX, 70, 0.05f); B.LY = lerpf(B.LY, 60 + sinf(B.t * 0.04f) * 10, 0.05f);
		B.RX = lerpf(B.RX, 330, 0.05f); B.RY = lerpf(B.RY, 60 + cosf(B.t * 0.04f) * 10, 0.05f);
		if (B.timer >= boss_cd(36)) { int a = boss_pick(3); boss_set(Q_IDLE + a); B.ip[0] = irand(2); }
		break;
	case Q_SLAM: {
		/* left & right hand take turns smashing down on the player */
		int step = boss_cd(56), k = B.timer % step, which = (B.timer / step) & 1;
		float* hx = which ? &B.RX : &B.LX; float* hy = which ? &B.RY : &B.LY;
		if (k < 30) { *hx = lerpf(*hx, player_cx(), 0.14f); *hy = lerpf(*hy, 30, 0.12f); if (k == 12) boss_warn(*hx - 20, FLOOR_Y - 34, 40, 34, 18); }
		else if (k < 40) { *hy = approachf(*hy, FLOOR_Y - 16, 18); if (*hy >= FLOOR_Y - 16 && k == 31 + 0) {} }
		else *hy = approachf(*hy, 50, 3);
		if (k == 34) {
			cam_shake(6); audio_sfx(SFX_EXPLODE, 0.7f); part_burst(PT_DUST, *hx, FLOOR_Y, 8, 3, 5, C_SEPIA);
			for (int d = -1; d <= 1; d += 2) { Bullet* bl = bullet_spawn(BK_BUTTON, *hx, FLOOR_Y - 6, d * 2.6f * boss_spd(), 0, (B.count == 1 && d == 1) ? BF_PARRY : 0); if (bl) { bl->r = 5; bl->vrot = 0.3f * d; bl->color = HEXC(0x5a7bbf); } }
			B.count++;
		}
		if (B.timer >= step * (boss_expert() ? 4 : 3)) boss_set(Q_IDLE);
	} break;
	case Q_SWEEP: {
		/* low sweep (jump!) from the left, then a high sweep (duck!) from the right */
		int tele = boss_cd(34);
		if (B.timer == 1) boss_warn(0, FLOOR_Y - 22, TOP_W, 22, tele);
		if (B.timer < tele) { B.LX = lerpf(B.LX, -20, 0.1f); B.LY = lerpf(B.LY, FLOOR_Y - 12, 0.1f); }
		else if (B.timer < tele + 70) { B.LX += 6.0f * boss_spd(); B.LY = FLOOR_Y - 12; if (B.timer == tele) audio_sfx(SFX_WHOOSH, 0.8f); }
		int t2 = tele + 60;
		if (B.timer == t2) boss_warn(0, FLOOR_Y - 46, TOP_W, 20, tele);
		if (B.timer > t2 && B.timer < t2 + tele) { B.RX = lerpf(B.RX, 420, 0.1f); B.RY = lerpf(B.RY, FLOOR_Y - 36, 0.1f); }
		else if (B.timer >= t2 + tele && B.timer < t2 + tele + 75) { B.RX -= 6.0f * boss_spd(); B.RY = FLOOR_Y - 36; if (B.timer == t2 + tele) audio_sfx(SFX_WHOOSH, 0.8f); }
		if (B.timer > t2 + tele + 80) boss_set(Q_IDLE);
	} break;
	case Q_SPIRAL:
		B.SPIN += 0.3f;
		if (B.timer > 20 && B.timer < 130 && B.timer % 5 == 0) {
			for (int arm = 0; arm < 2; arm++) {
				float a = B.timer * 0.11f + arm * PI_F;
				Bullet* bl = bullet_spawn(BK_NEEDLE, B.HX, B.HY, cosf(a) * 2.4f * boss_spd(), sinf(a) * 2.4f * boss_spd(), (B.count % 9 == 8) ? BF_PARRY : 0);
				if (bl) bl->r = 4;
				B.count++;
			}
		}
		if (B.timer > 150) { boss_set(Q_IDLE); B.SPIN = 0; }
		break;
	}
}

static void draw_big_glove(float x, float y, float ang, float limp) {
	/* control string up to the puppeteer's cross bar */
	ink_line(x, y - 14, x + (x < 200 ? 30 : -30), -10, 1.0f, col_alpha(C_CREAM, 0.8f * (1 - limp)));
	ink_push(); ink_translate(x, y); ink_rotate(ang + limp * 1.2f); ink_scale(1.7f, 1.7f);
	ink_rect(8, -12, 14, 24, C_WHITE, 1.6f);  /* cuff */
	for (int k = 0; k < 3; k++) ink_line(10 + k * 4, -11, 10 + k * 4, 11, 0.9f, col_alpha(C_INK, 0.5f));
	ink_ellipse(-2, 0, 15, 14, C_WHITE, 1.8f);
	for (int k = 0; k < 4; k++) ink_ellipse(-16, -9 + k * 6, 6, 3.2f, C_WHITE, 1.4f);
	ink_ellipse(0, -14, 4, 6, C_WHITE, 1.3f);
	ink_hose(-6, -4, -2, 0, -6, 4, 0.9f, col_alpha(C_INK, 0.5f), 0);
	ink_pop();
}

static void draw_p4(void) {
	float k = B.transition ? 1 - B.transition / 45.0f : 1;
	/* the puppeteer's huge cross bar */
	ink_push(); ink_translate(200, -6 + (1 - k) * -40); ink_rotate(sinf(B.t * 0.02f) * 0.05f);
	ink_rect(-150, -6, 300, 12, C_BROWN, 2); ink_rect(-8, -6, 16, 30, C_BROWN, 2);
	for (int i = -2; i <= 2; i++) ink_dot(i * 70, 0, 3, C_MUSTARD);
	ink_pop();
	if (B.transition) { ink_push(); ink_translate(B.HX, B.HY); ink_scale(k, k); ink_translate(-B.HX, -B.HY); }
	/* head: cracked paint, strings attached */
	ink_line(B.HX, B.HY - 18, 200, 0, 0.9f, col_alpha(C_CREAM, 0.8f * (1 - B.LIMP)));
	ink_push(); ink_translate(B.HX, B.HY); ink_rotate(sinf(B.SPIN) * 0.6f + B.LIMP * 1.4f);
	ink_translate(-B.HX, -B.HY);
	draw_head(B.HX, B.HY, 1.35f, sinf(B.t * 0.05f) * 0.15f);
	ink_line(B.HX - 6, B.HY - 14, B.HX - 2, B.HY - 4, 1.2f, C_INK);
	ink_line(B.HX - 2, B.HY - 4, B.HX - 8, B.HY + 4, 1.2f, C_INK);
	ink_pop();
	draw_big_glove(B.LX, B.LY, 0, B.LIMP);
	ink_push(); ink_translate(B.RX, B.RY); ink_scale(-1, 1); ink_translate(-B.RX, -B.RY);
	draw_big_glove(B.RX, B.RY, 0, B.LIMP);
	ink_pop();
	if (B.transition) ink_pop();
}

const BossDef BOSS_MARIONETTE = {
	"Madame Marionette", "Prima Donna on a String", "\"Dance, little drop! DANCE!\"", "The Velvet Theatre",
	2050, 120, SONG_BOSS2, 0, init, update, draw, draw_bg, draw_fg, portrait
};
