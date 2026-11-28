/*
 * worldmap.c - Overworld: the Inkwell Isles. Three islands, each unlocked by
 * beating the bosses of the previous one. Walk between nodes with the D-pad or
 * tap a node on the touch-screen mini map (path finding via BFS).
 */
#include "worldmap.h"
#include "game.h"
#include "boss.h"
#include "level.h"
#include "save.h"
#include "audio.h"
#include "ui.h"

enum { N_SHOP, N_LEVEL, N_BOSS };
typedef struct { int type, idx, area; float x, y; const char* name; } Node;
#define NN 9
static const Node s_nodes[NN] = {
	{ N_SHOP, 0, 0, 70, 300, "Quillby's Emporium" },
	{ N_LEVEL, 0, 0, 170, 250, "Inkwell Woods" },
	{ N_BOSS, 0, 0, 110, 165, "Baron Bubbles" },
	{ N_BOSS, 1, 0, 250, 170, "Madame Marionette" },
	{ N_LEVEL, 1, 1, 360, 240, "Gaslight Alley" },
	{ N_BOSS, 2, 1, 420, 140, "Professor Clockwork" },
	{ N_BOSS, 3, 1, 480, 300, "The Rotten King" },
	{ N_LEVEL, 2, 2, 590, 220, "Candlewick Factory" },
	{ N_BOSS, 4, 2, 650, 110, "The Grand Illusionist" },
};
static const int s_edges[][2] = { {0,1},{1,2},{1,3},{2,3},{3,4},{4,5},{4,6},{5,6},{6,7},{5,7},{7,8} };
#define NE ((int)(sizeof(s_edges) / sizeof(s_edges[0])))

static int s_cur, s_target, s_path[NN], s_pathLen, s_pathPos;
static float s_px, s_py, s_camX, s_camY;
static int s_diffSel = -1; /* >=0 while the difficulty card is open */
static int s_walkAnim;

int map_area_unlocked(int a) {
	if (a == 0) return 1;
	if (a == 1) return g_save.bossBeaten[0] && g_save.bossBeaten[1];
	return g_save.bossBeaten[2] && g_save.bossBeaten[3];
}
static int node_open(int i) { return map_area_unlocked(s_nodes[i].area); }
static int connected(int a, int b) { for (int e = 0; e < NE; e++) if ((s_edges[e][0] == a && s_edges[e][1] == b) || (s_edges[e][0] == b && s_edges[e][1] == a)) return 1; return 0; }

void map_init(void) { s_cur = clampi(g_save.mapNode, 0, NN - 1); s_px = s_nodes[s_cur].x; s_py = s_nodes[s_cur].y; s_target = -1; s_camX = s_px - 200; s_camY = s_py - 120; }
void map_enter(void) {
	if (!node_open(s_cur)) s_cur = 1;
	s_px = s_nodes[s_cur].x; s_py = s_nodes[s_cur].y; s_target = -1; s_diffSel = -1; s_pathLen = 0;
	/* announce freshly unlocked islands */
	static int announced = 0;
	int open = map_area_unlocked(1) + map_area_unlocked(2);
	if (open > announced && G.frame > 10) { game_toast(open == 1 ? "A bridge to Gaslight Isle appeared!" : "The Big Top Isle is now open!"); audio_sfx(SFX_BELL, 0.8f); }
	announced = open;
}

static void path_to(int goal) {
	int prev[NN], q[NN], qh = 0, qt = 0;
	for (int i = 0; i < NN; i++) prev[i] = -2;
	prev[s_cur] = -1; q[qt++] = s_cur;
	while (qh < qt) {
		int n = q[qh++];
		if (n == goal) break;
		for (int m = 0; m < NN; m++) if (prev[m] == -2 && connected(n, m) && node_open(m)) { prev[m] = n; q[qt++] = m; }
	}
	if (prev[goal] == -2) return;
	int tmp[NN], k = 0;
	for (int n = goal; n != s_cur && n >= 0; n = prev[n]) tmp[k++] = n;
	s_pathLen = k; s_pathPos = 0;
	for (int i = 0; i < k; i++) s_path[i] = tmp[k - 1 - i];
	s_target = s_pathLen ? s_path[0] : -1;
}

static void enter_node(void) {
	const Node* n = &s_nodes[s_cur];
	audio_sfx(SFX_UI_OK, 0.8f);
	g_save.mapNode = (uint8_t)s_cur;
	if (n->type == N_SHOP) game_change_scene(SC_SHOP);
	else if (n->type == N_LEVEL) game_start_level(n->idx);
	else s_diffSel = clampi(g_save.lastDiff, 0, 2);
}

/* mini map transform on the bottom screen */
static float mmx(float x) { return 10 + x * 0.42f; }
static float mmy(float y) { return 64 + y * 0.36f; }

void map_update(void) {
	if (s_diffSel >= 0) {
		if (g_in.dirPressedX) { s_diffSel = clampi(s_diffSel + g_in.dirPressedX, 0, 2); audio_sfx(SFX_UI_MOVE, 0.4f); }
		int go = menu_ok();
		for (int i = 0; i < 3; i++) if (g_in.touchPressed && g_in.touchX >= 14 + i * 100 && g_in.touchX < 106 + i * 100 && g_in.touchY >= 150 && g_in.touchY < 190) { if (s_diffSel == i) go = 1; s_diffSel = i; }
		if (g_in.touchPressed && g_in.touchY > 200) go = 1;
		if (menu_back()) { s_diffSel = -1; audio_sfx(SFX_UI_BACK, 0.5f); return; }
		if (go) { int d = s_diffSel; s_diffSel = -1; save_write(); game_start_boss(s_nodes[s_cur].idx, (Difficulty)d); }
		return;
	}
	if (act_pressed(ACT_PAUSE) || act_pressed(ACT_OPTIONS)) { ui_options_open(); return; }
	if (raw_pressed(BTN_B) && s_target < 0) { save_write(); game_change_scene(SC_TITLE); return; }
	/* walking */
	if (s_target >= 0) {
		float tx = s_nodes[s_target].x, ty = s_nodes[s_target].y;
		float dx = tx - s_px, dy = ty - s_py, l = sqrtf(dx * dx + dy * dy);
		s_walkAnim++;
		if (l < 2.2f) {
			s_px = tx; s_py = ty; s_cur = s_target;
			if (++s_pathPos < s_pathLen) s_target = s_path[s_pathPos]; else { s_target = -1; s_pathLen = 0; audio_sfx(SFX_UI_MOVE, 0.4f); }
		} else { s_px += dx / l * 2.2f; s_py += dy / l * 2.2f; }
	} else {
		if (g_in.dirPressedX || g_in.dirPressedY) {
			float dx = (float)g_in.dirPressedX, dy = (float)g_in.dirPressedY;
			int best = -1; float bd = 0.3f;
			for (int m = 0; m < NN; m++) {
				if (!connected(s_cur, m) || !node_open(m)) continue;
				float vx = s_nodes[m].x - s_px, vy = s_nodes[m].y - s_py, l = sqrtf(vx * vx + vy * vy);
				float d = (vx * dx + vy * dy) / (l * sqrtf(dx * dx + dy * dy));
				if (d > bd) { bd = d; best = m; }
			}
			if (best >= 0) { s_target = best; s_pathLen = 1; s_path[0] = best; s_pathPos = 0; }
		}
		if (menu_ok()) enter_node();
		/* touch: tap node on mini map / enter button */
		if (g_in.touchPressed) {
			if (g_in.touchY >= 200 && g_in.touchX >= 200) enter_node();
			else for (int i = 0; i < NN; i++) {
				if (dist2f((float)g_in.touchX, (float)g_in.touchY, mmx(s_nodes[i].x), mmy(s_nodes[i].y)) < 13 * 13) {
					if (i == s_cur) enter_node();
					else if (node_open(i)) path_to(i);
					else { game_toast("This island is still locked!"); audio_sfx(SFX_UI_BACK, 0.5f); }
				}
			}
		}
	}
	s_camX = lerpf(s_camX, clampf(s_px - 200, -40, 760 - 400), 0.1f);
	s_camY = lerpf(s_camY, clampf(s_py - 130, -20, 400 - 240), 0.1f);
}

static void draw_island(float x, float y, float rx, float ry, int open, uint32_t c) {
	ink_ellipse(x, y + 8, rx + 6, ry + 6, col_alpha(HEXC(0x9fc0b0), 0.9f), 0);
	ink_ellipse(x, y, rx, ry, open ? c : HEXC(0x8a8a7a), 2.2f);
	if (!open) for (int k = 0; k < 5; k++) ink_circle(x - rx * 0.6f + k * rx * 0.3f, y - ry * 0.2f + sinf(G.frame * 0.02f + k) * 4, ry * 0.35f, col_alpha(C_CREAM, 0.7f), 0);
}

static void draw_node_icon(const Node* n, float x, float y, int open) {
	if (n->type == N_SHOP) {
		ink_rect(x - 14, y - 16, 28, 18, C_CREAM, 1.5f);
		ink_tri(x - 18, y - 16, x, y - 30, x + 18, y - 16, C_RED, 1.5f);
		ink_rect(x - 4, y - 8, 8, 10, C_BROWN, 1);
	} else if (n->type == N_LEVEL) {
		ink_limb(x, y, x, y - 30, 2.5f, 2.5f, C_BROWN, 1);
		ink_tri(x, y - 30, x + 18, y - 25 + sinf(G.frame * 0.1f) * 2, x, y - 20, g_save.levelDone[n->idx] ? C_MUSTARD : C_RED, 1.2f);
	} else {
		ink_circle(x, y - 16, 15, open ? C_CREAM : C_GREY, 1.5f);
		if (open) g_bossDefs[n->idx]->portrait(x, y - 12, 0.42f);
		if (g_save.bossBeaten[n->idx]) { ink_star(x + 12, y - 28, 6, 0, C_MUSTARD, 1); }
	}
}

void map_draw_top(void) {
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0x7fb3b0), HEXC(0x5a8f8c));
	/* waves */
	for (int k = 0; k < 40; k++) {
		float wx = fmodf(k * 67.0f - s_camX * 1.0f + 2000, 800) - 200, wy = fmodf(k * 41.0f - s_camY + 2000, 520) - 140;
		float o = sinf(G.frame * 0.05f + k) * 3;
		ink_hose(wx + o, wy, wx + 6 + o, wy - 4, wx + 12 + o, wy, 1.2f, col_alpha(C_CREAM, 0.6f), 0);
	}
	ink_reset(); ink_translate(-s_camX, -s_camY);
	draw_island(180, 230, 170, 110, 1, HEXC(0xc9b46a));
	draw_island(420, 220, 110, 120, map_area_unlocked(1), HEXC(0xb8a070));
	draw_island(630, 170, 90, 110, map_area_unlocked(2), HEXC(0xc8a48a));
	/* scenery */
	for (int k = 0; k < 6; k++) { float tx = 60 + k * 50, ty = 200 + (k % 3) * 40; ink_rect(tx - 2, ty, 4, 10, C_BROWN, 1); ink_circle(tx, ty - 4, 9, C_GREEN, 1.3f); }
	if (map_area_unlocked(1)) { ink_rect(392, 140, 30, 50, HEXC(0x5a4a5a), 1.5f); ink_rect(440, 130, 24, 60, HEXC(0x4a3a4a), 1.5f); }
	if (map_area_unlocked(2)) { ink_tri(640, 140, 680, 90, 720, 140, C_RED, 1.5f); ink_rect(645, 140, 70, 30, C_CREAM, 1.5f); }
	/* paths */
	for (int e = 0; e < NE; e++) {
		const Node* a = &s_nodes[s_edges[e][0]]; const Node* b = &s_nodes[s_edges[e][1]];
		int open = node_open(s_edges[e][0]) && node_open(s_edges[e][1]);
		for (int k = 0; k <= 12; k++) { float t = k / 12.0f; ink_dot(lerpf(a->x, b->x, t), lerpf(a->y, b->y, t), 1.8f, open ? C_BROWN : col_alpha(C_INK, 0.25f)); }
	}
	for (int i = 0; i < NN; i++) draw_node_icon(&s_nodes[i], s_nodes[i].x, s_nodes[i].y, node_open(i));
	/* Nibs token */
	float bob = s_target >= 0 ? fabsf(sinf(s_walkAnim * 0.3f)) * -4 : 0;
	ink_shadow(s_px, s_py + 2, 8);
	ui_draw_nibs(s_px, s_py + bob, 0.9f, 0);
	ink_reset();
	/* node label */
	const Node* n = &s_nodes[s_cur];
	if (s_target < 0) {
		float w = gfx_text_width(12, n->name) + 24;
		ink_title_card(200 - w / 2, 8, w, 26);
		gfx_text(200, 14, 12, C_INK, ALIGN_CENTER, n->name);
	}
	if (s_diffSel >= 0) {
		gfx_rect(0, 0, TOP_W, TOP_H, col_alpha(C_INK, 0.6f));
		const BossDef* d = g_bossDefs[n->idx];
		ink_title_card(60, 40, 280, 160);
		ink_circle(110, 110, 38, C_PAPER, 2);
		d->portrait(110, 118, 1.1f);
		ink_text(250, 60, 15, C_INK, ALIGN_CENTER, d->name);
		gfx_text(250, 82, 10, C_BROWN, ALIGN_CENTER, d->title);
		gfx_text(250, 104, 9, C_RED, ALIGN_CENTER, d->arena);
		gfx_text(200, 160, 10, C_INK, ALIGN_CENTER, d->quote);
		char buf[48];
		snprintf(buf, sizeof(buf), "Best grade: %s", grade_name(g_save.bossGrade[n->idx]));
		gfx_text(250, 124, 10, C_INK, ALIGN_CENTER, buf);
	}
}

void map_draw_bottom(void) {
	ui_paper_bg();
	char buf[64];
	if (s_diffSel >= 0) {
		ink_text(160, 20, 14, C_INK, ALIGN_CENTER, "Choose your difficulty");
		const char* names[3] = { "EASY", "NORMAL", "EXPERT" };
		const char* info[3] = { "4 HP, slower", "3 HP", "3 HP, faster" };
		for (int i = 0; i < 3; i++) {
			ui_button(14 + i * 100, 150, 92, 40, names[i], s_diffSel == i);
			gfx_text(60 + i * 100, 128, 9, C_BROWN, ALIGN_CENTER, info[i]);
			int beaten = (g_save.bossBeaten[s_nodes[s_cur].idx] >> i) & 1;
			if (beaten) ink_star(96 + i * 100, 150, 6, 0, C_MUSTARD, 1);
		}
		gfx_text(160, 60, 10, C_INK, ALIGN_CENTER, "Easy caps the grade at B+.");
		gfx_text(160, 76, 10, C_INK, ALIGN_CENTER, "S rank is only possible on Expert.");
		gfx_text(160, 210, 10, C_BROWN, ALIGN_CENTER, "A / tap: FIGHT!     B: back");
		return;
	}
	/* mini map */
	ink_rect(8, 54, 304, 140, col_alpha(HEXC(0x7fb3b0), 0.6f), 1.5f);
	for (int e = 0; e < NE; e++) {
		const Node* a = &s_nodes[s_edges[e][0]]; const Node* b = &s_nodes[s_edges[e][1]];
		gfx_line(mmx(a->x), mmy(a->y), mmx(b->x), mmy(b->y), 1.5f, node_open(s_edges[e][0]) && node_open(s_edges[e][1]) ? C_BROWN : col_alpha(C_INK, 0.2f));
	}
	for (int i = 0; i < NN; i++) {
		const Node* n = &s_nodes[i];
		uint32_t c = !node_open(i) ? C_GREY : (n->type == N_BOSS ? (g_save.bossBeaten[n->idx] ? C_MUSTARD : C_RED) : (n->type == N_LEVEL ? (g_save.levelDone[n->idx] ? C_MUSTARD : C_TEAL) : C_CREAM));
		ink_circle(mmx(n->x), mmy(n->y), i == s_cur ? 9 : 7, c, 1.4f);
		if (n->type == N_BOSS && node_open(i)) { snprintf(buf, sizeof(buf), "%s", grade_name(g_save.bossGrade[n->idx])); if (g_save.bossGrade[n->idx] >= 0) gfx_text(mmx(n->x), mmy(n->y) + 9, 8, C_INK, ALIGN_CENTER, buf); }
	}
	ink_circle(mmx(s_px), mmy(s_py), 4, C_NAVY, 1);
	/* header: info about current node */
	const Node* n = &s_nodes[s_cur];
	gfx_text(12, 10, 13, C_INK, ALIGN_LEFT, n->name);
	if (n->type == N_BOSS) snprintf(buf, sizeof(buf), "Boss  -  best grade %s", grade_name(g_save.bossGrade[n->idx]));
	else if (n->type == N_LEVEL) { int c = 0; for (int k = 0; k < 5; k++) c += (g_save.levelCoins[n->idx] >> k) & 1; snprintf(buf, sizeof(buf), "Run & Gun  -  coins %d/5%s", c, g_save.levelDone[n->idx] ? "  (cleared)" : ""); }
	else snprintf(buf, sizeof(buf), "Buy weapons, upgrades and charms");
	gfx_text(12, 30, 10, C_BROWN, ALIGN_LEFT, buf);
	/* footer */
	snprintf(buf, sizeof(buf), "Coins: %d", g_save.coins);
	gfx_text(12, 206, 11, C_INK, ALIGN_LEFT, buf);
	int bosses = 0; for (int i = 0; i < 5; i++) bosses += g_save.bossBeaten[i] != 0;
	snprintf(buf, sizeof(buf), "Bosses %d/5", bosses);
	gfx_text(12, 222, 9, C_BROWN, ALIGN_LEFT, buf);
	ui_button(200, 202, 110, 30, n->type == N_SHOP ? "Enter Shop" : "Enter", 1);
	gfx_text(110, 222, 8, C_BROWN, ALIGN_LEFT, "START: options");
}
