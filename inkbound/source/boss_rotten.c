/*
 * boss_rotten.c - Boss 4: THE ROTTEN KING, "Monarch of the Compost Heap".
 * Arena: an overgrown, rotting royal garden.
 *  Phase 1 - lounging on his mossy throne: poison spore burps (lingering,
 *            shootable), root strikes that erupt under the player, seed spit.
 *  Phase 2 - a giant flytrap lunges across the ground; rotten fruit lobs
 *            that split into seeds.
 *  Phase 3 - the king becomes a towering vine-pumpkin: vine sweeps at two
 *            heights and fruit rain from the canopy.
 *  Death   - he wilts into a compost heap and his crown rolls away.
 */
#include "boss.h"
#include "player.h"
#include "projectile.h"
#include "particles.h"
#include "audio.h"

enum { ST_IDLE, ST_SPORES, ST_ROOTS, ST_SEEDS, ST_TRAP, ST_FRUIT, ST_VINES, ST_RAIN };
#define P_TRAPX  p[0]
#define P_TRAPO  p[1]   /* jaw opening */
#define P_RISE   p[2]   /* phase 3 growth 0..1 */
#define P_VINEX  p[3]
#define P_VINEY  p[4]
#define P_MOUTH  p[5]
#define P_CROWNX p[6]
#define P_WILT   p[7]
#define P_ROOTX  p[8]
#define P_ROOTH  p[9]

static void init(void) {
	B.x = 320; B.y = FLOOR_Y;
	B.P_TRAPX = -80; B.P_VINEX = 999; B.P_ROOTH = 0;
	boss_set(ST_IDLE); B.timer = -30;
}

static float head_x(void) { return B.x; }
static float head_y(void) { return lerpf(FLOOR_Y - 78, FLOOR_Y - 150, B.P_RISE) + sinf(B.t * 0.04f) * 2; }
static void update_p4(void);
static void draw_p4(void);
static void draw(void);

static void update(void) {
	B.P_MOUTH *= 0.9f;
	B.fx = head_x(); B.fy = head_y();
	if (B.intro) return;
	if (B.phase == 4) { update_p4(); return; }
	if (B.dying) {
		B.P_WILT = approachf(B.P_WILT, 1, 0.012f);
		B.P_CROWNX = approachf(B.P_CROWNX, 140, 1.5f);
		if ((B.deathT & 3) == 0) part_spawn(PT_LEAF, B.x + frange(-50, 50), head_y() - 20, 0, 0.5f, 90, 4, irand(2) ? C_OLIVE : C_BROWN);
		return;
	}
	if (B.transition) {
		if (B.phase == 3) B.P_RISE = approachf(B.P_RISE, 1, 0.014f);
		B.P_TRAPX = approachf(B.P_TRAPX, -80, 6);
		return;
	}
	B.timer++;
	float hx = head_x(), hy = head_y();
	boss_hurt(hx, hy, 30);
	if (B.phase < 3) boss_hurt(hx, hy + 50, 26);
	hz_rect(hx - 34, hy + 10, 68, FLOOR_Y - hy - 10);

	/* root eruption */
	if (B.P_ROOTH > 0) {
		B.P_ROOTH -= 1;
		float h = clampf(B.P_ROOTH, 0, 20) / 20.0f * 70;
		if (h > 8) hz_rect(B.P_ROOTX - 9, FLOOR_Y - h, 18, h);
	}
	/* flytrap lunge */
	if (B.P_TRAPX > -79) {
		B.P_TRAPO = 0.5f + 0.5f * sinf(B.t * 0.4f);
		hz_circle(B.P_TRAPX + 10, FLOOR_Y - 22, 22);
	}
	/* vines */
	if (B.P_VINEX < 600) hz_rect(B.P_VINEX - 400, B.P_VINEY - 7, 400, 14);

	switch (B.state) {
	case ST_IDLE:
		if (B.timer >= boss_cd(B.phase == 1 ? 55 : 45)) {
			int a = boss_pick(3);
			if (B.phase == 1) boss_set(a == 1 ? ST_SPORES : a == 2 ? ST_ROOTS : ST_SEEDS);
			else if (B.phase == 2) boss_set(a == 1 ? ST_TRAP : a == 2 ? ST_FRUIT : ST_ROOTS);
			else boss_set(a == 1 ? ST_VINES : a == 2 ? ST_RAIN : ST_SPORES);
		}
		break;
	case ST_SPORES:
		B.P_MOUTH = 1;
		if (B.timer == 30 || B.timer == 50 || (boss_expert() && B.timer == 70)) {
			Bullet* b = bullet_aimed(BK_SPORE, hx - 26, hy + 8, 1.1f * boss_spd(), BF_SHOOTABLE | ((B.timer == 50) ? BF_PARRY : 0));
			if (b) { b->r = 6; b->p[0] = 14; b->hp = 5; b->life = 260; }
			audio_sfx(SFX_ROAR, 0.35f);
		}
		if (B.timer > 90) boss_set(ST_IDLE);
		break;
	case ST_ROOTS: {
		int n = (int)diff_mul(2, 3, 4);
		int step = boss_cd(40);
		if (B.timer % step == 1 && B.count < n) {
			B.P_ROOTX = player_cx();
			boss_warn(B.P_ROOTX - 10, FLOOR_Y - 10, 20, 10, step - 12);
			part_burst(PT_DUST, B.P_ROOTX, FLOOR_Y, 4, 1, 3, C_BROWN);
			B.count++;
		}
		if (B.timer % step == step - 12) { B.P_ROOTH = 40; audio_sfx(SFX_EXPLODE, 0.5f); part_burst(PT_DEBRIS, B.P_ROOTX, FLOOR_Y, 6, 3, 4, C_BROWN); cam_shake(2); }
		if (B.timer > n * step + 30) boss_set(ST_IDLE);
	} break;
	case ST_SEEDS:
		B.P_MOUTH = 1;
		if (B.timer == 30 || B.timer == 60) {
			int n = (int)diff_mul(3, 5, 6);
			float base = atan2f(player_cy() - hy, player_cx() - hx);
			for (int k = 0; k < n; k++) {
				float a = base + (k - (n - 1) * 0.5f) * 0.18f;
				Bullet* b = bullet_spawn(BK_SEED, hx - 20, hy + 8, cosf(a) * 3.2f * boss_spd(), sinf(a) * 3.2f * boss_spd(), (k == n / 2 && B.timer == 60) ? BF_PARRY : 0);
				if (b) b->r = 4;
			}
			audio_sfx(SFX_SPREAD, 0.6f);
		}
		if (B.timer > 90) boss_set(ST_IDLE);
		break;
	case ST_TRAP: {
		int tele = boss_cd(50);
		if (B.timer == 1) { boss_warn(0, FLOOR_Y - 44, TOP_W - 60, 44, tele); audio_sfx(SFX_ROAR, 0.6f); }
		if (B.timer < tele && (B.timer & 3) == 0) part_spawn(PT_LEAF, frange(0, 20), FLOOR_Y - frange(0, 30), 1, -1, 30, 4, C_GREEN);
		if (B.timer == tele) { B.P_TRAPX = -60; audio_sfx(SFX_WHOOSH, 0.8f); }
		if (B.timer > tele) {
			float sp = 4.0f * boss_spd();
			if (B.timer < tele + 70) B.P_TRAPX += sp;
			else B.P_TRAPX -= sp * 1.4f;
			if (B.P_TRAPX > TOP_W - 120) B.P_TRAPX = TOP_W - 120;
		}
		if (B.timer > tele + 130) { B.P_TRAPX = -80; boss_set(ST_IDLE); }
	} break;
	case ST_FRUIT:
		if (B.timer >= 20 && B.timer % boss_cd(28) == 0 && B.count < 3) {
			float tx = player_cx() + frange(-40, 40), t = 50, sx = hx - 20, sy = hy - 10;
			Bullet* b = bullet_spawn(BK_FRUIT, sx, sy, (tx - sx) / t, (FLOOR_Y - 10 - sy - 0.5f * 0.18f * t * t) / t, BF_GRAVITY | BF_SHOOTABLE | BF_NOCULL | (B.count == 2 ? BF_PARRY : 0));
			if (b) { b->r = 8; b->hp = 6; b->vrot = 0.1f; }
			B.count++; audio_sfx(SFX_WHOOSH, 0.4f);
		}
		if (B.timer > 120) boss_set(ST_IDLE);
		break;
	case ST_VINES: {
		/* a vine sweeps from right to left at high or low height */
		int tele = boss_cd(40);
		if (B.timer == 1) { B.ip[0] = irand(2); B.P_VINEY = B.ip[0] ? FLOOR_Y - 32 : FLOOR_Y - 8; boss_warn(0, B.P_VINEY - 8, TOP_W, 16, tele); }
		if (B.timer == tele) { B.P_VINEX = TOP_W + 400; audio_sfx(SFX_WHOOSH, 0.8f); }
		if (B.timer > tele) B.P_VINEX -= 6.0f * boss_spd();
		if (B.P_VINEX < 0 && B.timer > tele) { B.P_VINEX = 999; if (B.count++ < (boss_expert() ? 2 : 1)) B.timer = 0; else boss_set(ST_IDLE); }
	} break;
	case ST_RAIN:
		if (B.timer % boss_cd(16) == 0 && B.timer < 140) {
			float x = (B.count % 3 == 0) ? player_cx() : frange(10, 280);
			boss_warn(x - 8, 0, 16, 16, 24);
			Bullet* b = bullet_spawn(BK_FRUIT, x, -20, 0, 0.5f, BF_GRAVITY | BF_NOCULL | ((B.count % 6 == 5) ? BF_PARRY : 0));
			if (b) { b->r = 7; b->vrot = 0.1f; }
			B.count++;
		}
		if (B.timer > 160) boss_set(ST_IDLE);
		break;
	}
}

static void draw_crown(float x, float y, float rot) {
	ink_push(); ink_translate(x, y); ink_rotate(rot);
	float c[10] = { -14, 0, -16, -14, -6, -6, 0, -16, 6, -6 };
	ink_poly(c, 5, C_MUSTARD, 1.5f);
	ink_tri(0, -16, 6, -6, 16, -14, C_MUSTARD, 1.5f);
	ink_tri(16, -14, 14, 0, 6, -6, C_MUSTARD, 0);
	ink_rect(-14, -4, 28, 5, C_MUSTARD, 1.3f);
	ink_dot(0, -2, 2, C_RED);
	ink_pop();
}

static void draw(void) {
	if (B.phase == 4) {
		if (B.transition > 45) { B.phase = 3; B.transition = 0; ink_push(); ink_translate(frange(-2, 2), frange(-2, 2)); draw(); ink_pop(); B.phase = 4; B.transition = 46; return; }
		draw_p4(); return;
	}
	float hx = head_x(), hy = head_y();
	float wilt = B.P_WILT;
	uint32_t skin = col_mix(col_mix(HEXC(0xc9862f), HEXC(0x6b5a2a), wilt), C_WHITE, boss_flash_mix());
	/* flytrap */
	if (B.P_TRAPX > -79) {
		float tx = B.P_TRAPX, o = B.P_TRAPO;
		ink_hose(-20, FLOOR_Y, tx - 30, FLOOR_Y - 40, tx - 8, FLOOR_Y - 22, 6, C_GREEN, 1.5f);
		ink_push(); ink_translate(tx + 6, FLOOR_Y - 22);
		ink_push(); ink_rotate(-o * 0.6f); ink_ellipse(10, -5, 18, 9, C_GREEN, 1.6f); ink_ellipse(10, -1, 15, 4, C_RED, 0);
		for (int k = 0; k < 5; k++) ink_tri(k * 6, 2, k * 6 + 3, 7, k * 6 + 6, 2, C_CREAM, 0.8f);
		ink_pop();
		ink_push(); ink_rotate(o * 0.6f); ink_ellipse(10, 5, 18, 9, C_GREEN, 1.6f); ink_ellipse(10, 1, 15, 4, C_RED, 0);
		for (int k = 0; k < 5; k++) ink_tri(k * 6, -2, k * 6 + 3, -7, k * 6 + 6, -2, C_CREAM, 0.8f);
		ink_pop();
		ink_pop();
	}
	/* root spike */
	if (B.P_ROOTH > 0) {
		float h = clampf(B.P_ROOTH, 0, 20) / 20.0f * 70;
		ink_tri(B.P_ROOTX - 10, FLOOR_Y, B.P_ROOTX, FLOOR_Y - h, B.P_ROOTX + 10, FLOOR_Y, C_BROWN, 1.5f);
		ink_tri(B.P_ROOTX - 14, FLOOR_Y, B.P_ROOTX - 8, FLOOR_Y - h * 0.5f, B.P_ROOTX - 2, FLOOR_Y, C_BROWN, 1.2f);
	}
	/* vine */
	if (B.P_VINEX < 600) {
		float vx = B.P_VINEX, vy = B.P_VINEY;
		for (int k = 0; k < 8; k++) { float x0 = vx - k * 50, x1 = x0 - 50; if (x1 > TOP_W + 20 || x0 < -20) continue;
			ink_hose(x0, vy + sinf(k + B.t * 0.2f) * 3, (x0 + x1) * 0.5f, vy + sinf(k * 2.0f) * 6, x1, vy, 9, C_GREEN, 1.4f);
			ink_tri(x0 - 20, vy - 4, x0 - 26, vy - 14, x0 - 14, vy - 6, C_OLIVE, 1); }
		ink_circle(vx, vy, 9, C_GREEN, 1.6f);
	}
	/* throne / vine body */
	if (B.P_RISE > 0.05f) {
		float k = B.P_RISE;
		for (int s = 0; s < 3; s++) ink_hose(hx - 20 + s * 20, FLOOR_Y, hx - 40 + s * 30 + sinf(B.t * 0.05f + s) * 8, (FLOOR_Y + hy) * 0.5f, hx - 10 + s * 10, hy + 20, 12 * k + 4, C_GREEN, 1.6f);
	}
	float th = 1 - B.P_RISE;
	if (th > 0.05f) {
		/* mossy throne: tall back, rotten wood, curling vines */
		float back[12] = { B.x - 46, FLOOR_Y, B.x - 50, FLOOR_Y - 70 * th, B.x - 36, FLOOR_Y - 128 * th, B.x - 20, FLOOR_Y - 120 * th, B.x - 24, FLOOR_Y - 60 * th, B.x - 22, FLOOR_Y };
		ink_blob(back, 6, HEXC(0x5b4a2a), 2);
		float seat[10] = { B.x - 46, FLOOR_Y - 44, B.x + 50, FLOOR_Y - 48, B.x + 54, FLOOR_Y - 30, B.x + 50, FLOOR_Y, B.x - 46, FLOOR_Y };
		ink_blob(seat, 5, HEXC(0x6b5a32), 2);
		for (int k = 0; k < 5; k++) { float m[8] = { B.x - 42 + k * 22, FLOOR_Y - 50, B.x - 32 + k * 22, FLOOR_Y - 56, B.x - 24 + k * 22, FLOOR_Y - 48, B.x - 33 + k * 22, FLOOR_Y - 42 }; ink_blob(m, 4, C_OLIVE, 1.1f); }
		{ float v[10] = { B.x - 48, FLOOR_Y - 20, B.x - 56, FLOOR_Y - 60, B.x - 40, FLOOR_Y - 90, B.x - 52, FLOOR_Y - 110, B.x - 40, FLOOR_Y - 124 }; ink_tube(v, 5, 3, C_GREEN, 1); }
	}
	if (B.P_RISE < 0.95f) {
		/* heavy purple robe with ermine trim, belly bulging out */
		uint32_t robe = col_mix(C_PURPLE, HEXC(0x4a3a3a), wilt);
		float rb[16] = { hx - 34 * th, FLOOR_Y - 66, hx + 6, FLOOR_Y - 72, hx + 42 * th, FLOOR_Y - 60, hx + 48 * th, FLOOR_Y - 30, hx + 40 * th, FLOOR_Y - 4, hx - 30 * th, FLOOR_Y - 4, hx - 42 * th, FLOOR_Y - 26, hx - 40 * th, FLOOR_Y - 50 };
		ink_blob(rb, 8, robe, 2.2f);
		float er[12] = { hx - 32 * th, FLOOR_Y - 64, hx + 4, FLOOR_Y - 70, hx + 40 * th, FLOOR_Y - 60, hx + 34 * th, FLOOR_Y - 52, hx + 4, FLOOR_Y - 58, hx - 28 * th, FLOOR_Y - 54 };
		ink_blob(er, 6, C_WHITE, 1.4f);
		for (int k = -2; k <= 2; k++) ink_tri(hx + 4 + k * 11 * th - 1, FLOOR_Y - 61, hx + 4 + k * 11 * th + 1, FLOOR_Y - 61, hx + 4 + k * 11 * th, FLOOR_Y - 56, C_INK, 0);
		float belly[10] = { hx - 18 * th, FLOOR_Y - 46, hx + 20 * th, FLOOR_Y - 48, hx + 30 * th, FLOOR_Y - 26, hx + 6, FLOOR_Y - 10, hx - 22 * th, FLOOR_Y - 22 };
		ink_blob(belly, 5, col_mix(robe, C_CREAM, 0.15f), 1.3f);
		/* lazy arm holding a goblet, other arm with the scepter */
		{ float A1[6] = { hx - 28, FLOOR_Y - 52, hx - 48, FLOOR_Y - 40, hx - 42, FLOOR_Y - 26 }; ink_tube(A1, 3, 7, robe, 1.4f); }
		ink_glove(hx - 42, FLOOR_Y - 24, 6.5f, 2);
		float gob[12] = { hx - 50, FLOOR_Y - 44, hx - 38, FLOOR_Y - 44, hx - 40, FLOOR_Y - 34, hx - 43, FLOOR_Y - 30, hx - 45, FLOOR_Y - 30, hx - 48, FLOOR_Y - 34 };
		ink_blob(gob, 6, C_MUSTARD, 1.2f);
		ink_limb(hx + 40, FLOOR_Y - 6, hx + 46, FLOOR_Y - 84, 3.2f, 3.2f, C_MUSTARD, 1.1f);
		float fr[10] = { hx + 40, FLOOR_Y - 88, hx + 46, FLOOR_Y - 96, hx + 53, FLOOR_Y - 90, hx + 52, FLOOR_Y - 82, hx + 44, FLOOR_Y - 80 };
		ink_blob(fr, 5, HEXC(0x8b5a2b), 1.3f);
		ink_glove(hx + 42, FLOOR_Y - 42, 6.5f, -1.6f);
	}
	/* head: lobed rotten pumpkin */
	ink_push(); ink_translate(hx, hy); ink_scale((1 + B.P_RISE * 0.35f) * 1.2f, (1 + B.P_RISE * 0.35f) * (1 - wilt * 0.45f) * 1.2f);
	for (int k = -1; k <= 1; k += 2) { float lobe[12] = { k * 6.0f, -20, k * 20.0f, -18, k * 28.0f, -2, k * 24.0f, 16, k * 10.0f, 23, k * 4.0f, 8 }; ink_blob(lobe, 6, col_mix(skin, C_BROWN, 0.15f), 1.9f); }
	float mid[12] = { -12, -21, 12, -21, 16, -2, 12, 21, -12, 21, -16, -2 };
	ink_blob(mid, 6, col_mix(skin, C_ORANGE, 0.2f), 1.9f);
	{ float r1[6] = { -9, -18, -12, 0, -9, 18 }, r2[6] = { 9, -18, 12, 0, 9, 18 }; ink_curve(r1, 3, 0.9f, 0.6f, 0.6f); ink_curve(r2, 3, 0.9f, 0.6f, 0.6f); }
	{ float rot1[10] = { 9, 9, 15, 7, 18, 12, 14, 16, 9, 14 }; ink_blob(rot1, 5, HEXC(0x5a4a1a), 0.6f); }
	{ float rot2[8] = { -22, -8, -17, -11, -15, -6, -20, -4 }; ink_blob(rot2, 4, HEXC(0x5a4a1a), 0.6f); }
	ink_circle(-4, 6, 1.8f, col_mix(skin, C_BROWN, 0.3f), 0.7f);
	float lx = clampf((player_cx() - hx) / 150, -1, 1);
	float lid = 0.45f + wilt * 0.5f;
	ink_eye(-8, -5, 5.4f, 6.4f, lx, 0.2f, lid);
	ink_eye(8, -5, 5.4f, 6.4f, lx, 0.2f, lid);
	{ float b1[6] = { -15, -10, -9, -13, -3, -11 }, b2[6] = { 3, -11, 9, -13, 15, -10 }; ink_curve(b1, 3, 2.0f, 0.6f, 1.2f); ink_curve(b2, 3, 2.0f, 1.2f, 0.6f); }
	{ float g1[6] = { -13, 0, -8, 2.5f, -3, 0 }, g2[6] = { 3, 0, 8, 2.5f, 13, 0 }; ink_curve(g1, 3, 0.7f, 1, 1); ink_curve(g2, 3, 0.7f, 1, 1); }
	float mo = 3 + B.P_MOUTH * 7;
	float mouth[12] = { -12, 10, 0, 8, 12, 10, 9, 11 + mo, 0, 13 + mo, -9, 11 + mo };
	ink_blob(mouth, 6, HEXC(0x2a0c0a), 1.0f);
	ink_rect(-7, 9.4f, 3.4f, 3.2f, C_CREAM, 0.6f); ink_rect(-1.5f, 9.0f, 3.0f, 2.6f, C_CREAM, 0.6f); ink_rect(4.5f, 9.4f, 3.2f, 3.8f, C_CREAM, 0.6f);
	if (B.P_MOUTH > 0.3f) ink_dot(1, 11 + mo * 0.7f, 3, C_PINK);
	ink_ellipse(8, 19 + sinf(B.t * 0.05f) * 2 + mo * 0.5f, 2, 4, col_alpha(HEXC(0x9bb04a), 0.8f), 0);
	{ float stem[6] = { 0, -20, 3, -28, 0, -34 }; ink_tube(stem, 3, 4.5f, C_GREEN, 1); }
	{ float lf[8] = { 2, -30, 10, -36, 16, -31, 8, -27 }; ink_blob(lf, 4, C_GREEN, 1); }
	ink_pop();
	if (!B.dying || B.deathT < 20) draw_crown(hx + 2, hy - 27 * (1 + B.P_RISE * 0.35f), -0.25f);
	else { float cx = hx - B.P_CROWNX; draw_crown(cx, FLOOR_Y - 8, -B.P_CROWNX * 0.08f); }
	/* buzzing flies */
	for (int k = 0; k < 3; k++) { float a = B.t * 0.15f + k * 2.1f; ink_dot(hx + cosf(a) * 30, hy - 30 + sinf(a * 1.7f) * 8, 1.5f, C_INK); }
}

static void draw_bg(void) {
	gfx_set_depth(3);
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0x8a9a5a), HEXC(0x4d5a33));
	ink_watercolor(14, TOP_W, TOP_H, HEXC(0x8a9a5a));
	ink_circle(70, 50, 24, col_alpha(HEXC(0xe8e0a0), 0.7f), 0);
	ink_haze(HEXC(0x8a9a5a), 0.22f, TOP_W, TOP_H);
	gfx_set_depth(2);
	/* overgrown garden arches & hedges */
	for (int k = 0; k < 5; k++) {
		float x = k * 95 + 10;
		ink_ellipse(x, 150, 50, 40, HEXC(0x3e5a2a), 2);
		ink_ellipse(x + 20, 130, 30, 26, HEXC(0x4a6a32), 1.5f);
	}
	ink_haze(HEXC(0x8a9a5a), 0.12f, TOP_W, TOP_H);
	gfx_set_depth(1);
	for (int k = 0; k < 4; k++) {
		float x = 40 + k * 110;
		ink_rect(x, 120, 10, 86, HEXC(0x9a9078), 1.5f);
		ink_hose(x + 5, 120, x + 30, 90, x + 55, 120, 6, HEXC(0x9a9078), 1.5f);
		ink_hose(x, 130, x + 10, 150, x - 4, 170, 2.5f, C_GREEN, 0.8f);
	}
	/* mushrooms and leaves on the ground */
	arena_floor(HEXC(0x6b5a2a), HEXC(0x4a3a1e), 2);
	for (int k = 0; k < 6; k++) { float x = 20 + k * 64; ink_rect(x - 1.5f, FLOOR_Y - 8, 3, 8, C_CREAM, 1); ink_ellipse(x, FLOOR_Y - 9, 6, 4, k % 2 ? C_RED : C_MUSTARD, 1); }
}

static void portrait(float x, float y, float s) {
	ink_push(); ink_translate(x, y); ink_scale(s, s);
	ink_ellipse(-14, 0, 16, 22, HEXC(0xc9862f), 1.8f); ink_ellipse(14, 0, 16, 22, HEXC(0xc9862f), 1.8f);
	ink_ellipse(0, 0, 18, 24, HEXC(0xd08a35), 1.8f);
	ink_eye(-8, -4, 5, 6, 0, 0.2f, 0.45f); ink_eye(8, -4, 5, 6, 0, 0.2f, 0.45f);
	ink_line(-10, 12, 10, 12, 1.5f, C_INK);
	ink_pop();
	draw_crown(x + 2 * s, y - 22 * s, -0.25f);
}

/* ================= PHASE 4: The Rotten Bloom ================= */
enum { Q_IDLE = 20, Q_PETALS, Q_GATLING, Q_THORNS, Q_POLLEN };
#define FX0 300.0f
#define FY0 (FLOOR_Y - 120)
#define SPIN q[0]
#define GROW q[1]
#define AIM q[2]
#define WILT4 q[3]
#define TWAVE q[4]   /* thorn wave front x */
#define TGAP q[5]
#define PETALS q[6]  /* petals still attached (death) */

static void update_p4(void) {
	if (B.transition) {
		if (B.transition == 45) { B.GROW = 0; B.state = Q_IDLE; B.timer = -30; B.TWAVE = -100; B.PETALS = 12; }
		return;
	}
	B.GROW = approachf(B.GROW, 1, 0.03f);
	B.SPIN += 0.01f;
	if (B.dying) {
		B.WILT4 = approachf(B.WILT4, 1, 0.01f);
		if (B.deathT % 10 == 0 && B.PETALS > 0) { B.PETALS -= 1; part_spawn(PT_LEAF, FX0 + frange(-40, 40), FY0 + frange(-30, 30), frange(-1, 1), 0.5f, 140, 8, irand(2) ? HEXC(0x8a5a8a) : C_MUSTARD); }
		if (B.deathT > 40) B.P_CROWNX = approachf(B.P_CROWNX, 160, 1.6f);
		return;
	}
	B.timer++;
	float fx = FX0 + sinf(B.t * 0.02f) * 8, fy = FY0 + sinf(B.t * 0.03f) * 4;
	B.fx = fx; B.fy = fy;
	boss_hurt(fx, fy, 26);
	hz_circle(fx, fy, 20);
	hz_rect(FX0 - 8, fy + 30, 16, FLOOR_Y - fy - 30);
	/* rolling thorn wave with one safe gap */
	if (B.TWAVE > -60) {
		B.TWAVE += 3.2f * boss_spd();
		for (int k = 0; k < 6; k++) {
			float x = B.TWAVE - k * 18;
			if (x < 0 || x > 260 || fabsf(x - B.TGAP) < 22) continue;
			hz_rect(x - 8, FLOOR_Y - 26, 16, 26);
		}
		if (B.TWAVE > 380) B.TWAVE = -100;
	}
	switch (B.state) {
	case Q_IDLE:
		if (B.timer >= boss_cd(38)) { int a = boss_pick(4); boss_set(Q_IDLE + a); }
		break;
	case Q_PETALS:
		/* razor petals fly out and curve back like boomerangs */
		if (B.timer % boss_cd(22) == 10 && B.count < 3) {
			float a = PI_F + frange(-0.5f, 0.5f);
			Bullet* bl = bullet_spawn(BK_THORN, fx, fy, cosf(a) * 4.6f * boss_spd(), sinf(a) * 4.6f * boss_spd() + 1.0f, BF_NOCULL | (B.count == 1 ? BF_PARRY : 0));
			if (bl) { bl->r = 7; bl->ax = 0.075f * boss_spd(); bl->ay = 0.0f; bl->life = 170; bl->color = HEXC(0x8a5a8a); }
			B.count++; audio_sfx(SFX_WHOOSH, 0.6f);
		}
		if (B.timer > 120) boss_set(Q_IDLE);
		break;
	case Q_GATLING: {
		/* a stream of seeds sweeps from the sky down across the garden floor */
		int tele = boss_cd(30);
		if (B.timer < tele) { B.AIM = PI_F + 0.6f; B.P_MOUTH = 0.5f; break; }
		B.P_MOUTH = 1;
		B.AIM -= 0.011f * boss_spd();
		if (B.timer % 7 == 0) {
			Bullet* bl = bullet_spawn(BK_SEED, fx - 10, fy + 8, cosf(B.AIM) * 4.2f, sinf(B.AIM) * 4.2f, (B.count % 12 == 11) ? BF_PARRY : 0);
			if (bl) bl->r = 4;
			B.count++;
			if ((B.count & 3) == 0) audio_sfx(SFX_SHOT, 0.3f);
		}
		if (B.AIM < PI_F - 0.8f) boss_set(Q_IDLE);
	} break;
	case Q_THORNS:
		if (B.timer == 1) { B.TGAP = frange(60, 220); boss_warn(B.TGAP - 22, FLOOR_Y - 30, 44, 30, 40); audio_sfx(SFX_ROAR, 0.5f); }
		if (B.timer == 40) { B.TWAVE = 0; audio_sfx(SFX_EXPLODE, 0.5f); }
		if (B.timer > 140) boss_set(Q_IDLE);
		break;
	case Q_POLLEN:
		if (B.timer % 16 == 0 && B.count < 6) {
			Bullet* bl = bullet_spawn(BK_SPORE, fx + frange(-30, 30), fy - 20, frange(-1.6f, -0.4f), frange(-1.2f, 0.4f), BF_SHOOTABLE | (B.count == 3 ? BF_PARRY : 0));
			if (bl) { bl->r = 5; bl->p[0] = 11; bl->hp = 4; bl->life = 300; bl->ay = 0.006f; }
			B.count++;
		}
		if (B.timer > 110) boss_set(Q_IDLE);
		break;
	}
}

static void draw_p4(void) {
	float g = B.transition ? 1 - B.transition / 45.0f : B.GROW;
	float fx = FX0 + sinf(B.t * 0.02f) * 8, fy = FY0 + sinf(B.t * 0.03f) * 4;
	float wilt = B.WILT4;
	fy += wilt * 60;
	/* stem with leaves */
	float topY = lerpf(FLOOR_Y, fy + 24, g);
	ink_hose(FX0, FLOOR_Y + 4, FX0 + 20 * sinf(B.t * 0.02f), (FLOOR_Y + topY) * 0.5f, fx, topY, 12, HEXC(0x4f6b2e), 2);
	for (int k = 0; k < 3; k++) {
		float ly = lerpf(FLOOR_Y - 10, topY, 0.25f + k * 0.25f), s = k % 2 ? 1.0f : -1.0f;
		ink_push(); ink_translate(FX0 + s * 6, ly); ink_rotate(s * (0.5f + sinf(B.t * 0.04f + k) * 0.15f) + wilt * s);
		ink_ellipse(s * 20, 0, 20, 8, HEXC(0x5e7a3a), 1.6f); ink_line(0, 0, s * 36, 0, 1, col_alpha(C_INK, 0.5f));
		ink_pop();
	}
	/* thorn wave */
	if (B.TWAVE > -60) for (int k = 0; k < 6; k++) {
		float x = B.TWAVE - k * 18;
		if (x < 0 || x > 260 || fabsf(x - B.TGAP) < 22) continue;
		ink_tri(x - 9, FLOOR_Y, x, FLOOR_Y - 28, x + 9, FLOOR_Y, C_BROWN, 1.5f);
		ink_tri(x - 4, FLOOR_Y, x + 5, FLOOR_Y - 16, x + 12, FLOOR_Y, HEXC(0x5a3a1a), 1.2f);
	}
	if (g < 0.2f) return;
	ink_push(); ink_translate(fx, fy); ink_scale(g, g);
	/* rotting petals */
	int np = B.dying ? (int)B.PETALS : 12;
	for (int k = 0; k < np; k++) {
		float a = TAU_F * k / 12 + B.SPIN;
		ink_push(); ink_rotate(a);
		ink_ellipse(40, 0, 20, 9, k % 2 ? HEXC(0x8a5a8a) : HEXC(0x9a6a3a), 1.6f);
		ink_dot(48, 2, 2.5f, col_alpha(HEXC(0x4a3a1a), 0.6f));
		ink_pop();
	}
	uint32_t face = col_mix(HEXC(0xc9862f), C_WHITE, boss_flash_mix());
	ink_circle(0, 0, 28, HEXC(0x5a3a1a), 2);
	for (int k = 0; k < 14; k++) { float a = TAU_F * k / 14; ink_dot(cosf(a) * 23, sinf(a) * 23, 2, HEXC(0x3a2410)); }
	ink_circle(0, 2, 20, face, 1.5f);
	float lx = clampf((player_cx() - fx) / 150, -1, 1);
	ink_eye(-7, -2, 4.5f, 5.5f, lx, 0.3f, 0.35f + wilt * 0.6f);
	ink_eye(7, -2, 4.5f, 5.5f, lx, 0.3f, 0.35f + wilt * 0.6f);
	ink_limb(-13, -10, -3, -7, 2.5f, 2, C_INK, 0); ink_limb(3, -7, 13, -10, 2, 2.5f, C_INK, 0);
	ink_ellipse(0, 11, 8, 2 + B.P_MOUTH * 5, C_INK, 0);
	ink_ellipse(4, 15 + B.P_MOUTH * 3, 2, 3, col_alpha(HEXC(0x9bb04a), 0.8f), 0);
	ink_pop();
	if (!B.dying || B.deathT < 40) draw_crown(fx + 2, fy - 22 * g, -0.2f);
	else draw_crown(fx - B.P_CROWNX, FLOOR_Y - 8, -B.P_CROWNX * 0.08f);
}

const BossDef BOSS_ROTTEN = {
	"The Rotten King", "Monarch of the Compost Heap", "\"Bow before your... *yawn*... king.\"", "The Overgrown Garden",
	2250, 130, SONG_BOSS4, 0, init, update, draw, draw_bg, NULL, portrait
};
