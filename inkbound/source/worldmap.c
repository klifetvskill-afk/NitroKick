/*
 * worldmap.c - Overworld: the Inkwell Isles, freely walkable.
 * Three islands joined by bridges (gated until the island's bosses are
 * beaten). Every level / boss / the shop is a detailed landmark you walk up to;
 * friendly residents give hints, hidden coins lie behind trees, boats and
 * gulls drift by. Objects are depth sorted for a 3/4 top-down cartoon look.
 */
#include "worldmap.h"
#include "game.h"
#include "boss.h"
#include "level.h"
#include "save.h"
#include "audio.h"
#include "ui.h"
#include "particles.h"

#define WORLD_W 960.0f
#define WORLD_H 720.0f

/* ---------------- geography ---------------- */
typedef struct { float x, y, rx, ry; int area; } Land;
static const Land s_land[] = {
	{ 240, 470, 210, 150, 0 }, { 150, 360, 110, 85, 0 }, { 340, 355, 105, 80, 0 },
	{ 660, 430, 140, 150, 1 }, { 620, 290, 95, 75, 1 },
	{ 710, 130, 170, 80, 2 },
};
#define NLAND ((int)(sizeof(s_land) / sizeof(s_land[0])))
/* only the island you are on is loaded and drawn; Captain Quill's ferry
 * moves you between islands once every boss of the current one is beaten */
static int s_area;

/* ---------------- landmarks & residents ---------------- */
enum { L_SHOP, L_LEVEL, L_BOSS, L_HOME, L_NPC, L_COIN, L_FERRY };
typedef struct { int type, idx, area; float x, y, r; const char* name; } Mark;
static const Mark s_marks[] = {
	{ L_HOME, 0, 0, 175, 520, 22, "Nibs' Cottage" },
	{ L_SHOP, 0, 0, 85, 450, 22, "Quillby's Emporium" },
	{ L_LEVEL, 0, 0, 330, 545, 22, "Inkwell Woods" },
	{ L_BOSS, 0, 0, 140, 320, 30, "Baron Bubbles' Bathhouse" },
	{ L_BOSS, 1, 0, 350, 320, 30, "The Velvet Theatre" },
	{ L_LEVEL, 1, 1, 600, 520, 26, "Gaslight Alley" },
	{ L_BOSS, 2, 1, 610, 260, 26, "The Clock Tower" },
	{ L_BOSS, 3, 1, 755, 460, 30, "The Overgrown Garden" },
	{ L_LEVEL, 2, 2, 620, 105, 28, "Candlewick Factory" },
	{ L_BOSS, 4, 2, 790, 110, 34, "The Big Top" },
	{ L_NPC, 0, 0, 245, 420, 10, "Mayor Feather" },
	{ L_NPC, 1, 0, 60, 520, 10, "Old Salt" },
	{ L_NPC, 2, 1, 690, 360, 10, "The Lamplighter" },
	{ L_NPC, 3, 2, 705, 160, 10, "Pip the Clown" },
	{ L_COIN, 0, 0, 40, 330, 8, "" },
	{ L_COIN, 1, 1, 790, 330, 8, "" },
	{ L_COIN, 2, 2, 575, 150, 8, "" },
	/* ferry docks: idx = destination island */
	{ L_FERRY, 1, 0, 418, 505, 14, "Captain Quill's Ferry" },
	{ L_FERRY, 0, 1, 548, 450, 14, "Captain Quill's Ferry" },
	{ L_FERRY, 2, 1, 728, 318, 14, "Captain Quill's Ferry" },
	{ L_FERRY, 1, 2, 812, 178, 14, "Captain Quill's Ferry" },
};
#define NMARK ((int)(sizeof(s_marks) / sizeof(s_marks[0])))

static const char* s_npcLines[4][3] = {
	{ "Mayor Feather: Those two scoundrels took our isle!", "Beat the Baron AND Madame Marionette,", "then Captain Quill at the pier will sail you east!" },
	{ "Old Salt: Ahoy, little drop!", "When something glows PINK, jump at it and press", "jump again mid-air. A parry fills a whole super card!" },
	{ "The Lamplighter: Mind the Professor's time bombs...", "and when time stops, keep moving.", "Lock (R) lets you aim in 8 directions." },
	{ "Pip the Clown: The Grand Illusionist is a cheat!", "Only the real one casts a shadow.", "Hee hee! Good luck, you'll need it!" },
};

/* ---------------- decor (generated once) ---------------- */
typedef struct { float x, y; int kind; float s; } Decor; /* kind 0 tree, 1 bush, 2 rock, 3 flowers, 4 lamp, 5 mushroom */
#define MAX_DECOR 110
static Decor s_decor[MAX_DECOR];
static int s_ndecor;

static float s_px = 175, s_py = 560, s_camX, s_camY;
static int s_facing = 1, s_walk, s_moving;
static int s_near = -1;          /* landmark in reach */
static int s_diffSel = -1;       /* difficulty card */
static int s_talk = -1, s_talkLine;
static int s_inited;
static int s_ferryTo = -1;

int map_area_unlocked(int a) {
	if (a == 0) return 1;
	if (a == 1) return g_save.bossBeaten[0] && g_save.bossBeaten[1];
	return g_save.bossBeaten[2] && g_save.bossBeaten[3];
}

static int land_area(float x, float y, float margin) {
	for (int i = 0; i < NLAND; i++) {
		const Land* l = &s_land[i];
		float dx = (x - l->x) / (l->rx - margin), dy = (y - l->y) / (l->ry - margin);
		if (dx * dx + dy * dy < 1) return l->area;
	}
	return -1;
}

static int walkable(float x, float y) {
	if (land_area(x, y, 14) != s_area) return 0;
	for (int i = 0; i < NMARK; i++) {
		const Mark* m = &s_marks[i];
		if (m->area != s_area || m->type == L_COIN || m->type == L_NPC || m->type == L_FERRY) continue;
		/* buildings: block the footprint above the door */
		if (fabsf(x - m->x) < m->r && y < m->y - 4 && y > m->y - m->r * 1.3f) return 0;
	}
	for (int i = 0; i < s_ndecor; i++) {
		const Decor* d = &s_decor[i];
		if ((d->kind == 0 || d->kind == 2 || d->kind == 4) && dist2f(x, y, d->x, d->y) < (6 * d->s) * (6 * d->s)) return 0;
	}
	return 1;
}

static void gen_decor(void) {
	s_ndecor = 0;
	uint32_t h = 1234;
	for (int tries = 0; tries < 900 && s_ndecor < MAX_DECOR; tries++) {
		h = hash32(h + tries);
		float x = (h & 1023) * WORLD_W / 1024.0f, y = ((h >> 10) & 1023) * WORLD_H / 1024.0f;
		if (land_area(x, y, 22) < 0) continue;
		int bad = 0;
		for (int i = 0; i < NMARK; i++) if (dist2f(x, y, s_marks[i].x, s_marks[i].y + 10) < (s_marks[i].r + 26) * (s_marks[i].r + 26)) bad = 1;
		if (dist2f(x, y, 175, 560) < 30 * 30) bad = 1;
		for (int i = 0; i < s_ndecor; i++) if (dist2f(x, y, s_decor[i].x, s_decor[i].y) < 18 * 18) bad = 1;
		if (bad) continue;
		Decor* d = &s_decor[s_ndecor++];
		d->x = x; d->y = y; d->s = 0.8f + ((h >> 20) & 7) * 0.08f;
		int k = (h >> 24) % 10;
		d->kind = k < 4 ? 0 : (k < 6 ? 1 : (k < 7 ? 2 : (k < 9 ? 3 : 5)));
		if (land_area(x, y, 0) == 1 && k == 9) d->kind = 4;
	}
}

static void spawn_default(void) {
	if (s_area == 0) { s_px = 175; s_py = 560; return; }
	for (int i = 0; i < NMARK; i++) if (s_marks[i].type == L_FERRY && s_marks[i].area == s_area) { s_px = s_marks[i].x - 14; s_py = s_marks[i].y + 6; if (walkable(s_px, s_py)) return; }
	s_px = s_land[s_area == 1 ? 3 : 5].x; s_py = s_land[s_area == 1 ? 3 : 5].y;
}

static void cam_bounds(float* x0, float* y0, float* x1, float* y1) {
	*x0 = 1e9f; *y0 = 1e9f; *x1 = -1e9f; *y1 = -1e9f;
	for (int i = 0; i < NLAND; i++) if (s_land[i].area == s_area) {
		*x0 = fminf(*x0, s_land[i].x - s_land[i].rx - 40); *x1 = fmaxf(*x1, s_land[i].x + s_land[i].rx + 40);
		*y0 = fminf(*y0, s_land[i].y - s_land[i].ry - 70); *y1 = fmaxf(*y1, s_land[i].y + s_land[i].ry + 40);
	}
}
static float cam_x(void) { float a, b, c, d; cam_bounds(&a, &b, &c, &d); return c - a < TOP_W ? (a + c) * 0.5f - TOP_W / 2 : clampf(s_px - 200, a, c - TOP_W); }
static float cam_y(void) { float a, b, c, d; cam_bounds(&a, &b, &c, &d); return d - b < TOP_H ? (b + d) * 0.5f - TOP_H / 2 : clampf(s_py - 130, b, d - TOP_H); }

void map_init(void) {
	if (!s_inited) { gen_decor(); s_inited = 1; }
	s_area = g_save.mapNode <= 2 ? g_save.mapNode : 0;
	if (!map_area_unlocked(s_area)) s_area = 0;
	if (g_save.mapX > 0 && g_save.mapY > 0) { s_px = g_save.mapX; s_py = g_save.mapY; }
	if (!walkable(s_px, s_py)) spawn_default();
	s_camX = cam_x(); s_camY = cam_y();
}

void map_enter(void) {
	map_init();
	part_clear();
	s_diffSel = -1; s_talk = -1;
	static int announced = -1;
	int open = map_area_unlocked(1) + map_area_unlocked(2);
	if (announced >= 0 && open > announced) { game_toast("Captain Quill will ferry you to the next isle!"); audio_sfx(SFX_BELL, 0.8f); }
	announced = open;
}

static void enter_mark(int i) {
	const Mark* m = &s_marks[i];
	g_save.mapX = (uint16_t)s_px; g_save.mapY = (uint16_t)s_py;
	switch (m->type) {
	case L_FERRY:
		s_talk = 4; s_talkLine = 0; s_ferryTo = m->idx; audio_sfx(SFX_BELL, 0.6f);
		break;
	case L_SHOP: audio_sfx(SFX_UI_OK, 0.8f); save_write(); game_change_scene(SC_SHOP); break;
	case L_LEVEL: audio_sfx(SFX_UI_OK, 0.8f); save_write(); game_start_level(m->idx); break;
	case L_BOSS: audio_sfx(SFX_UI_OK, 0.8f); s_diffSel = clampi(g_save.lastDiff, 0, 2); break;
	case L_NPC: s_talk = m->idx; s_talkLine = 0; audio_sfx(SFX_UI_MOVE, 0.6f); g_save.npcTalked |= (uint8_t)(1 << m->idx); break;
	case L_HOME: game_toast("Home sweet inkwell. (Progress saved)"); save_write(); audio_sfx(SFX_BELL, 0.5f); break;
	default: break;
	}
}

void map_update(void) {
	if (ui_equip_active()) { ui_equip_update(); return; }
	if (s_diffSel >= 0) {
		if (g_in.dirPressedX) { s_diffSel = clampi(s_diffSel + g_in.dirPressedX, 0, 2); audio_sfx(SFX_UI_MOVE, 0.4f); }
		int go = menu_ok();
		for (int i = 0; i < 3; i++) if (g_in.touchPressed && g_in.touchX >= 14 + i * 100 && g_in.touchX < 106 + i * 100 && g_in.touchY >= 150 && g_in.touchY < 190) { if (s_diffSel == i) go = 1; s_diffSel = i; }
		if (g_in.touchPressed && g_in.touchY > 200) go = 1;
		if (menu_back()) { s_diffSel = -1; audio_sfx(SFX_UI_BACK, 0.5f); return; }
		if (go && s_near >= 0) { int d = s_diffSel; s_diffSel = -1; save_write(); game_start_boss(s_marks[s_near].idx, (Difficulty)d); }
		return;
	}
	if (s_talk >= 0) {
		if (menu_ok() || menu_back() || g_in.touchPressed) {
			if (++s_talkLine >= 3) {
				s_talk = -1;
				if (s_ferryTo >= 0 && map_area_unlocked(s_ferryTo) && map_area_unlocked(s_area)) {
					/* sail to the other island: only that island gets loaded */
					s_area = s_ferryTo; g_save.mapNode = (uint8_t)s_area;
					spawn_default();
					g_save.mapX = (uint16_t)s_px; g_save.mapY = (uint16_t)s_py;
					s_camX = cam_x(); s_camY = cam_y();
					part_clear(); G.iris = 0; audio_sfx(SFX_WHOOSH, 0.9f); save_write();
				}
				s_ferryTo = -1;
			}
			audio_sfx(SFX_UI_MOVE, 0.4f);
		}
		return;
	}
	if (act_pressed(ACT_PAUSE) || act_pressed(ACT_OPTIONS)) { ui_options_open(); return; }
	if (raw_pressed(BTN_Y) || (g_in.touchPressed && g_in.touchY > 204 && g_in.touchX < 110)) { ui_equip_open(); return; }

	/* 8-way walking with wall sliding */
	float dx = (float)(g_in.right - g_in.left), dy = (float)(g_in.down - g_in.up);
	s_moving = dx != 0 || dy != 0;
	if (s_moving) {
		float l = sqrtf(dx * dx + dy * dy), sp = 1.5f;
		float nx = s_px + dx / l * sp, ny = s_py + dy / l * sp;
		if (walkable(nx, ny)) { s_px = nx; s_py = ny; }
		else if (walkable(nx, s_py)) s_px = nx;
		else if (walkable(s_px, ny)) s_py = ny;
		if (dx) s_facing = dx > 0 ? 1 : -1;
		s_walk++;
		if (s_walk % 16 == 0) part_spawn(PT_DUST, s_px, s_py, -dx * 0.3f, -0.2f, 16, 2, C_SEPIA);
	}
	/* nearest landmark */
	s_near = -1;
	float best = 1e9f;
	for (int i = 0; i < NMARK; i++) {
		const Mark* m = &s_marks[i];
		if (m->type == L_COIN || m->area != s_area) continue;
		float door = m->type == L_NPC ? 0 : 10;
		float d = dist2f(s_px, s_py, m->x, m->y + door);
		float reach = m->r + 14;
		if (d < reach * reach && d < best) { best = d; s_near = i; }
	}
	/* hidden coins */
	for (int i = 0; i < NMARK; i++) {
		const Mark* m = &s_marks[i];
		if (m->type != L_COIN || m->area != s_area || (g_save.mapCoins >> m->idx) & 1) continue;
		if (dist2f(s_px, s_py, m->x, m->y) < 14 * 14) {
			g_save.mapCoins |= (uint8_t)(1 << m->idx);
			g_save.coins++; g_save.totalCoins++;
			audio_sfx(SFX_COIN, 1); part_burst(PT_STAR, m->x, m->y - 8, 8, 2.5f, 3, C_MUSTARD);
			game_toast("Found a hidden coin!");
			save_write();
		}
	}
	if (s_near >= 0 && (menu_ok() || (g_in.touchPressed && g_in.touchY > 204 && g_in.touchX > 210))) enter_mark(s_near);
	if (raw_pressed(BTN_B) && !s_moving) { g_save.mapX = (uint16_t)s_px; g_save.mapY = (uint16_t)s_py; save_write(); game_change_scene(SC_TITLE); return; }
	s_camX = lerpf(s_camX, cam_x(), 0.1f);
	s_camY = lerpf(s_camY, cam_y(), 0.1f);
	part_update();
}

/* ================= drawing ================= */
static void draw_water(void) {
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0x76aeb0), HEXC(0x4f8d90));
	float t = G.frame * 0.03f;
	for (int k = 0; k < 46; k++) {
		float wx = fmodf(k * 113.0f + 4000 - s_camX, 520) - 60, wy = fmodf(k * 71.0f + 4000 - s_camY, 300) - 30;
		float o = sinf(t + k) * 4;
		ink_hose(wx + o, wy, wx + 7 + o, wy - 4, wx + 14 + o, wy, 1.3f, col_alpha(C_CREAM, 0.55f), 0);
		if (k % 3 == 0) ink_hose(wx + 10 + o, wy + 6, wx + 15 + o, wy + 3, wx + 20 + o, wy + 6, 1.0f, col_alpha(C_CREAM, 0.35f), 0);
	}
}

static void draw_land(void) {
	/* shore foam + sand + grass in layers (so overlapping ellipses merge) */
	for (int i = 0; i < NLAND; i++) { const Land* l = &s_land[i]; if (l->area != s_area) continue; float f = sinf(G.frame * 0.05f + i) * 2; ink_ellipse(l->x, l->y + 6, l->rx + 10 + f, l->ry + 10 + f, col_alpha(C_CREAM, 0.7f), 0); }
	for (int i = 0; i < NLAND; i++) { const Land* l = &s_land[i]; if (l->area != s_area) continue; ink_ellipse(l->x, l->y + 4, l->rx + 2, l->ry + 2, HEXC(0xd9c08a), 2.4f); }
	for (int i = 0; i < NLAND; i++) {
		const Land* l = &s_land[i];
		if (l->area != s_area) continue;
		uint32_t g = l->area == 0 ? HEXC(0x93ad5c) : (l->area == 1 ? HEXC(0x8a9a6a) : HEXC(0xa7a65e));
		if (!map_area_unlocked(l->area)) g = col_mix(g, C_GREY, 0.45f);
		ink_ellipse(l->x, l->y - 2, l->rx - 8, l->ry - 10, g, 0);
	}
	/* grass tufts */
	for (int k = 0; k < 140; k++) {
		uint32_t h = hash32(k * 7919u);
		float x = (h & 1023) * WORLD_W / 1024.0f, y = ((h >> 10) & 1023) * WORLD_H / 1024.0f;
		if (x < s_camX - 10 || x > s_camX + TOP_W + 10 || y < s_camY - 10 || y > s_camY + TOP_H + 10) continue;
		if (land_area(x, y, 20) != s_area) continue;
		ink_line(x, y, x - 2, y - 4, 1, col_alpha(HEXC(0x4f6b2e), 0.8f));
		ink_line(x + 2, y, x + 3, y - 5, 1, col_alpha(HEXC(0x4f6b2e), 0.8f));
	}
	/* dirt paths between landmarks of the same island */
	static const int paths[][2] = { {0,1},{0,2},{0,10},{10,3},{10,4},{5,12},{12,6},{12,7},{8,13},{13,9} };
	for (unsigned p = 0; p < sizeof(paths) / sizeof(paths[0]); p++) {
		const Mark* a = &s_marks[paths[p][0]]; const Mark* b = &s_marks[paths[p][1]];
		if (a->area != s_area) continue;
		for (int k = 1; k < 14; k++) { float t = k / 14.0f; ink_ellipse(lerpf(a->x, b->x, t), lerpf(a->y + 12, b->y + 12, t), 6, 3, col_alpha(HEXC(0xb89566), 0.8f), 0); }
	}
}

/* ---- landmark artwork ---- */
static void flag_beaten(float x, float y, int boss) {
	if (!g_save.bossBeaten[boss]) return;
	ink_limb(x, y, x, y - 26, 2, 2, C_BROWN, 1);
	float w = sinf(G.frame * 0.12f) * 2;
	ink_tri(x, y - 26, x + 16, y - 21 + w, x, y - 16, C_MUSTARD, 1.2f);
	ink_star(x + 6, y - 21, 3, 0, C_RED, 0);
}

static void draw_mark(int i) {
	const Mark* m = &s_marks[i];
	float x = m->x, y = m->y, t = (float)G.frame;
	int lock = !map_area_unlocked(m->area);
	switch (m->type) {
	case L_HOME:
		ink_rect(x - 18, y - 22, 36, 22, C_CREAM, 1.8f);
		ink_tri(x - 24, y - 20, x, y - 42, x + 24, y - 20, C_RED, 1.8f);
		ink_rect(x + 8, y - 44, 7, 14, C_BROWN, 1.2f);
		if ((G.frame % 20) == 0) part_spawn(PT_SMOKE, x + 11, y - 46, 0.2f, -0.5f, 50, 3, C_CREAM);
		ink_rect(x - 5, y - 13, 10, 13, C_BROWN, 1.2f);
		ink_rect(x - 15, y - 17, 8, 7, C_TEAL, 1);
		ink_ellipse(x, y - 30, 4, 4, C_MUSTARD, 1);
		break;
	case L_SHOP:
		ink_rect(x - 20, y - 26, 40, 26, HEXC(0xb08250), 1.8f);
		for (int k = 0; k < 5; k++) ink_tri(x - 24 + k * 10, y - 26, x - 19 + k * 10, y - 18, x - 14 + k * 10, y - 26, k % 2 ? C_RED : C_CREAM, 1);
		ink_rect(x - 24, y - 32, 48, 7, C_RED, 1.4f);
		ink_rect(x - 12, y - 44, 24, 11, C_CREAM, 1.2f);
		gfx_text(x - s_camX, y - 43 - s_camY, 8, C_INK, ALIGN_CENTER, "SHOP");
		ink_rect(x - 6, y - 14, 12, 14, C_INK, 1);
		ink_tri(x - 3, y - 18, x, y - 24 + sinf(t * 0.05f) * 1, x + 3, y - 18, C_MUSTARD, 0.8f); /* Quillby peeking */
		break;
	case L_LEVEL:
		if (m->idx == 0) { /* forest gate: two big trees + sign */
			for (int s = -1; s <= 1; s += 2) { ink_rect(x + s * 16 - 4, y - 30, 8, 30, C_BROWN, 1.4f); ink_circle(x + s * 16, y - 38, 15, HEXC(0x5e7a3a), 1.8f); ink_circle(x + s * 10, y - 46, 10, HEXC(0x6b8a42), 1.4f); }
			ink_hose(x - 14, y - 26, x, y - 34, x + 14, y - 26, 3, C_BROWN, 1);
		} else if (m->idx == 1) { /* row houses with lamps */
			for (int k = -1; k <= 1; k++) { float h = 34 + (k + 1) * 6; ink_rect(x + k * 16 - 8, y - h, 16, h, k == 0 ? HEXC(0x5a4a5a) : HEXC(0x4a3a4a), 1.5f); ink_tri(x + k * 16 - 9, y - h, x + k * 16, y - h - 8, x + k * 16 + 9, y - h, C_INK, 1);
				ink_rect(x + k * 16 - 4, y - h + 8, 4, 5, (G.frame / 30 + k) % 3 ? C_MUSTARD : C_INK, 0); ink_rect(x + k * 16 + 1, y - h + 16, 4, 5, C_MUSTARD, 0); }
			ink_limb(x + 30, y, x + 30, y - 32, 2, 2, C_INK, 0); ink_circle(x + 30, y - 34, 4, C_MUSTARD, 1); ink_dot(x + 30, y - 34, 9, col_alpha(C_MUSTARD, 0.2f));
		} else { /* factory with smokestacks */
			ink_rect(x - 26, y - 26, 52, 26, HEXC(0xa24f36), 1.8f);
			for (int k = 0; k < 3; k++) ink_tri(x - 26 + k * 17, y - 26, x - 26 + k * 17, y - 36, x - 9 + k * 17, y - 26, HEXC(0x8a3f2c), 1.4f);
			for (int k = 0; k < 2; k++) { ink_rect(x + 12 + k * 10, y - 54, 6, 28, HEXC(0x5a3a2a), 1.2f); if ((G.frame + k * 9) % 14 == 0) part_spawn(PT_SMOKE, x + 15 + k * 10, y - 56, 0.3f, -0.6f, 60, 4, C_GREY); }
			for (int k = 0; k < 3; k++) ink_rect(x - 20 + k * 12, y - 18, 7, 7, C_MUSTARD, 1);
		}
		if (g_save.levelDone[m->idx]) {
			ink_limb(x - 30, y, x - 30, y - 24, 2, 2, C_BROWN, 1);
			ink_tri(x - 30, y - 24, x - 16, y - 20 + sinf(t * 0.12f) * 2, x - 30, y - 15, C_TEAL, 1.2f);
		}
		break;
	case L_BOSS:
		switch (m->idx) {
		case 0: /* bathhouse: dome, steam, bubbles */
			ink_rect(x - 28, y - 30, 56, 30, HEXC(0xe7d8c0), 1.8f);
			ink_ellipse(x, y - 30, 26, 20, HEXC(0x9fc4bd), 1.8f);
			for (int k = -2; k <= 2; k++) ink_rect(x + k * 11 - 2, y - 26, 4, 26, col_alpha(C_INK, 0.2f), 0);
			ink_rect(x - 7, y - 16, 14, 16, C_TEAL, 1.2f);
			if (G.frame % 12 == 0) part_spawn(PT_BUBBLE, x + frange(-20, 20), y - 50, 0, -0.6f, 60, frange(2, 4), C_WHITE);
			ink_rect(x - 18, y - 60, 36, 10, C_CREAM, 1.2f);
			gfx_text(x - s_camX, y - 59 - s_camY, 7, C_RED, ALIGN_CENTER, "BATHS");
			break;
		case 1: /* theatre: facade, curtains, marquee bulbs */
			ink_rect(x - 30, y - 44, 60, 44, HEXC(0x7a2a35), 1.8f);
			ink_tri(x - 34, y - 44, x, y - 60, x + 34, y - 44, HEXC(0x5a1a25), 1.8f);
			ink_rect(x - 14, y - 26, 28, 26, C_INK, 1.2f);
			ink_rect(x - 14, y - 26, 10, 26, C_RED, 0); ink_rect(x + 4, y - 26, 10, 26, C_RED, 0);
			for (int k = 0; k < 9; k++) ink_dot(x - 26 + k * 6.5f, y - 38, 1.8f, ((G.frame / 8 + k) % 2) ? C_MUSTARD : C_CREAM);
			break;
		case 2: { /* clock tower with real moving hands */
			ink_rect(x - 14, y - 70, 28, 70, HEXC(0x8a6a4a), 1.8f);
			ink_tri(x - 18, y - 70, x, y - 92, x + 18, y - 70, HEXC(0x5a3a2a), 1.8f);
			ink_circle(x, y - 54, 11, C_CREAM, 1.5f);
			float hh = t * 0.002f, mm = t * 0.024f;
			ink_line(x, y - 54, x + sinf(hh) * 6, y - 54 - cosf(hh) * 6, 1.6f, C_INK);
			ink_line(x, y - 54, x + sinf(mm) * 9, y - 54 - cosf(mm) * 9, 1.0f, C_INK);
			ink_rect(x - 6, y - 16, 12, 16, C_BROWN, 1.2f);
			ink_gear(x + 18, y - 30, 7, 8, t * 0.03f, C_MUSTARD);
		} break;
		case 3: /* overgrown garden: hedge arch, giant pumpkin + crown */
			ink_ellipse(x - 22, y - 16, 14, 18, HEXC(0x3e5a2a), 1.6f);
			ink_ellipse(x + 22, y - 16, 14, 18, HEXC(0x3e5a2a), 1.6f);
			ink_hose(x - 22, y - 26, x, y - 54, x + 22, y - 26, 10, HEXC(0x4a6a32), 1.6f);
			ink_ellipse(x, y - 12, 13, 11, C_ORANGE, 1.5f);
			ink_eye(x - 4, y - 14, 2.5f, 3, 0, 0, 0.5f); ink_eye(x + 4, y - 14, 2.5f, 3, 0, 0, 0.5f);
			ink_tri(x - 8, y - 24, x - 4, y - 32, x, y - 24, C_MUSTARD, 1); ink_tri(x, y - 24, x + 4, y - 32, x + 8, y - 24, C_MUSTARD, 1);
			for (int k = 0; k < 2; k++) { float a = t * 0.12f + k * 3; ink_dot(x + cosf(a) * 18, y - 30 + sinf(a * 1.4f) * 6, 1.2f, C_INK); }
			break;
		case 4: /* big top tent with flags */
			ink_tri(x - 40, y - 4, x, y - 58, x + 40, y - 4, C_CREAM, 2);
			for (int k = 0; k < 4; k++) ink_tri(x - 40 + k * 20, y - 4, x, y - 58, x - 30 + k * 20, y - 4, C_RED, 0);
			ink_rect(x - 9, y - 22, 18, 22, C_INK, 1.2f);
			ink_limb(x, y - 58, x, y - 72, 1.5f, 1.5f, C_INK, 0);
			ink_tri(x, y - 72, x + 12, y - 68 + sinf(t * 0.15f) * 2, x, y - 64, C_MUSTARD, 1);
			for (int k = 0; k < 5; k++) ink_dot(x - 36 + k * 18, y - 4, 2, (G.frame / 10 + k) % 2 ? C_MUSTARD : C_RED);
			break;
		}
		flag_beaten(x + m->r - 4, y - 4, m->idx);
		break;
	case L_NPC: {
		float bob = sinf(t * 0.08f + i) * 1.5f;
		ink_shadow(x, y, 6);
		ink_push(); ink_translate(x, y + bob);
		uint32_t body[4] = { C_CREAM, C_NAVY, HEXC(0x5a4a5a), C_PINK };
		ink_ellipse(0, -7, 6, 7, body[m->idx], 1.2f);
		ink_circle(0, -17, 6, HEXC(0xf3d7b5), 1.2f);
		ink_eye(-2, -18, 1.6f, 2, 0, 0, 0.2f); ink_eye(2, -18, 1.6f, 2, 0, 0, 0.2f);
		if (m->idx == 0) { ink_tri(-1, -23, 6, -34, 3, -22, C_WHITE, 1); ink_rect(-6, -25, 12, 3, C_INK, 0.8f); }  /* feather hat */
		if (m->idx == 1) { ink_rect(-6, -25, 12, 4, C_NAVY, 1); ink_hose(3, -14, 7, -13, 6, -10, 1.2f, C_BROWN, 0); }  /* sailor + pipe */
		if (m->idx == 2) { ink_limb(7, 0, 7, -30, 1.4f, 1.4f, C_BROWN, 0); ink_dot(7, -31, 2.5f, C_MUSTARD); }        /* lamp pole */
		if (m->idx == 3) { ink_circle(0, -16, 2, C_RED, 0); ink_tri(-6, -22, 0, -32, 6, -22, C_MUSTARD, 1); }        /* clown */
		ink_pop();
		if (!((g_save.npcTalked >> m->idx) & 1)) { float b2 = sinf(t * 0.2f) * 2; ink_circle(x, y - 40 + b2, 5, C_CREAM, 1.2f); gfx_text(x - s_camX, y - 45 + b2 - s_camY, 8, C_RED, ALIGN_CENTER, "!"); }
	} break;
	case L_FERRY: {
		/* wooden pier, little steam boat and Captain Quill (a stout inkwell sailor) */
		ink_rect(x - 6, y - 4, 40, 10, HEXC(0x9a6a3a), 1.6f);
		for (int k = 0; k < 4; k++) ink_rect(x - 4 + k * 10, y + 4, 3, 8, C_BROWN, 1);
		float bob = sinf(t * 0.06f) * 1.5f;
		float hull[12] = { x + 30, y - 2 + bob, x + 64, y - 2 + bob, x + 60, y + 9 + bob, x + 52, y + 13 + bob, x + 38, y + 13 + bob, x + 31, y + 8 + bob };
		ink_blob(hull, 6, C_RED, 1.6f);
		ink_rect(x + 40, y - 14 + bob, 14, 12, C_CREAM, 1.2f);
		ink_rect(x + 47, y - 26 + bob, 5, 12, C_INK, 1);
		if (G.frame % 16 == 0) part_spawn(PT_SMOKE, x + 49, y - 28 + bob, 0.3f, -0.5f, 40, 3, C_CREAM);
		/* the captain */
		float cb = sinf(t * 0.08f + i) * 1.2f;
		ink_shadow(x + 8, y, 7);
		float body[10] = { x + 2, y - 2 + cb, x + 14, y - 2 + cb, x + 15, y - 14 + cb, x + 8, y - 20 + cb, x + 1, y - 14 + cb };
		ink_blob(body, 5, C_NAVY, 1.2f);
		ink_circle(x + 8, y - 24 + cb, 6.5f, HEXC(0xf2c49c), 1.2f);
		ink_rect(x + 1, y - 33 + cb, 14, 5, C_WHITE, 1);
		ink_rect(x + 4, y - 31 + cb, 8, 2, C_INK, 0);
		ink_eye(x + 6, y - 25 + cb, 1.6f, 2, 0, 0, 0.2f); ink_eye(x + 10, y - 25 + cb, 1.6f, 2, 0, 0, 0.2f);
		{ float bd[10] = { x + 3, y - 22 + cb, x + 13, y - 22 + cb, x + 12, y - 17 + cb, x + 8, y - 15 + cb, x + 4, y - 17 + cb }; ink_blob(bd, 5, C_WHITE, 1.0f); }
		if (!map_area_unlocked(m->idx)) { ink_circle(x + 8, y - 44, 5, C_CREAM, 1.2f); gfx_text(x + 8 - s_camX, y - 49 - s_camY, 8, C_RED, ALIGN_CENTER, "?"); }
	} break;
	case L_COIN:
		if ((g_save.mapCoins >> m->idx) & 1) break;
		{ float sp = cosf(t * 0.08f + i); ink_ellipse(x, y - 6 + sinf(t * 0.1f) * 1.5f, 5 * fabsf(sp) + 1, 5, C_MUSTARD, 1.2f); }
		break;
	}
	if (lock && m->type != L_COIN) { ink_ellipse(x, y - 20, 30, 26, col_alpha(C_GREY, 0.45f), 0); }
}

static void draw_decor(const Decor* d) {
	float x = d->x, y = d->y, s = d->s;
	switch (d->kind) {
	case 0: {
		float sway = sinf(G.frame * 0.03f + x) * 1.2f;
		ink_shadow(x, y, 9 * s);
		ink_rect(x - 2.5f * s, y - 12 * s, 5 * s, 12 * s, C_BROWN, 1.2f);
		ink_circle(x + sway, y - 20 * s, 11 * s, HEXC(0x5e7a3a), 1.6f);
		ink_circle(x - 5 * s + sway, y - 24 * s, 7 * s, HEXC(0x6b8a42), 0);
		ink_dot(x + 3 * s + sway, y - 27 * s, 2 * s, col_alpha(C_CREAM, 0.4f));
	} break;
	case 1: ink_ellipse(x, y - 4 * s, 9 * s, 6 * s, HEXC(0x5e7a3a), 1.4f); ink_dot(x - 3, y - 6 * s, 1.4f, C_RED); break;
	case 2: ink_ellipse(x, y - 3 * s, 7 * s, 5 * s, C_GREY, 1.4f); ink_ellipse(x - 2, y - 5 * s, 3 * s, 2 * s, col_alpha(C_CREAM, 0.4f), 0); break;
	case 3: for (int k = 0; k < 3; k++) { ink_line(x + k * 3 - 3, y, x + k * 3 - 3, y - 5, 0.8f, HEXC(0x4f6b2e)); ink_dot(x + k * 3 - 3, y - 6, 1.6f, k == 1 ? C_PINK : C_MUSTARD); } break;
	case 4: ink_limb(x, y, x, y - 26, 2, 2, C_INK, 0); ink_circle(x, y - 28, 3.5f, C_MUSTARD, 1); break;
	case 5: ink_rect(x - 1.5f, y - 6, 3, 6, C_CREAM, 1); ink_ellipse(x, y - 7, 5, 3.5f, C_RED, 1); break;
	}
}

static void draw_map_player(void) {
	float bob = s_moving ? fabsf(sinf(s_walk * 0.3f)) * -2.5f : 0;
	ink_shadow(s_px, s_py, 7);
	ink_push(); ink_translate(s_px, s_py + bob); ink_scale(0.75f * s_facing, 0.75f);
	float lp = s_moving ? sinf(s_walk * 0.3f) * 5 : 0;
	ink_limb(-2, -9, -2 + lp, -1, 2.2f, 2.2f, C_INK, 0); ink_ellipse(-1 + lp, -1, 3.5f, 2, C_BROWN, 1);
	ink_limb(2, -9, 2 - lp, -1, 2.2f, 2.2f, C_INK, 0); ink_ellipse(3 - lp, -1, 3.5f, 2, C_BROWN, 1);
	ink_ellipse(0, -12, 5, 5.5f, C_NAVY, 1.2f);
	ink_tri(-6, -26, 0, -40, 6, -26, C_NAVY, 1.3f);
	ink_circle(0, -23, 8.5f, C_NAVY, 1.4f);
	ink_shine(-3.5f, -27, 2.2f);
	ink_ellipse(2.5f, -21.5f, 6, 5.5f, C_CREAM, 0.8f);
	ink_eye(1, -23, 1.9f, 2.8f, 1, 0, 0); ink_eye(5.5f, -23, 1.9f, 2.8f, 1, 0, 0);
	ink_tri(0, -15, -4, -18, -4, -12, C_RED, 0.8f); ink_tri(0, -15, 4, -18, 4, -12, C_RED, 0.8f);
	ink_pop();
}

typedef struct { float y; int kind, idx; } DrawItem;

static void draw_world(void) {
	ink_reset(); ink_translate(-s_camX, -s_camY);
	draw_land();
	/* boats and gulls (ambient) */
	for (int k = 0; k < 2; k++) {
		float bx = fmodf(G.frame * 0.25f + k * 500, WORLD_W + 200) - 100, by = k ? 640 : 40;
		ink_push(); ink_translate(bx, by + sinf(G.frame * 0.05f + k) * 2);
		ink_poly((const float[]){ -16, 0, 16, 0, 11, 7, -11, 7 }, 4, C_BROWN, 1.4f);
		ink_limb(0, 0, 0, -22, 1.5f, 1.5f, C_INK, 0);
		ink_tri(1, -21, 14, -4, 1, -4, C_CREAM, 1.2f);
		ink_pop();
	}
	/* depth sorted objects */
	DrawItem items[NMARK + MAX_DECOR + 1];
	int n = 0;
	for (int i = 0; i < NMARK; i++) { if (s_marks[i].area != s_area) continue; items[n].y = s_marks[i].y; items[n].kind = 0; items[n].idx = i; n++; }
	for (int i = 0; i < s_ndecor; i++) {
		if (land_area(s_decor[i].x, s_decor[i].y, 0) != s_area) continue;
		if (s_decor[i].x < s_camX - 30 || s_decor[i].x > s_camX + TOP_W + 30 || s_decor[i].y < s_camY - 10 || s_decor[i].y > s_camY + TOP_H + 50) continue;
		items[n].y = s_decor[i].y; items[n].kind = 1; items[n].idx = i; n++;
	}
	items[n].y = s_py; items[n].kind = 2; items[n].idx = 0; n++;
	for (int i = 1; i < n; i++) { DrawItem v = items[i]; int j = i - 1; while (j >= 0 && items[j].y > v.y) { items[j + 1] = items[j]; j--; } items[j + 1] = v; }
	for (int i = 0; i < n; i++) {
		if (items[i].kind == 0) {
			const Mark* m = &s_marks[items[i].idx];
			if (m->x < s_camX - 60 || m->x > s_camX + TOP_W + 60 || m->y < s_camY - 20 || m->y > s_camY + TOP_H + 100) continue;
			draw_mark(items[i].idx);
		} else if (items[i].kind == 1) draw_decor(&s_decor[items[i].idx]);
		else draw_map_player();
	}
	part_draw(0); part_draw(1);
	/* gulls */
	for (int k = 0; k < 3; k++) {
		float gx = fmodf(G.frame * (0.6f + k * 0.2f) + k * 300, WORLD_W + 100) - 50, gy = 120 + k * 180 + sinf(G.frame * 0.02f + k) * 20;
		float f = sinf(G.frame * 0.3f + k) * 3;
		ink_hose(gx - 6, gy - f, gx - 3, gy - 3, gx, gy, 1.2f, C_INK, 0);
		ink_hose(gx, gy, gx + 3, gy - 3, gx + 6, gy - f, 1.2f, C_INK, 0);
	}
	ink_reset();
}

void map_draw_top(void) {
	if (ui_equip_active()) { draw_water(); draw_world(); ui_equip_draw_top(); return; }
	draw_water();
	draw_world();
	/* cloud shadows drifting over the map */
	for (int k = 0; k < 3; k++) { float cx = fmodf(G.frame * 0.2f + k * 170, 560) - 80, cy = 40 + k * 70; ink_ellipse(cx, cy, 60, 18, col_alpha(C_INK, 0.06f), 0); }
	/* name card of the nearby place */
	if (s_near >= 0 && s_diffSel < 0 && s_talk < 0) {
		const Mark* m = &s_marks[s_near];
		float w = gfx_text_width(12, m->name) + 30;
		ink_title_card(200 - w / 2, 8, w, 34);
		gfx_text(200, 13, 12, C_INK, ALIGN_CENTER, m->name);
		const char* act = m->type == L_NPC || m->type == L_FERRY ? "A: talk" : (m->type == L_HOME ? "A: rest" : "A: enter");
		gfx_text(200, 28, 8, C_RED, ALIGN_CENTER, act);
	}
	if (s_talk == 4) {
		static const char* names[3] = { "Inkwell Meadow", "Gaslight Isle", "Big Top Isle" };
		char l1[64], l2[64], l3[64];
		int ok = s_ferryTo >= 0 && map_area_unlocked(s_ferryTo);
		int need = s_ferryTo > s_area ? s_ferryTo : -1;
		snprintf(l1, sizeof(l1), "Captain Quill: Ahoy! Bound for %s, are ye?", s_ferryTo >= 0 ? names[s_ferryTo] : "?");
		if (ok) { snprintf(l2, sizeof(l2), "Ye've earned yer passage, matey."); snprintf(l3, sizeof(l3), "All aboard! Hold on to yer bow tie!"); }
		else {
			int a0 = need == 1 ? 0 : 2;
			snprintf(l2, sizeof(l2), "No passage 'til every villain here is beaten!");
			snprintf(l3, sizeof(l3), "Bosses beaten on this isle: %d/2", (g_save.bossBeaten[a0] != 0) + (g_save.bossBeaten[a0 + 1] != 0));
		}
		const char* lines[3] = { l1, l2, l3 };
		ink_rect(20, 170, 360, 56, C_CREAM, 2);
		ink_tri(60, 170, 70, 156, 80, 170, C_CREAM, 0);
		gfx_text(32, 180, 10, C_INK, ALIGN_LEFT, lines[s_talkLine]);
		gfx_text(370, 208, 8, C_RED, ALIGN_RIGHT, "A >");
	} else if (s_talk >= 0) {
		ink_rect(20, 170, 360, 56, C_CREAM, 2);
		ink_tri(60, 170, 70, 156, 80, 170, C_CREAM, 0);
		gfx_text(32, 180, 10, C_INK, ALIGN_LEFT, s_npcLines[s_talk][s_talkLine]);
		gfx_text(370, 208, 8, C_RED, ALIGN_RIGHT, "A >");
	}
	if (s_diffSel >= 0 && s_near >= 0) {
		const Mark* m = &s_marks[s_near];
		const BossDef* d = g_bossDefs[m->idx];
		gfx_rect(0, 0, TOP_W, TOP_H, col_alpha(C_INK, 0.6f));
		ink_title_card(60, 40, 280, 160);
		ink_circle(110, 110, 38, C_PAPER, 2);
		d->portrait(110, 118, 1.1f);
		ink_text(250, 60, 15, C_INK, ALIGN_CENTER, d->name);
		gfx_text(250, 82, 10, C_BROWN, ALIGN_CENTER, d->title);
		gfx_text(250, 104, 9, C_RED, ALIGN_CENTER, d->arena);
		gfx_text(200, 160, 10, C_INK, ALIGN_CENTER, d->quote);
		char buf[48];
		snprintf(buf, sizeof(buf), "Best grade: %s", grade_name(g_save.bossGrade[m->idx]));
		gfx_text(250, 124, 10, C_INK, ALIGN_CENTER, buf);
	}
}

void map_draw_bottom(void) {
	if (ui_equip_active()) { ui_equip_draw_bottom(); return; }
	ui_paper_bg();
	char buf[64];
	if (s_diffSel >= 0 && s_near >= 0) {
		ink_text(160, 20, 14, C_INK, ALIGN_CENTER, "Choose your difficulty");
		const char* names[3] = { "SIMPLE", "REGULAR", "EXPERT" };
		const char* info[3] = { "slower, max B+", "the real deal", "faster, S rank" };
		for (int i = 0; i < 3; i++) {
			ui_button(14 + i * 100, 150, 92, 40, names[i], s_diffSel == i);
			gfx_text(60 + i * 100, 128, 9, C_BROWN, ALIGN_CENTER, info[i]);
			if ((g_save.bossBeaten[s_marks[s_near].idx] >> i) & 1) ink_star(96 + i * 100, 150, 6, 0, C_MUSTARD, 1);
		}
		gfx_text(160, 60, 10, C_INK, ALIGN_CENTER, "Every boss has 4 phases.");
		gfx_text(160, 76, 10, C_INK, ALIGN_CENTER, "Simple mode caps the grade at B+.");
		gfx_text(160, 210, 10, C_BROWN, ALIGN_CENTER, "A / tap: FIGHT!     B: back");
		return;
	}
	/* parchment mini map */
	float sx = 300.0f / WORLD_W, sy = 150.0f / WORLD_H, ox = 10, oy = 40;
	ink_rect(ox - 2, oy - 2, 304, 154, col_alpha(HEXC(0x7fb3b0), 0.55f), 1.5f);
	for (int i = 0; i < NLAND; i++) { const Land* l = &s_land[i]; ink_ellipse(ox + l->x * sx, oy + l->y * sy, l->rx * sx, l->ry * sy, l->area == s_area ? HEXC(0xb5b36e) : (map_area_unlocked(l->area) ? HEXC(0x8f8d5a) : C_GREY), l->area == s_area ? 1.4f : 0.6f); }
	for (int i = 0; i < NMARK; i++) {
		const Mark* m = &s_marks[i];
		if (m->type == L_COIN || m->type == L_NPC || m->type == L_FERRY) continue;
		float mx = ox + m->x * sx, my = oy + m->y * sy;
		uint32_t c = m->type == L_BOSS ? (g_save.bossBeaten[m->idx] ? C_MUSTARD : C_RED) : (m->type == L_LEVEL ? (g_save.levelDone[m->idx] ? C_MUSTARD : C_TEAL) : C_CREAM);
		if (!map_area_unlocked(m->area)) c = C_GREY;
		ink_circle(mx, my, 4.5f, c, 1);
	}
	if ((G.frame / 15) % 2) ink_circle(ox + s_px * sx, oy + s_py * sy, 3.5f, C_NAVY, 1);
	/* header */
	const char* areaName = s_area == 0 ? "Inkwell Meadow" : (s_area == 1 ? "Gaslight Isle" : "Big Top Isle");
	gfx_text(12, 10, 13, C_INK, ALIGN_LEFT, areaName);
	int bosses = 0; for (int i = 0; i < 5; i++) bosses += g_save.bossBeaten[i] != 0;
	snprintf(buf, sizeof(buf), "Coins %d   Bosses %d/5", g_save.coins, bosses);
	gfx_text(308, 12, 10, C_BROWN, ALIGN_RIGHT, buf);
	ui_button(8, 204, 96, 28, "Equip (Y)", 0);
	if (s_near >= 0) ui_button(214, 204, 98, 28, (s_marks[s_near].type == L_NPC || s_marks[s_near].type == L_FERRY) ? "Talk" : "Enter", 1);
	gfx_text(160, 196, 8, C_BROWN, ALIGN_CENTER, "START: options   B: title");
}
