/* level.c - Level Manager: level construction, camera, collectibles, rendering */
#include "level.h"
#include "game.h"
#include "player.h"
#include "enemy.h"
#include "projectile.h"
#include "particles.h"
#include "audio.h"
#include "save.h"
#include "boss.h"

Level g_level;
const char* g_levelNames[3] = { "Inkwell Woods", "Gaslight Alley", "Candlewick Factory" };

enum { ST_GROUND = 0, ST_PLANK = 1, ST_THORN = 2, ST_TRUNK = 3, ST_ROOF = 4, ST_CHIMNEYWALL = 5, ST_METAL = 6, ST_CRATE = 7, ST_WALL = 8 };

static void ground(float x0, float x1, float top, int style) { world_add(x0, top, x1 - x0, 300 - top, SF_SOLID, style); }
static void plat(float x, float y, float w, int style) { world_add(x, y, w, 8, SF_ONEWAY, style); }
static void block(float x, float y, float w, float h, int style) { world_add(x, y, w, h, SF_SOLID, style); }
static void hazard(float x, float y, float w, float h) { world_add(x, y, w, h, SF_HAZARD, ST_THORN); }
static void secret(float x, float y, float w, float h, int style) { world_add(x, y, w, h, SF_SECRET, style); }
static void crumble(float x, float y, float w) { world_add(x, y, w, 8, SF_ONEWAY | SF_CRUMBLE, ST_PLANK); }
static void mover(float x, float y, float w, float rx, float ry, float sp) { world_add_mover(x, y, w, 8, SF_ONEWAY, ST_PLANK, rx, ry, sp, 0); }
static int s_coin;
static void coin(float x, float y) { if (s_coin < 5) { g_level.coins[s_coin].x = x; g_level.coins[s_coin].y = y; g_level.coins[s_coin].taken = (g_save.levelCoins[g_level.id] >> s_coin) & 1; s_coin++; } }
static void en(EnemyType t, float x, float y) { enemy_spawn(t, x, y); }

static void build_woods(void) {
	g_level.length = 3000;
	ground(0, 520, 206, ST_GROUND);
	en(EN_ACORN, 330, 206); en(EN_MUSHROOM, 470, 206);
	ground(580, 900, 206, ST_GROUND);
	plat(620, 160, 60, ST_PLANK); plat(712, 126, 64, ST_PLANK);
	coin(744, 106);
	hazard(820, 196, 44, 10);
	en(EN_WASP, 820, 110); en(EN_ACORN, 680, 206);
	ground(900, 1300, 206, ST_GROUND);
	block(1010, 172, 290, 34, ST_GROUND);
	en(EN_ACORN, 1150, 172); en(EN_MUSHROOM, 1260, 172);
	plat(1200, 120, 60, ST_PLANK);
	coin(1230, 100);
	mover(1312, 184, 44, 26, 0, 0.03f);
	ground(1400, 1920, 206, ST_GROUND);
	g_level.checkX = 1440; g_level.checkY = 206;
	en(EN_MUSHROOM, 1520, 206);
	plat(1540, 150, 56, ST_PLANK); plat(1610, 112, 56, ST_PLANK);
	coin(1638, 92);
	/* hollow tree: the trunk is a fake wall hiding a coin */
	block(1700, 60, 70, 80, ST_TRUNK);
	secret(1700, 140, 70, 66, ST_TRUNK);
	coin(1735, 186);
	en(EN_WASP, 1840, 120); en(EN_ACORN, 1880, 206);
	ground(1990, 2300, 206, ST_GROUND);
	plat(1925, 170, 50, ST_PLANK);
	hazard(2080, 196, 50, 10);
	en(EN_WASP, 2150, 100); en(EN_ACORN, 2220, 206); en(EN_MUSHROOM, 2280, 206);
	crumble(2312, 182, 34); crumble(2362, 168, 34); crumble(2412, 182, 34);
	coin(2378, 140);
	ground(2460, 3000, 206, ST_GROUND);
	g_level.lockLeft = 2580; g_level.trigger = 2620;
	g_level.mbIdx = enemy_spawn(EN_MB_STUMP, 2900, 206);
	g_level.exitX = 2960; g_level.exitY = 206;
}

static void build_alley(void) {
	g_level.length = 3000;
	ground(0, 300, 196, ST_ROOF);
	en(EN_RAT, 380, 196);
	ground(340, 620, 176, ST_ROOF);
	en(EN_CHIMNEY, 560, 176);
	plat(430, 120, 60, ST_PLANK);
	coin(460, 100);
	mover(640, 170, 44, 0, 30, 0.035f);
	ground(720, 1000, 186, ST_ROOF);
	en(EN_LAMPGHOST, 850, 110); en(EN_RAT, 960, 186);
	crumble(1010, 170, 34); crumble(1060, 160, 34);
	ground(1110, 1460, 166, ST_ROOF);
	en(EN_CHIMNEY, 1260, 166); en(EN_RAT, 1400, 166);
	/* fake chimney stack */
	block(1330, 96, 40, 40, ST_CHIMNEYWALL);
	secret(1330, 136, 40, 30, ST_CHIMNEYWALL);
	coin(1350, 152);
	g_level.checkX = 1150; g_level.checkY = 166;
	mover(1480, 160, 44, 40, 0, 0.025f);
	ground(1580, 1880, 196, ST_ROOF);
	plat(1640, 140, 50, ST_PLANK); plat(1720, 104, 50, ST_PLANK);
	coin(1745, 84);
	en(EN_LAMPGHOST, 1700, 60); en(EN_CHIMNEY, 1840, 196);
	ground(1940, 2240, 176, ST_ROOF);
	en(EN_RAT, 2100, 176); en(EN_LAMPGHOST, 2160, 100);
	hazard(2040, 166, 40, 10);
	crumble(2260, 170, 30); mover(2320, 160, 40, 20, 20, 0.04f);
	coin(2338, 120);
	ground(2400, 3000, 196, ST_ROOF);
	g_level.lockLeft = 2560; g_level.trigger = 2600;
	g_level.mbIdx = enemy_spawn(EN_MB_CAT, 2860, 196);
	g_level.exitX = 2960; g_level.exitY = 196;
}

static void build_factory(void) {
	g_level.length = 3100;
	ground(0, 460, 206, ST_METAL);
	en(EN_CANDLE, 300, 206); en(EN_VENT, 400, 206);
	block(470, 150, 60, 12, ST_METAL);
	ground(560, 900, 206, ST_METAL);
	en(EN_WAXDRONE, 700, 100); en(EN_VENT, 640, 206); en(EN_VENT, 760, 206);
	block(800, 176, 60, 30, ST_CRATE); block(820, 146, 40, 30, ST_CRATE);
	coin(840, 126);
	mover(920, 180, 44, 50, 0, 0.03f);
	ground(1040, 1400, 206, ST_METAL);
	en(EN_CANDLE, 1150, 206); en(EN_CANDLE, 1300, 206); en(EN_WAXDRONE, 1250, 90);
	plat(1180, 150, 60, ST_PLANK);
	g_level.checkX = 1080; g_level.checkY = 206;
	/* hidden storage room behind a fake wall */
	block(1340, 60, 60, 90, ST_WALL);
	secret(1340, 150, 60, 56, ST_WALL);
	coin(1370, 190);
	mover(1420, 170, 40, 0, 40, 0.03f); mover(1500, 150, 40, 0, 40, 0.03f);
	coin(1520, 90);
	ground(1580, 1960, 206, ST_METAL);
	en(EN_VENT, 1660, 206); en(EN_VENT, 1700, 206); en(EN_VENT, 1740, 206);
	plat(1650, 140, 110, ST_PLANK);
	en(EN_WAXDRONE, 1800, 80); en(EN_CANDLE, 1900, 206);
	crumble(1980, 180, 32); crumble(2030, 166, 32); crumble(2080, 152, 32); crumble(2130, 166, 32);
	coin(2096, 120);
	ground(2180, 2500, 206, ST_METAL);
	en(EN_CANDLE, 2300, 206); en(EN_VENT, 2400, 206); en(EN_WAXDRONE, 2420, 90);
	hazard(2230, 196, 40, 10);
	ground(2500, 3100, 206, ST_METAL);
	g_level.lockLeft = 2640; g_level.trigger = 2680;
	g_level.mbIdx = enemy_spawn(EN_MB_GOLEM, 2960, 206);
	g_level.exitX = 3060; g_level.exitY = 206;
}

void level_load(int id) {
	memset(&g_level, 0, sizeof(g_level));
	g_level.id = id;
	g_level.wallL = g_level.wallR = -1;
	s_coin = 0;
	world_clear(3200, 240);
	g_world.killY = 260;
	enemy_clear();
	boss_warn_clear();
	if (id == 0) build_woods();
	else if (id == 1) build_alley();
	else build_factory();
	g_world.width = g_level.length;
	player_reset(40, 150, 1);
}

int level_miniboss_active(void) { return g_level.mbActive; }
float level_lock_left(void) { return g_level.lockLeft; }
float level_progress(void) { return clampf(P.body.x / g_level.exitX, 0, 1); }

void level_miniboss_defeated(void) {
	g_level.mbActive = 0; g_level.mbDone = 1;
	if (g_level.wallR >= 0) g_world.s[g_level.wallR].flags |= SF_DEAD;
	bullets_clear(1);
	part_burst(PT_CONFETTI, G.camX + 200, 40, 40, 4, 4, C_MUSTARD);
	game_toast("Mini-boss defeated!");
}

void level_respawn_checkpoint(void) { }

void level_camera(void) {
	float target = P.body.x - 170 + P.facing * 30;
	if (g_level.mbActive) target = g_level.lockLeft;
	G.camX = lerpf(G.camX, target, g_level.mbActive ? 0.08f : 0.12f);
	G.camX = clampf(G.camX, 0, g_level.length - TOP_W);
	G.camY = 0;
}

void level_update(void) {
	boss_warn_tick();
	/* mini-boss arena */
	if (!g_level.mbActive && !g_level.mbDone && P.body.x > g_level.trigger) {
		g_level.mbActive = 1;
		g_level.wallL = world_add(g_level.lockLeft - 10, -200, 10, 500, SF_SOLID, ST_WALL);
		g_level.wallR = world_add(g_level.lockLeft + TOP_W, -200, 10, 500, SF_SOLID, ST_WALL);
		audio_sfx(SFX_ROAR, 0.8f);
		game_toast(enemy_name(g_en[g_level.mbIdx].type));
	}
	/* coins */
	for (int i = 0; i < 5; i++) {
		if (g_level.coins[i].taken & 2) continue;
		float cx = g_level.coins[i].x, cy = g_level.coins[i].y;
		if (circle_aabb(cx, cy, 8, P.body.x - 6, P.body.y - P.body.h, 12, P.body.h)) {
			if (!(g_level.coins[i].taken & 1)) G.stats.coins++;
			g_level.coins[i].taken |= 2;
			g_level.coinsThisRun |= 1 << i;
			audio_sfx(SFX_COIN, 0.8f);
			part_burst(PT_STAR, cx, cy, 6, 2.5f, 3, C_MUSTARD);
			part_text(cx, cy - 12, "+1", C_MUSTARD);
		}
	}
	/* secret walls fade when the player is inside */
	for (int i = 0; i < g_world.n; i++) {
		Solid* s = &g_world.s[i];
		if (!(s->flags & SF_SECRET)) continue;
		int in = aabb_overlap(P.body.x - 6, P.body.y - P.body.h, 12, P.body.h, s->x, s->y, s->w, s->h);
		if (in && s->reveal < 0.1f) { audio_sfx(SFX_MAGIC, 0.5f); game_toast("Secret area!"); g_level.secretsFound++; }
		s->reveal = approachf(s->reveal, in ? 1.0f : (s->reveal > 0.5f ? 0.6f : 0), 0.08f);
	}
	/* checkpoint */
	if (!g_level.checkHit && P.body.x > g_level.checkX) {
		g_level.checkHit = 1; audio_sfx(SFX_BELL, 0.7f); game_toast("Checkpoint!");
		part_burst(PT_CONFETTI, g_level.checkX, g_level.checkY - 40, 16, 3, 3, C_RED);
	}
	/* exit */
	if (!g_level.finished && g_level.mbDone && P.body.x > g_level.exitX - 10) {
		g_level.finished = 1;
		P.state = PS_WIN;
		game_fight_won();
	}
}

/* ---------------- rendering ---------------- */
static void bg_woods(void) {
	float cx = G.camX;
	gfx_set_depth(4);
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0xe9d9a6), HEXC(0xc2b07a));
	ink_watercolor(21, TOP_W, TOP_H, HEXC(0xe9d9a6));
	ink_circle(320, 50, 22, col_alpha(C_CREAM, 0.9f), 0);
	gfx_set_depth(3);
	for (int k = -1; k < 8; k++) { float x = k * 70 - fmodf(cx * 0.2f, 70); ink_ellipse(x, 170, 50, 60, HEXC(0x9aa06a), 0); }
	ink_haze(HEXC(0xe9d9a6), 0.25f, TOP_W, TOP_H);
	gfx_set_depth(2);
	for (int k = -1; k < 7; k++) {
		float x = k * 90 - fmodf(cx * 0.45f, 90);
		ink_rect(x + 30, 60, 14, 150, HEXC(0x6b5a3a), 1.5f);
		ink_circle(x + 37, 60, 34, HEXC(0x5e7a3a), 1.8f);
		ink_circle(x + 15, 80, 22, HEXC(0x6b8a42), 1.5f);
	}
}
static void bg_alley(void) {
	float cx = G.camX;
	gfx_set_depth(4);
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0x2a3350), HEXC(0x4a4a5a));
	ink_watercolor(22, TOP_W, TOP_H, HEXC(0x2a3350));
	ink_circle(80, 46, 20, HEXC(0xf2e4b0), 2);
	ink_circle(88, 42, 17, HEXC(0x2a3350), 0);
	for (int k = 0; k < 18; k++) ink_dot((k * 97) % 400, (k * 53) % 90 + 6, 1 + (k % 2), col_alpha(C_CREAM, 0.7f));
	gfx_set_depth(3);
	for (int k = -1; k < 10; k++) { float x = k * 50 - fmodf(cx * 0.2f, 50); float h = 60 + (k * 37 % 5) * 14; ink_rect(x, 200 - h, 44, h + 40, HEXC(0x262a3a), 0); for (int w = 0; w < 3; w++) gfx_rect(x + 8 + w * 12, 210 - h + 10, 5, 7, (k + w) % 3 ? col_alpha(C_MUSTARD, 0.6f) : col_alpha(C_INK, 0.4f)); }
	ink_haze(HEXC(0x2a3350), 0.25f, TOP_W, TOP_H);
	gfx_set_depth(2);
	for (int k = -1; k < 6; k++) { float x = k * 110 - fmodf(cx * 0.5f, 110); ink_limb(x + 50, 100, x + 50, 220, 3, 3, C_INK, 0); ink_ellipse(x + 50, 96, 6, 8, col_alpha(C_MUSTARD, 0.9f), 1.5f); ink_dot(x + 50, 98, 18, col_alpha(C_MUSTARD, 0.12f)); }
}
static void bg_factory(void) {
	float cx = G.camX;
	gfx_set_depth(4);
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0x5a3a2a), HEXC(0x2e1e16));
	ink_watercolor(23, TOP_W, TOP_H, HEXC(0x5a3a2a));
	gfx_set_depth(3);
	for (int k = -1; k < 6; k++) { float x = k * 100 - fmodf(cx * 0.2f, 100); ink_rect(x + 20, 30, 30, 200, HEXC(0x4a3426), 1.5f); ink_gear(x + 75, 70, 22, 9, G.frame * 0.01f * (k % 2 ? 1 : -1), col_alpha(HEXC(0x8a6a3a), 0.6f)); }
	ink_haze(HEXC(0x5a3a2a), 0.25f, TOP_W, TOP_H);
	gfx_set_depth(2);
	for (int k = -1; k < 7; k++) { float x = k * 80 - fmodf(cx * 0.5f, 80); ink_limb(x, 20, x + 80, 20, 5, 5, HEXC(0x6a4a30), 1.2f); ink_line(x + 40, 20, x + 40, 50, 1, C_INK); ink_rect(x + 34, 50, 12, 18, C_CREAM, 1.2f); ink_ellipse(x + 40, 46, 2, 4, C_ORANGE, 0.8f); }
}

void level_draw_bg(void) {
	if (g_level.id == 0) bg_woods();
	else if (g_level.id == 1) bg_alley();
	else bg_factory();
	gfx_set_depth(0);
}

static void draw_solid(Solid* s) {
	float x = s->x, y = s->y, w = s->w, h = s->h;
	if (x + w < G.camX - 10 || x > G.camX + TOP_W + 10) return;
	if (s->flags & SF_DEAD && !(s->flags & SF_CRUMBLE)) return;
	if ((s->flags & SF_DEAD)) return;
	if (h > 260 - y) h = 260 - y;
	float shake = (s->flags & SF_CRUMBLE) && s->timer > 0 && s->timer < 40 ? sinf(s->timer * 1.7f) * 1.2f : 0;
	x += shake;
	uint32_t a = (s->flags & SF_SECRET) ? 0 : 0;
	(void)a;
	float alpha = (s->flags & SF_SECRET) ? 1 - s->reveal * 0.75f : 1;
	switch (s->style) {
	case ST_GROUND:
		ink_rect(x, y, w, h, col_alpha(HEXC(0x8a6a3e), alpha), 2);
		ink_rect(x - 2, y - 2, w + 4, 8, col_alpha(HEXC(0x6b8a3a), alpha), 1.5f);
		for (float gx = x + 6; gx < x + w - 4; gx += 22) ink_dot(gx + fmodf(gx, 7), y + 18 + fmodf(gx * 1.3f, 14), 2.5f, col_alpha(HEXC(0x6b4a2c), alpha));
		break;
	case ST_ROOF:
		ink_rect(x, y, w, h, col_alpha(HEXC(0x4a3a3a), alpha), 2);
		ink_rect(x - 3, y - 3, w + 6, 8, col_alpha(HEXC(0x5a5a6a), alpha), 1.5f);
		for (float gx = x + 10; gx < x + w - 10; gx += 40) { ink_rect(gx, y + 20, 14, 18, col_alpha(G.frame / 60 % 7 == (int)gx % 7 ? C_INK : C_MUSTARD, 0.8f * alpha), 1); }
		break;
	case ST_METAL:
		ink_rect(x, y, w, h, col_alpha(HEXC(0x5a5048), alpha), 2);
		ink_rect(x, y, w, 7, col_alpha(HEXC(0x8a7a62), alpha), 1.5f);
		for (float gx = x + 8; gx < x + w - 4; gx += 16) ink_dot(gx, y + 3.5f, 1.2f, C_INK);
		break;
	case ST_PLANK:
		ink_rect(x, y, w, h, col_alpha(HEXC(0x9a6a3a), alpha), 1.5f);
		ink_line(x + 3, y + 4, x + w - 3, y + 4, 0.8f, col_alpha(C_INK, 0.5f));
		break;
	case ST_THORN:
		for (float gx = x; gx < x + w; gx += 8) ink_tri(gx, y + h, gx + 4, y - 2, gx + 8, y + h, HEXC(0x3e5a2a), 1.1f);
		break;
	case ST_TRUNK:
		ink_rect(x, y, w, h, col_alpha(HEXC(0x6b4a2c), alpha), 2);
		ink_line(x + 15, y, x + 12, y + h, 1, col_alpha(C_INK, 0.5f * alpha));
		ink_line(x + 45, y, x + 48, y + h, 1, col_alpha(C_INK, 0.5f * alpha));
		if (s->flags & SF_SOLID) ink_circle(x + w * 0.5f, y - 10, 46, HEXC(0x5e7a3a), 2);
		break;
	case ST_CHIMNEYWALL:
		ink_rect(x, y, w, h, col_alpha(HEXC(0xa24f36), alpha), 2);
		for (float gy = y + 8; gy < y + h; gy += 8) ink_line(x, gy, x + w, gy, 0.8f, col_alpha(C_INK, 0.4f * alpha));
		if (s->flags & SF_SOLID) ink_rect(x - 4, y - 6, w + 8, 8, C_INK, 1);
		break;
	case ST_CRATE:
		ink_rect(x, y, w, h, HEXC(0xb08250), 1.8f);
		ink_line(x, y, x + w, y + h, 1, col_alpha(C_INK, 0.6f)); ink_line(x + w, y, x, y + h, 1, col_alpha(C_INK, 0.6f));
		break;
	case ST_WALL:
	default:
		ink_rect(x, y, w, h, col_alpha(HEXC(0x4a4038), alpha), 2);
		for (float gy = y + 12; gy < y + h; gy += 12) ink_line(x, gy, x + w, gy, 0.8f, col_alpha(C_INK, 0.4f * alpha));
		break;
	}
}

void level_draw_world(void) {
	for (int i = 0; i < g_world.n; i++) if (!(g_world.s[i].flags & SF_SECRET)) draw_solid(&g_world.s[i]);
	/* checkpoint sign */
	float x = g_level.checkX, y = g_level.checkY;
	ink_limb(x, y, x, y - 40, 3, 3, C_BROWN, 1.2f);
	float wave = sinf(G.frame * 0.1f) * 3;
	ink_tri(x, y - 40, x + 20, y - 34 + wave, x, y - 28, g_level.checkHit ? C_RED : C_GREY, 1.2f);
	/* exit: a giant inkwell door */
	x = g_level.exitX; y = g_level.exitY;
	ink_rect(x - 16, y - 50, 32, 50, C_NAVY, 2);
	ink_ellipse(x, y - 52, 18, 6, C_INK, 1.5f);
	ink_text(x, y - 76, 10, g_level.mbDone ? C_MUSTARD : C_GREY, ALIGN_CENTER, "EXIT");
	/* coins */
	for (int i = 0; i < 5; i++) {
		if (g_level.coins[i].taken & 2) continue;
		float cx = g_level.coins[i].x, cy = g_level.coins[i].y + sinf(G.frame * 0.08f + i) * 2;
		float sp = cosf(G.frame * 0.07f + i);
		uint32_t c = (g_level.coins[i].taken & 1) ? col_alpha(C_MUSTARD, 0.45f) : C_MUSTARD;
		ink_ellipse(cx, cy, 7 * fabsf(sp) + 1, 7, c, 1.5f);
		if (fabsf(sp) > 0.4f) ink_text(cx, cy - 4, 8, C_INK, ALIGN_CENTER, "I");
	}
}

void level_draw_fg(void) {
	/* secret walls drawn in front of the player */
	for (int i = 0; i < g_world.n; i++) if (g_world.s[i].flags & SF_SECRET) draw_solid(&g_world.s[i]);
	if (g_level.id == 0) for (int k = 0; k < 4; k++) { float x = fmodf(k * 173 + G.frame * 0.3f, 460) - 30 + G.camX; ink_ellipse(x, 30 + k * 40 + sinf(G.frame * 0.02f + k) * 10, 5, 2.5f, col_alpha(C_OLIVE, 0.6f), 0.8f); }
	if (g_level.id == 1) for (int k = 0; k < 6; k++) { float x = fmodf(k * 97 + G.frame * 1.2f, 420) + G.camX; float yy = fmodf(k * 53 + G.frame * 3.0f, 240); ink_line(x, yy, x - 2, yy + 8, 0.8f, col_alpha(HEXC(0x9fb0d0), 0.5f)); }
	if (g_level.id == 2) for (int k = 0; k < 5; k++) { float x = fmodf(k * 131 - G.frame * 0.4f + 800, 420) + G.camX; ink_dot(x, 230 - fmodf(G.frame * 0.5f + k * 50, 240), 1.5f, col_alpha(C_ORANGE, 0.6f)); }
}
