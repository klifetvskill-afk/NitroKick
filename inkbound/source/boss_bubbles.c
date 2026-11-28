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
	if (B.intro) return;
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
		boss_hurt(B.x, hy + 26, 32);
		boss_hurt(B.x, hy, 22);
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
	uint32_t skin = col_mix(HEXC(0xf0c39a), C_WHITE, fl);
	float cheek = B.P_CHEEK;
	/* face */
	ink_ellipse(0, 0, 21, 19, skin, 2);
	ink_ellipse(-13, 6, 7 + cheek * 5, 6 + cheek * 4, col_mix(HEXC(0xf2a98d), C_WHITE, fl), 1.2f);
	ink_ellipse(13, 6, 7 + cheek * 5, 6 + cheek * 4, col_mix(HEXC(0xf2a98d), C_WHITE, fl), 1.2f);
	/* eyes */
	float lx = clampf((player_cx() - x) / 150, -1, 1), ly = clampf((player_cy() - y) / 150, -1, 1);
	if (dazed) {
		ink_ring(-7, -5, 3.5f, 1.2f, C_INK); ink_ring(7, -5, 3.5f, 1.2f, C_INK);
	} else {
		ink_eye(-7, -5, 4.2f, 5.5f, lx, ly, 0.15f);
		ink_eye(7, -5, 4.2f, 5.5f, lx, ly, 0.15f);
		ink_ring(7, -5, 6.3f, 1.6f, C_MUSTARD); /* monocle */
		ink_hose(12, -1, 17, 8, 14, 18, 0.9f, C_MUSTARD, 0);
		ink_limb(-12, -13, -3, -11, 2.4f, 1.6f, C_INK, 0); /* brows */
		ink_limb(3, -11, 12, -13, 1.6f, 2.4f, C_INK, 0);
	}
	/* nose + moustache */
	ink_ellipse(0, 3, 5.5f, 4.5f, HEXC(0xd9685a), 1.3f);
	ink_hose(-1, 8, -10, 6, -16, 0, 3.2f, C_BROWN, 1.0f);
	ink_hose(1, 8, 10, 6, 16, 0, 3.2f, C_BROWN, 1.0f);
	ink_circle(-16, -1, 2.2f, C_BROWN, 0.8f); ink_circle(16, -1, 2.2f, C_BROWN, 0.8f);
	/* mouth */
	if (cheek > 0.4f) ink_circle(0, 13, 2.5f, C_INK, 0);
	else ink_ellipse(0, 13, 6, 3 + (B.state == ST_SOAP ? 2 : 0), C_INK, 0);
	/* top hat */
	ink_push(); ink_translate(2, -17); ink_rotate(-0.15f + sinf(B.t * 0.05f) * 0.05f);
	ink_rect(-17, -4, 34, 6, C_INK, 1);
	ink_rect(-11, -26, 22, 23, C_INK, 1);
	ink_rect(-11, -9, 22, 5, C_RED, 0);
	ink_circle(9, -24, 2, col_alpha(C_WHITE, 0.4f), 0);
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
	/* claw feet */
	ink_ellipse(x - 34, ty - 4, 6, 5, C_MUSTARD, 1.2f);
	ink_ellipse(x + 34, ty - 4, 6, 5, C_MUSTARD, 1.2f);
	/* tub */
	float tub[16] = { x - 50, ty - 38, x + 50, ty - 38, x + 46, ty - 20, x + 38, ty - 8, x + 20, ty - 4, x - 20, ty - 4, x - 38, ty - 8, x - 46, ty - 20 };
	ink_poly(tub, 8, C_CREAM, 2.2f);
	ink_rect(x - 52, ty - 42, 104, 7, C_WHITE, 1.5f);
	ink_line(x - 30, ty - 26, x + 30, ty - 26, 1, col_alpha(C_SEPIA, 0.6f));
	ink_shine(x - 32, ty - 30, 5);
}

static void draw(void) {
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
	ink_push(); ink_translate(x, hy + 36 + bob); ink_scale(inf, inf);
	ink_ellipse(0, 0, 30, 24, suit, 2);
	for (int k = -2; k <= 2; k++) ink_line(-26 + fabsf((float)k) * 4, k * 8, 26 - fabsf((float)k) * 4, k * 8, 2.2f, C_CREAM);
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
	draw_head(x, hy + bob, inf, 0);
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
	for (int y = 0; y < 8; y++) for (int x = 0; x < 15; x++) {
		float px = x * 30 + (y & 1) * 15 - 10, py = y * 26;
		gfx_rect(px + 1, py + 1, 27, 23, col_alpha(C_CREAM, 0.12f));
	}
	gfx_set_depth(2);
	/* big round window with steam */
	ink_circle(110, 70, 46, HEXC(0xdfe9d6), 3);
	ink_line(64, 70, 156, 70, 3, C_INK); ink_line(110, 24, 110, 116, 3, C_INK);
	for (int k = 0; k < 3; k++) ink_circle(90 + k * 30 + sinf(G.frame * 0.01f + k) * 6, 60 - k * 8, 14, col_alpha(C_WHITE, 0.35f), 0);
	/* hanging towels & pipes */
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

const BossDef BOSS_BUBBLES = {
	"Baron Bubbles", "The Sudsy Aristocrat", "\"A gentleman never fights... dry!\"", "The Steam Baths",
	1500, 95, SONG_BOSS1, 0, init, update, draw, draw_bg, NULL, portrait
};
