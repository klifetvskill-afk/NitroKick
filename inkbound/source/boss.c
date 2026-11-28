/* boss.c - Boss framework (phases, damage, telegraphs, death sequence) */
#include "boss.h"
#include "player.h"
#include "projectile.h"
#include "particles.h"
#include "audio.h"

Boss B;
const BossDef* g_bossDefs[5] = { &BOSS_BUBBLES, &BOSS_MARIONETTE, &BOSS_CLOCKWORK, &BOSS_ROTTEN, &BOSS_ILLUSIONIST };

typedef struct { float x, y, w, h; int t, max; } Warn;
#define MAX_WARN 12
static Warn s_warn[MAX_WARN];

void boss_start(int id) {
	memset(&B, 0, sizeof(B));
	memset(s_warn, 0, sizeof(s_warn));
	B.id = id;
	B.phase = 1;
	B.maxHp = B.hp = g_bossDefs[id]->hp * diff_mul(0.75f, 1.0f, 1.25f);
	B.intro = 110;
	B.facing = -1;
	B.lastAttack = -1;
	g_bossDefs[id]->init();
}

int boss_cd(int f) { return (int)(f * diff_mul(1.3f, 1.0f, 0.78f)); }
float boss_spd(void) { return diff_mul(0.82f, 1.0f, 1.15f); }
int boss_expert(void) { return G.diff == DIFF_EXPERT; }
void boss_set(int s) { B.state = s; B.timer = 0; B.count = 0; if (s) B.squash = 1.0f; }
int boss_pick(int n) {
	int a = 1 + irand(n);
	if (n > 1 && a == B.lastAttack) a = 1 + (a % n);
	B.lastAttack = a;
	return a;
}
void boss_hurt(float x, float y, float r) { if (boss_vulnerable()) hurt_circle(x, y, r, OWN_BOSS, 0); }
int boss_vulnerable(void) { return !B.intro && !B.transition && !B.dying; }

void boss_warn(float x, float y, float w, float h, int frames) {
	for (int i = 0; i < MAX_WARN; i++) if (s_warn[i].t <= 0) {
		s_warn[i].x = x; s_warn[i].y = y; s_warn[i].w = w; s_warn[i].h = h; s_warn[i].t = s_warn[i].max = frames;
		return;
	}
}

void boss_warn_tick(void) { for (int i = 0; i < MAX_WARN; i++) if (s_warn[i].t > 0) s_warn[i].t--; }
void boss_warn_clear(void) { memset(s_warn, 0, sizeof(s_warn)); }

void boss_warn_draw(void) {
	for (int i = 0; i < MAX_WARN; i++) {
		Warn* w = &s_warn[i];
		if (w->t <= 0) continue;
		float k = (float)w->t / w->max;
		float blink = ((w->t / 4) & 1) ? 0.45f : 0.22f;
		gfx_rect(w->x - G.camX, w->y - G.camY, w->w, w->h, col_alpha(C_RED, blink));
		/* hatched edge lines like a hand drawn warning */
		gfx_line(w->x - G.camX, w->y - G.camY, w->x - G.camX, w->y + w->h - G.camY, 1.2f, col_alpha(C_RED, 0.9f));
		gfx_line(w->x + w->w - G.camX, w->y - G.camY, w->x + w->w - G.camX, w->y + w->h - G.camY, 1.2f, col_alpha(C_RED, 0.9f));
		if (k > 0.2f) {
			float cx = w->x + w->w * 0.5f - G.camX, cy = w->y + (w->h > 40 ? 18 : w->h * 0.5f) - G.camY;
			ink_text(cx, cy - 6, 12, C_CREAM, ALIGN_CENTER, "!");
		}
	}
}

float boss_flash_mix(void) { return clampf(B.flash, 0, 1) * 0.55f; }

void boss_explosions(float x, float y, float rx, float ry) {
	if (B.deathT % 7 == 0) {
		float ex = x + frange(-rx, rx), ey = y + frange(-ry, ry);
		part_burst(PT_SMOKE, ex, ey, 4, 2, 6, C_CREAM);
		part_spawn(PT_FLASH, ex, ey, 0, 0, 10, 16, C_WHITE);
		part_burst(PT_STAR, ex, ey, 2, 3, 4, C_MUSTARD);
		audio_sfx(SFX_EXPLODE, 0.5f);
		cam_shake(2);
	}
}

void boss_damage(float dmg, float x, float y) {
	if (!boss_vulnerable()) return;
	B.hp -= dmg;
	B.flash = 1.0f;
	G.stats.damageDealt += dmg;
	player_add_energy(dmg * 0.75f);
	if ((G.frame & 3) == 0) audio_sfx(SFX_HIT, 0.25f);
	if (B.hp <= 0) {
		B.hp = 0;
		B.dying = 1; B.deathT = 0;
		bullets_clear(1);
		hz_clear();
		audio_sfx(SFX_KNOCKOUT, 1.0f);
		hitstop(20);
		cam_shake(8);
		return;
	}
	int newPhase = B.hp < B.maxHp * 0.25f ? 4 : (B.hp < B.maxHp * 0.5f ? 3 : (B.hp < B.maxHp * 0.75f ? 2 : 1));
	if (newPhase > B.phase) {
		B.phase = newPhase;
		B.transition = newPhase == 4 ? 110 : 80;
		G.flash = 1;
		bullets_clear(1);
		audio_sfx(SFX_PHASE, 0.9f);
		cam_shake(6);
		hitstop(10);
		boss_set(0);
	}
}

void boss_update(void) {
	B.t++;
	B.flash *= 0.8f;
	B.squash *= 0.9f;
	boss_warn_tick();
	if (B.intro > 0) {
		B.intro--;
		if (B.intro == 60) audio_sfx(SFX_ROAR, 0.7f);
	}
	if (B.transition > 0) {
		B.transition--;
		/* transformation: smoke puffs and ink bursts around the boss */
		if (B.transition % 7 == 0) {
			part_burst(PT_SMOKE, B.fx + frange(-40, 40), B.fy + frange(-40, 30), 2, 1.5f, 8, C_CREAM);
			part_burst(PT_INK, B.fx + frange(-30, 30), B.fy + frange(-30, 30), 3, 3, 2, C_INK);
		}
		if (B.phase == 4 && B.transition == 45) { part_burst(PT_SMOKE, B.fx, B.fy, 22, 3.5f, 12, C_CREAM); part_spawn(PT_FLASH, B.fx, B.fy, 0, 0, 16, 90, C_WHITE); audio_sfx(SFX_EXPLODE, 1); audio_sfx(SFX_ROAR, 0.9f); cam_shake(9); }
	}
	if (B.dying) {
		B.deathT++;
		if (B.deathT == 200) game_fight_won();
	}
	g_bossDefs[B.id]->update();
	G.stats.bossProgress = 1.0f - B.hp / B.maxHp;
}

static void boss_draw_anim(void) {
	/* rubber-hose life: bounce with the music, wind up before attacks, 24 drawings per second */
	int realT = B.t;
	B.t = (int)ink_anim_time((float)B.t);
	float sq = B.dying ? 0 : B.squash, wind = sinf(sq * PI_F) * 0.14f;
	float bob = B.dying ? 0 : beat_bounce() * 0.035f;
	float px = B.fx, py = B.fy + 50;
	ink_push(); ink_translate(px, py);
	ink_scale(1 + wind - bob, 1 - wind + bob);
	ink_translate(-px, -py);
	g_bossDefs[B.id]->draw();
	ink_pop();
	B.t = realT;
}

void boss_draw(void) {
	if (B.intro > 70) {
		/* entrance: the boss pops onto the stage with a cartoon squash & stretch */
		float t = (110 - B.intro) / 40.0f;
		float s = t < 0.6f ? t / 0.6f * 1.15f : 1.15f - (t - 0.6f) / 0.4f * 0.15f;
		float px = B.fx, py = FLOOR_Y;
		ink_push(); ink_translate(px, py); ink_scale(s * (2 - s), s); ink_translate(-px, -py);
		boss_draw_anim();
		ink_pop();
		if (B.intro == 109) { part_burst(PT_SMOKE, B.fx, FLOOR_Y - 20, 14, 3, 9, C_CREAM); audio_sfx(SFX_BELL, 0.7f); }
		return;
	}
	boss_draw_anim();
}
void boss_draw_bg(void) { g_bossDefs[B.id]->drawBg(); }
/* foreground props in front of the action (dark silhouettes, like a stage) */
static void fg_props(void) {
	uint32_t sil = col_alpha(C_INK, 0.92f);
	ink_set_shading(0);
	switch (B.id) {
	case 0: /* bucket, sponge and rising steam */
		ink_rect(-6, 204, 40, 40, sil, 0); ink_ellipse(14, 204, 22, 6, sil, 0);
		ink_hose(30, 210, 40, 190, 26, 182, 3, sil, 0);
		ink_ellipse(380, 226, 26, 16, sil, 0);
		for (int k = 0; k < 3; k++) { float y = fmodf(G.frame * 0.4f + k * 80, 240); ink_dot(20 + k * 6 + sinf(y * 0.05f) * 8, 240 - y, 14 + y * 0.05f, col_alpha(C_WHITE, 0.07f)); }
		break;
	case 1: /* theatre seats and audience heads */
		for (int k = 0; k < 9; k++) { float x = k * 48 - 10, bob = sinf(G.frame * 0.04f + k * 1.3f) * 1.5f; ink_rect(x, 226, 40, 20, sil, 0); if (k % 2) { ink_circle(x + 20, 218 + bob, 9, sil, 0); ink_ellipse(x + 13, 210 + bob, 3, 5, sil, 0); } }
		break;
	case 2: /* big gears in the corners */
		ink_gear(-10, 240, 40, 12, G.frame * 0.01f, sil);
		ink_gear(412, 232, 30, 10, -G.frame * 0.014f, sil);
		break;
	case 3: /* ferns and leaves */
		for (int s = 0; s < 2; s++) {
			float bx = s ? 404 : -4;
			for (int k = 0; k < 4; k++) { float a = (s ? PI_F + 0.4f : -0.4f) + (s ? -1 : 1) * k * 0.3f + sinf(G.frame * 0.03f + k) * 0.05f;
				ink_push(); ink_translate(bx, 244); ink_rotate(a - PI_F * 0.5f * (s ? -1 : 1) * 0);
				ink_ellipse(cosf(a) * 30, -38 + k * 6, 30, 9, sil, 0); ink_pop(); }
		}
		break;
	case 4: /* circus balloons on strings and a ring post */
		for (int k = 0; k < 3; k++) { float x = 16 + k * 14, y = 150 + sinf(G.frame * 0.04f + k) * 4 - k * 10; ink_line(x, y + 12, 30, 240, 1, sil); ink_ellipse(x, y, 9, 11, sil, 0); }
		ink_rect(372, 150, 10, 90, sil, 0); ink_ellipse(377, 150, 12, 5, sil, 0);
		break;
	}
	ink_set_shading(1);
}

void boss_draw_fg(void) {
	if (g_bossDefs[B.id]->drawFg) g_bossDefs[B.id]->drawFg();
	fg_props();
	/* drifting dust motes in the stage light */
	for (int k = 0; k < 10; k++) {
		float x = fmodf(k * 61.0f + G.frame * (0.1f + k * 0.02f), 420) - 10, y = fmodf(k * 37.0f + sinf(G.frame * 0.01f + k) * 20 + 300, 200);
		gfx_circle(x, y, 1 + (k % 2), col_alpha(C_CREAM, 0.35f));
	}
}

/* common floor renderer: wooden planks / tiles / earth */
void arena_floor(uint32_t top, uint32_t body, int style) {
	gfx_set_depth(0);
	ink_rect(-4, FLOOR_Y, TOP_W + 8, TOP_H - FLOOR_Y + 4, body, 2.0f);
	gfx_rect(0, FLOOR_Y, TOP_W, 4, top);
	gfx_line(0, FLOOR_Y, TOP_W, FLOOR_Y, 2.0f, C_INK);
	for (int i = 0; i < 12; i++) {
		float x = i * 36.0f + (style == 1 ? 18 : 0);
		if (style == 0) ink_line(x, FLOOR_Y + 4, x - 6, TOP_H, 1.0f, col_alpha(C_INK, 0.5f));
		else if (style == 1) { ink_line(x, FLOOR_Y + 4, x, FLOOR_Y + 18, 1.0f, col_alpha(C_INK, 0.5f)); ink_line(x + 18, FLOOR_Y + 18, x + 18, TOP_H, 1.0f, col_alpha(C_INK, 0.5f)); }
		else ink_dot(x + 10, FLOOR_Y + 12 + (i % 3) * 6, 2 + (i % 2), col_alpha(C_INK, 0.3f));
	}
	if (style == 1) ink_line(0, FLOOR_Y + 18, TOP_W, FLOOR_Y + 18, 1.0f, col_alpha(C_INK, 0.5f));
}

void boss_tint(float a, uint32_t c) { if (a > 0) gfx_rect(0, 0, TOP_W, TOP_H, col_alpha(c, a)); }
