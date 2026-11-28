/* ui.c - UI Manager: HUD, menus, shop, results, options (touch + buttons) */
#include "ui.h"
#include "game.h"
#include "player.h"
#include "boss.h"
#include "enemy.h"
#include "level.h"
#include "weapons.h"
#include "audio.h"
#include "save.h"
#include "particles.h"

static int s_sel;
static int s_confirmNew;

/* ---------------- shared widgets ---------------- */
void ui_paper_bg(void) {
	gfx_rect(0, 0, BOT_W, BOT_H, C_PAPER);
	for (int y = 0; y < BOT_H; y += 12) gfx_rect(0, (float)y, BOT_W, 1, col_alpha(C_SEPIA, 0.12f));
	gfx_rect(3, 3, BOT_W - 6, 2, C_INK); gfx_rect(3, BOT_H - 5, BOT_W - 6, 2, C_INK);
	gfx_rect(3, 3, 2, BOT_H - 6, C_INK); gfx_rect(BOT_W - 5, 3, 2, BOT_H - 6, C_INK);
}

int ui_button(float x, float y, float w, float h, const char* label, int sel) {
	int tapped = g_in.touchPressed && g_in.touchX >= x && g_in.touchX < x + w && g_in.touchY >= y && g_in.touchY < y + h;
	int held = g_in.touch && g_in.touchX >= x && g_in.touchX < x + w && g_in.touchY >= y && g_in.touchY < y + h;
	float o = held ? 1.5f : 0;
	gfx_rect(x + 3, y + 3, w, h, col_alpha(C_INK, 0.5f));
	ink_rect(x + o, y + o, w, h, sel ? C_MUSTARD : C_CREAM, 1.6f);
	gfx_text(x + w * 0.5f + o, y + h * 0.5f - 6 + o, 12, C_INK, ALIGN_CENTER, label);
	if (sel) { ink_tri(x - 10, y + h * 0.5f - 5, x - 3, y + h * 0.5f, x - 10, y + h * 0.5f + 5, C_RED, 1); }
	if (tapped) audio_sfx(SFX_UI_OK, 0.6f);
	return tapped;
}

static int menu_nav(int n) {
	if (g_in.dirPressedY) { s_sel = (s_sel + g_in.dirPressedY + n) % n; audio_sfx(SFX_UI_MOVE, 0.4f); }
	return s_sel;
}

/* Nibs drawn for menus (pose 0 idle, 1 victory, 2 sad) */
void ui_draw_nibs(float x, float y, float s, int pose) {
	Player save = P;
	memset(&P.body, 0, sizeof(P.body));
	P.body.x = 0; P.body.y = 0; P.body.h = 26;
	P.state = pose == 1 ? PS_AIR : PS_IDLE;
	P.facing = 1; P.aimX = pose == 1 ? 0 : 1; P.aimY = pose == 1 ? -1 : 0;
	P.invuln = 0; P.anim = (float)G.frame; P.squash = 0;
	ink_push(); ink_translate(x, y); ink_scale(s, s);
	player_draw();
	ink_pop();
	P = save;
}

/* ---------------- grade ---------------- */
static const char* s_grades[] = { "D", "C", "C+", "B-", "B", "B+", "A-", "A", "A+", "S" };
const char* grade_name(int g) { return (g >= 0 && g < 10) ? s_grades[g] : "-"; }

int grade_compute(const FightStats* s, int hpLeft, int hpMax, float parTime, Difficulty d, int* bd) {
	float secs = s->frames / 60.0f;
	int time = secs <= parTime ? 20 : (int)clampf(20 - (secs - parTime) / 6.0f, 0, 20);
	int hp = (int)(20.0f * hpLeft / (hpMax > 0 ? hpMax : 1));
	int hits = clampi(20 - s->hitsTaken * 6, 0, 20);
	int parry = clampi(s->parries * 5, 0, 15);
	int sup = clampi(s->supers * 5, 0, 5);
	int dif = d == DIFF_EASY ? 0 : (d == DIFF_NORMAL ? 15 : 20);
	bd[0] = time; bd[1] = hp; bd[2] = hits; bd[3] = parry; bd[4] = sup; bd[5] = dif;
	int total = time + hp + hits + parry + sup + dif; /* max 100 */
	int g;
	if (total >= 98 && d == DIFF_EXPERT) g = 9;
	else if (total >= 90) g = 8; else if (total >= 82) g = 7; else if (total >= 75) g = 6;
	else if (total >= 68) g = 5; else if (total >= 60) g = 4; else if (total >= 52) g = 3;
	else if (total >= 45) g = 2; else if (total >= 35) g = 1; else g = 0;
	if (d == DIFF_EASY && g > 5) g = 5; /* easy caps at B+ */
	return g;
}

/* ---------------- title ---------------- */
void ui_title_update(void) {
	int hasSave = g_save.started;
	int n = 3;
	menu_nav(n);
	int choose = -1;
	if (menu_ok() || raw_pressed(BTN_START)) choose = s_sel;
	if (G.sceneTimer < 20) choose = -1;
	/* touch handled in draw via ui_button -> replicate hit test here */
	for (int i = 0; i < n; i++) {
		float y = 70 + i * 44;
		if (g_in.touchPressed && g_in.touchX >= 70 && g_in.touchX < 250 && g_in.touchY >= y && g_in.touchY < y + 34) choose = i;
	}
	if (choose == 0) {
		if (!hasSave) { s_confirmNew = 0; choose = 1; }
		else { audio_sfx(SFX_UI_OK, 0.8f); game_change_scene(SC_MAP); return; }
	}
	if (choose == 1) {
		if (hasSave && !s_confirmNew) { s_confirmNew = 1; audio_sfx(SFX_UI_BACK, 0.6f); return; }
		save_defaults(); save_apply_settings();
		g_save.started = 1; save_write();
		s_confirmNew = 0;
		audio_sfx(SFX_UI_OK, 0.8f);
		game_change_scene(SC_MAP);
		game_toast("Welcome to the Inkwell Isles!");
		return;
	}
	if (choose == 2) { audio_sfx(SFX_UI_OK, 0.6f); ui_options_open(); }
	if (g_in.dirPressedY) s_confirmNew = 0;
}

void ui_title_draw_top(void) {
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0xe9d4a0), HEXC(0xb8945a));
	/* sun-burst rays */
	for (int k = 0; k < 16; k++) {
		float a = TAU_F * k / 16 + G.frame * 0.002f;
		gfx_tri(200, 120, 200 + cosf(a) * 400, 120 + sinf(a) * 400, 200 + cosf(a + 0.2f) * 400, 120 + sinf(a + 0.2f) * 400, col_alpha(C_CREAM, 0.25f));
	}
	/* boss silhouettes in the background */
	const float px[5] = { 40, 105, 295, 360, 200 };
	for (int i = 0; i < 5; i++) {
		if (i == 4) continue;
		ink_push(); ink_translate(px[i], 190 + sinf(G.frame * 0.03f + i) * 3);
		g_bossDefs[i]->portrait(0, 0, 0.9f);
		ink_pop();
	}
	gfx_rect(0, 0, TOP_W, TOP_H, col_alpha(HEXC(0xe9d4a0), 0.45f));
	/* logo */
	float bob = sinf(G.frame * 0.05f) * 3;
	ink_push(); ink_translate(200, 62 + bob); ink_rotate(-0.04f);
	ink_ellipse(0, 4, 150, 34, C_INK, 0);
	for (int k = 0; k < 8; k++) { float a = TAU_F * k / 8; ink_circle(cosf(a) * 146, sinf(a) * 30 + 4, 9 + (k % 3) * 3, C_INK, 0); }
	ink_pop();
	ink_text(200, 40 + bob, 40, C_CREAM, ALIGN_CENTER, "INKBOUND");
	ink_text(200, 92 + bob, 10, C_MUSTARD, ALIGN_CENTER, "A RUN & GUN BOSS RUSH IN THE INKWELL ISLES");
	ui_draw_nibs(200, 200, 1.6f, 0);
	if ((G.frame / 30) % 2) ink_text(200, 214, 12, C_INK, ALIGN_CENTER, "PRESS START");
}

void ui_title_draw_bottom(void) {
	ui_paper_bg();
	ink_text(160, 18, 14, C_INK, ALIGN_CENTER, "- MAIN MENU -");
	const char* labels[3] = { g_save.started ? "Continue" : "Start", s_confirmNew ? "Overwrite save? (A)" : "New Game", "Options" };
	for (int i = 0; i < 3; i++) ui_button(70, 70 + i * 44, 180, 34, labels[i], s_sel == i);
	char buf[64];
	snprintf(buf, sizeof(buf), "Bosses beaten: %d/5   Coins: %d", (g_save.bossBeaten[0] != 0) + (g_save.bossBeaten[1] != 0) + (g_save.bossBeaten[2] != 0) + (g_save.bossBeaten[3] != 0) + (g_save.bossBeaten[4] != 0), g_save.coins);
	gfx_text(160, 210, 10, C_BROWN, ALIGN_CENTER, buf);
}

/* ---------------- HUD (bottom screen during play) ---------------- */
int ui_hud_pause_tapped(void) {
	return g_in.touchPressed && g_in.touchX > 270 && g_in.touchY < 40;
}

static void draw_card(float x, float y, float fill, int idx) {
	float w = 20, h = 28;
	if (fill >= 1) {
		float flip = sinf(G.frame * 0.1f + idx);
		ink_rect(x, y, w, h, C_CREAM, 1.5f);
		ink_star(x + w / 2, y + h / 2, 7, flip * 0.3f, C_RED, 1);
	} else {
		ink_rect(x, y, w, h, col_alpha(C_SEPIA, 0.6f), 1.5f);
		if (fill > 0) gfx_rect(x + 2, y + h - 2 - (h - 4) * fill, w - 4, (h - 4) * fill, C_MUSTARD);
	}
}

void ui_hud_draw_bottom(void) {
	ui_paper_bg();
	char buf[64];
	/* pause button */
	ink_rect(276, 8, 36, 28, C_CREAM, 1.5f);
	gfx_rect(287, 14, 5, 16, C_INK); gfx_rect(297, 14, 5, 16, C_INK);
	/* opponent */
	if (G.scene == SC_BOSS) {
		const BossDef* d = g_bossDefs[G.bossId];
		ink_circle(34, 34, 24, C_CREAM, 1.5f);
		d->portrait(34, 40, 0.75f);
		gfx_text(66, 10, 13, C_INK, ALIGN_LEFT, d->name);
		float k = B.hp / B.maxHp;
		ink_rect(66, 28, 200, 14, col_alpha(C_INK, 0.3f), 1.2f);
		gfx_rect(68, 30, 196 * k, 10, k > 0.33f ? C_RED : C_ORANGE);
		for (int k = 1; k < 4; k++) gfx_rect(68 + 196 * k * 0.25f, 28, 2, 14, C_INK);
		snprintf(buf, sizeof(buf), "Phase %d/4", B.phase);
		gfx_text(66, 46, 10, C_BROWN, ALIGN_LEFT, buf);
	} else {
		gfx_text(12, 10, 13, C_INK, ALIGN_LEFT, g_levelNames[G.levelId]);
		if (g_level.mbActive && g_level.mbIdx >= 0) {
			Enemy* e = &g_en[g_level.mbIdx];
			gfx_text(12, 30, 10, C_RED, ALIGN_LEFT, enemy_name(e->type));
			ink_rect(100, 30, 160, 12, col_alpha(C_INK, 0.3f), 1.2f);
			gfx_rect(102, 32, 156 * clampf(e->hp / e->maxHp, 0, 1), 8, C_RED);
		} else {
			/* level progress bar */
			ink_rect(12, 32, 250, 8, col_alpha(C_INK, 0.2f), 1);
			gfx_rect(13, 33, 248 * level_progress(), 6, C_TEAL);
			ink_circle(12 + 250 * level_progress(), 36, 5, C_NAVY, 1.2f);
			if (g_level.checkX > 0) gfx_rect(12 + 250 * clampf(g_level.checkX / g_level.exitX, 0, 1), 28, 2, 16, C_RED);
		}
		/* coins */
		for (int i = 0; i < 5; i++) {
			int got = (g_level.coins[i].taken & 2) || (g_level.coins[i].taken & 1);
			ink_circle(160 + i * 16, 54, 6, got ? C_MUSTARD : col_alpha(C_SEPIA, 0.4f), 1.2f);
		}
	}
	gfx_line(10, 68, 310, 68, 1.5f, C_INK);
	/* hearts */
	gfx_text(12, 76, 10, C_BROWN, ALIGN_LEFT, "HP");
	for (int i = 0; i < P.maxHp; i++) {
		float x = 40 + i * 26, y = 86;
		uint32_t c = i < P.hp ? C_RED : col_alpha(C_SEPIA, 0.4f);
		ink_circle(x - 5, y, 6.5f, c, 1.3f); ink_circle(x + 5, y, 6.5f, c, 1.3f);
		ink_tri(x - 11.5f, y + 1, x + 11.5f, y + 1, x, y + 14, c, 1.3f);
	}
	if (P.hp == 1 && (G.frame / 20) % 2) gfx_text(40 + P.maxHp * 26, 80, 11, C_RED, ALIGN_LEFT, "LAST HEART!");
	/* energy cards */
	gfx_text(12, 112, 10, C_BROWN, ALIGN_LEFT, "SUPER");
	for (int i = 0; i < 5; i++) draw_card(60 + i * 26, 110, clampf((P.energy - i * ENERGY_CARD) / ENERGY_CARD, 0, 1), i);
	{ char hb[40]; snprintf(hb, sizeof(hb), "%s: %s", input_button_name(g_bind[ACT_EX]), P.energy >= ENERGY_MAX ? g_superNames[g_save.super] : "EX shot");
	  gfx_text(200, 116, 9, P.energy >= ENERGY_MAX && (G.frame / 8) % 2 ? C_RED : C_BROWN, ALIGN_LEFT, P.energy >= ENERGY_CARD ? hb : "hit & parry to fill"); }
	/* weapon */
	gfx_line(10, 146, 310, 146, 1.5f, C_INK);
	ink_rect(12, 152, 46, 40, C_CREAM, 1.5f);
	weapon_draw_icon(P.weapon, 35, 172, 1.4f);
	snprintf(buf, sizeof(buf), "%s  Lv%d", g_weaponDefs[P.weapon].name, g_save.weaponLevel[P.weapon]);
	gfx_text(66, 152, 12, C_INK, ALIGN_LEFT, buf);
	gfx_text(66, 170, 9, C_BROWN, ALIGN_LEFT, g_weaponDefs[P.weapon].desc);
	if (g_save.equip[1] >= 0) {
		int other = P.weapon == g_save.equip[0] ? g_save.equip[1] : g_save.equip[0];
		snprintf(buf, sizeof(buf), "%s: swap to %s", input_button_name(g_bind[ACT_SWITCH]), g_weaponDefs[other].name);
		gfx_text(66, 182, 9, P.swapFlash ? C_RED : C_TEAL, ALIGN_LEFT, buf);
	}
	if (g_save.charm >= 0) { snprintf(buf, sizeof(buf), "Charm: %s", g_charmNames[g_save.charm]); gfx_text(308, 152, 8, C_BROWN, ALIGN_RIGHT, buf); }
	/* stats */
	gfx_line(10, 198, 310, 198, 1.5f, C_INK);
	int secs = G.stats.frames / 60;
	snprintf(buf, sizeof(buf), "Time %d:%02d   Parries %d   Hits %d", secs / 60, secs % 60, G.stats.parries, G.stats.hitsTaken);
	gfx_text(12, 206, 10, C_INK, ALIGN_LEFT, buf);
	snprintf(buf, sizeof(buf), "%s", G.diff == DIFF_EASY ? "EASY" : (G.diff == DIFF_NORMAL ? "NORMAL" : "EXPERT"));
	gfx_text(308, 206, 10, G.diff == DIFF_EXPERT ? C_RED : C_TEAL, ALIGN_RIGHT, buf);
	snprintf(buf, sizeof(buf), "Parry: %s again in mid-air on PINK   Lock: %s   Dash: %s", input_button_name(g_bind[ACT_JUMP]), input_button_name(g_bind[ACT_LOCK]), input_button_name(g_bind[ACT_DASH]));
	gfx_text(12, 222, 8, C_BROWN, ALIGN_LEFT, buf);
}

/* ---------------- pause ---------------- */
void ui_pause_open(void) { G.paused = 1; G.pauseSel = 0; audio_sfx(SFX_UI_OK, 0.5f); }

static const char* pause_items(int i) {
	static const char* it[5] = { "Resume", "Retry", "Retry from Checkpoint", "Options", "Exit to Map" };
	return it[i];
}
static int pause_count(void) { return 5; }
static int pause_enabled(int i) { return i != 2 || (G.scene == SC_LEVEL && g_level.checkHit); }

void ui_pause_update(void) {
	int n = pause_count();
	if (g_in.dirPressedY) {
		do { G.pauseSel = (G.pauseSel + g_in.dirPressedY + n) % n; } while (!pause_enabled(G.pauseSel));
		audio_sfx(SFX_UI_MOVE, 0.4f);
	}
	int choose = -1;
	if (menu_ok()) choose = G.pauseSel;
	if (menu_back() || act_pressed(ACT_PAUSE)) choose = 0;
	for (int i = 0; i < n; i++) {
		float y = 30 + i * 38;
		if (g_in.touchPressed && g_in.touchX >= 60 && g_in.touchX < 260 && g_in.touchY >= y && g_in.touchY < y + 30 && pause_enabled(i)) choose = i;
	}
	switch (choose) {
	case 0: G.paused = 0; audio_sfx(SFX_UI_BACK, 0.5f); break;
	case 1: game_retry(0); break;
	case 2: game_retry(1); break;
	case 3: ui_options_open(); break;
	case 4: save_write(); game_change_scene(SC_MAP); break;
	default: break;
	}
}

void ui_pause_draw_top(void) {
	gfx_rect(0, 0, TOP_W, TOP_H, col_alpha(C_INK, 0.55f));
	ink_title_card(130, 90, 140, 50);
	ink_text(200, 104, 20, C_INK, ALIGN_CENTER, "PAUSED");
}

void ui_pause_draw_bottom(void) {
	ui_paper_bg();
	for (int i = 0; i < pause_count(); i++) {
		if (!pause_enabled(i)) { ink_rect(60, 30 + i * 38, 200, 30, col_alpha(C_SEPIA, 0.3f), 1); gfx_text(160, 39 + i * 38, 11, col_alpha(C_INK, 0.4f), ALIGN_CENTER, pause_items(i)); continue; }
		ui_button(60, 30 + i * 38, 200, 30, pause_items(i), G.pauseSel == i);
	}
}

/* ---------------- options & control remapping ---------------- */
static int s_optOpen, s_optSel, s_optPage, s_waitBind;

void ui_options_open(void) { s_optOpen = 1; s_optSel = 0; s_optPage = 0; s_waitBind = -1; }
int ui_options_active(void) { return s_optOpen; }

#define OPT_N 8
static void opt_change(int i, int d) {
	switch (i) {
	case 0: g_save.musicVol = (uint8_t)clampi(g_save.musicVol + d, 0, 10); break;
	case 1: g_save.sfxVol = (uint8_t)clampi(g_save.sfxVol + d, 0, 10); audio_set_volume(g_save.musicVol / 10.0f, g_save.sfxVol / 10.0f); audio_sfx(SFX_SHOT, 0.6f); break;
	case 2: g_save.stereo3d ^= 1; break;
	case 3: g_save.grain ^= 1; break;
	case 4: g_save.showFps ^= 1; break;
	case 5: g_save.stereo3d ^= 2; break;
	default: break;
	}
	audio_set_volume(g_save.musicVol / 10.0f, g_save.sfxVol / 10.0f);
}

void ui_options_update(void) {
	if (s_optPage == 0) {
		if (g_in.dirPressedY) { s_optSel = (s_optSel + g_in.dirPressedY + OPT_N) % OPT_N; audio_sfx(SFX_UI_MOVE, 0.4f); }
		if (g_in.dirPressedX) { opt_change(s_optSel, g_in.dirPressedX); audio_sfx(SFX_UI_MOVE, 0.4f); }
		int choose = menu_ok() ? s_optSel : -1;
		for (int i = 0; i < OPT_N; i++) {
			float y = 18 + i * 26;
			if (g_in.touchPressed && g_in.touchY >= y && g_in.touchY < y + 22) {
				s_optSel = i;
				if (i <= 1) opt_change(i, g_in.touchX > 160 ? 1 : -1); else choose = i;
			}
		}
		if (choose >= 2 && choose <= 5) opt_change(choose, 1);
		if (choose == 6) { s_optPage = 1; s_optSel = 0; audio_sfx(SFX_UI_OK, 0.5f); }
		if (choose == 7 || menu_back()) { s_optOpen = 0; save_write(); audio_sfx(SFX_UI_BACK, 0.5f); }
	} else {
		if (s_waitBind >= 0) {
			uint32_t newly = g_in.raw & ~g_in.rawPrev;
			for (int b = 0; b < BTN_REMAPPABLE_COUNT; b++) {
				uint32_t bt = input_button_by_index(b);
				if (!(newly & bt)) continue;
				/* swap with the action that used this button before */
				for (int a = 0; a < ACT_COUNT; a++) { if (g_bind[a] == bt) g_bind[a] = g_bind[s_waitBind]; if (g_bind2[a] == bt) g_bind2[a] = 0; }
				g_bind[s_waitBind] = bt;
				s_waitBind = -1;
				audio_sfx(SFX_UI_OK, 0.6f);
				g_in.held = g_in.pressed = 0;
				g_in.rawPrev = g_in.raw; /* swallow this press */
				return;
			}
			return;
		}
		int n = ACT_COUNT + 2;
		if (g_in.dirPressedY) { s_optSel = (s_optSel + g_in.dirPressedY + n) % n; audio_sfx(SFX_UI_MOVE, 0.4f); }
		int choose = menu_ok() ? s_optSel : -1;
		for (int i = 0; i < n; i++) { float y = 22 + i * 21; if (g_in.touchPressed && g_in.touchY >= y && g_in.touchY < y + 19) { s_optSel = i; choose = i; } }
		if (choose >= 0 && choose < ACT_COUNT) { s_waitBind = choose; audio_sfx(SFX_UI_OK, 0.5f); }
		if (choose == ACT_COUNT) { input_default_bindings(); audio_sfx(SFX_UI_OK, 0.5f); }
		if (choose == ACT_COUNT + 1 || (menu_back() && choose < 0)) { s_optPage = 0; s_optSel = 5; memcpy(g_save.bind, g_bind, sizeof(g_bind)); }
	}
}

void ui_options_draw_top(void) {
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0x6b4a2c), HEXC(0x3a2618));
	ink_title_card(100, 30, 200, 50);
	ink_text(200, 44, 20, C_INK, ALIGN_CENTER, s_optPage ? "CONTROLS" : "OPTIONS");
	if (s_optPage == 1) {
		ink_text(200, 110, 11, C_CREAM, ALIGN_CENTER, s_waitBind >= 0 ? "Press the new button..." : "Select an action and press A to rebind.");
		ink_text(200, 130, 10, C_SEPIA, ALIGN_CENTER, "D-Pad / Circle Pad always moves. A/B confirm/back in menus.");
	} else {
		ink_text(200, 110, 11, C_CREAM, ALIGN_CENTER, "Left/Right to change, A to toggle, B to go back.");
		ink_text(200, 130, 10, C_SEPIA, ALIGN_CENTER, "The 3D effect only shows on systems with a 3D screen.");
	}
	ui_draw_nibs(200, 210, 1.2f, 0);
}

void ui_options_draw_bottom(void) {
	ui_paper_bg();
	char buf[64];
	if (s_optPage == 0) {
		const char* names[OPT_N] = { "Music", "Sound FX", "3D Effect", "Film Grain", "Show FPS", "Smooth Edges (slower)", "Controls...", "Back" };
		for (int i = 0; i < OPT_N; i++) {
			float y = 18 + i * 26;
			if (i == s_optSel) gfx_rect(14, y - 2, 292, 22, col_alpha(C_MUSTARD, 0.6f));
			gfx_text(24, y + 3, 12, C_INK, ALIGN_LEFT, names[i]);
			buf[0] = 0;
			if (i == 0 || i == 1) {
				int v = i == 0 ? g_save.musicVol : g_save.sfxVol;
				for (int k = 0; k < 10; k++) gfx_rect(170 + k * 13, y + 4, 10, 12, k < v ? C_RED : col_alpha(C_SEPIA, 0.4f));
			} else if (i == 2) snprintf(buf, sizeof(buf), "%s", (g_save.stereo3d & 1) ? "ON" : "OFF");
			else if (i == 5) snprintf(buf, sizeof(buf), "%s", (g_save.stereo3d & 2) ? "ON" : "OFF");
			else if (i == 3) snprintf(buf, sizeof(buf), "%s", g_save.grain ? "ON" : "OFF");
			else if (i == 4) snprintf(buf, sizeof(buf), "%s", g_save.showFps ? "ON" : "OFF");
			if (buf[0]) gfx_text(296, y + 3, 12, C_INK, ALIGN_RIGHT, buf);
		}
	} else {
		for (int i = 0; i < ACT_COUNT + 2; i++) {
			float y = 22 + i * 21;
			if (i == s_optSel) gfx_rect(14, y - 2, 292, 19, col_alpha(C_MUSTARD, 0.6f));
			if (i < ACT_COUNT) {
				gfx_text(24, y, 11, C_INK, ALIGN_LEFT, input_action_name((Action)i));
				gfx_text(296, y, 11, (s_waitBind == i && (G.frame / 10) % 2) ? C_RED : C_INK, ALIGN_RIGHT, s_waitBind == i ? "..." : input_button_name(g_bind[i]));
			} else gfx_text(160, y, 11, C_INK, ALIGN_CENTER, i == ACT_COUNT ? "Reset to defaults" : "Back");
		}
	}
}

/* ---------------- shop ---------------- */
typedef struct { const char* name; const char* desc; int cost; int kind; int arg; } ShopItem;
static int shop_items(ShopItem* out) {
	int n = 0;
	for (int w = 1; w < 4; w++) if (!g_save.weaponOwned[w]) { out[n].name = g_weaponDefs[w].name; out[n].desc = g_weaponDefs[w].desc; out[n].cost = g_weaponDefs[w].cost; out[n].kind = 0; out[n].arg = w; n++; }
	for (int w = 0; w < 4; w++) if (g_save.weaponOwned[w] && g_save.weaponLevel[w] < 3) {
		static char nm[4][32];
		snprintf(nm[w], sizeof(nm[w]), "%s Lv%d", g_weaponDefs[w].name, g_save.weaponLevel[w] + 1);
		out[n].name = nm[w]; out[n].desc = "+15% damage for this weapon."; out[n].cost = g_save.weaponLevel[w] + 1; out[n].kind = 1; out[n].arg = w; n++;
	}
	static const int charmCost[NUM_CHARMS] = { 3, 4, 0, 4, 3, 2 };
	for (int c = 0; c < NUM_CHARMS; c++) if (charmCost[c] > 0 && !(g_save.charmsOwned & (1 << c))) {
		out[n].name = g_charmNames[c]; out[n].desc = g_charmDesc[c]; out[n].cost = charmCost[c]; out[n].kind = 2; out[n].arg = c; n++;
	}
	out[n].name = "Leave Shop"; out[n].desc = "Back to the map."; out[n].cost = 0; out[n].kind = 3; out[n].arg = 0; n++;
	return n;
}

static int s_shopMsg;
void ui_shop_update(void) {
	ShopItem it[16];
	int n = shop_items(it);
	if (s_sel >= n) s_sel = n - 1;
	menu_nav(n);
	int choose = menu_ok() ? s_sel : -1;
	for (int i = 0; i < n; i++) { float y = 30 + i * 22; if (g_in.touchPressed && g_in.touchY >= y && g_in.touchY < y + 20 && g_in.touchX < 310) { if (s_sel == i) choose = i; s_sel = i; } }
	if (menu_back()) choose = n - 1;
	if (s_shopMsg > 0) s_shopMsg--;
	if (choose < 0) return;
	ShopItem* s = &it[choose];
	if (s->kind == 3) { save_write(); s_sel = 0; game_change_scene(SC_MAP); return; }
	if (g_save.coins < s->cost) { audio_sfx(SFX_UI_BACK, 0.7f); s_shopMsg = -60; return; }
	g_save.coins -= (uint16_t)s->cost;
	if (s->kind == 0) { g_save.weaponOwned[s->arg] = 1; if (g_save.equip[1] < 0) g_save.equip[1] = (int8_t)s->arg; }
	else if (s->kind == 1) g_save.weaponLevel[s->arg]++;
	else { g_save.charmsOwned |= (uint8_t)(1 << s->arg); if (g_save.charm < 0) g_save.charm = (int8_t)s->arg; }
	audio_sfx(SFX_COIN, 0.9f);
	s_shopMsg = 60;
	save_write();
}

void ui_shop_draw_top(void) {
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0x7a4b2c), HEXC(0x4a2c18));
	for (int k = 0; k < 5; k++) ink_rect(20 + k * 76, 30, 60, 90, HEXC(0x5a3a22), 1.5f);
	for (int k = 0; k < 10; k++) ink_circle(30 + k * 38, 120, 6, k % 2 ? C_NAVY : C_TEAL, 1.2f);
	ink_rect(0, 160, TOP_W, 80, HEXC(0x9a6a3a), 2);
	/* shopkeeper: Mister Quillby, a fountain pen gentleman */
	float bob = sinf(G.frame * 0.06f) * 2;
	ink_push(); ink_translate(280, 150 + bob);
	ink_rect(-14, -70, 28, 70, C_NAVY, 2);
	ink_rect(-14, -40, 28, 8, C_MUSTARD, 1.2f);
	ink_tri(-14, -70, 0, -98, 14, -70, C_MUSTARD, 1.8f);
	ink_line(0, -92, 0, -74, 1.2f, C_INK);
	ink_ellipse(0, -55, 10, 9, C_CREAM, 1.2f);
	ink_eye(-4, -57, 3, 3.5f, -1, 0, 0.2f); ink_eye(4, -57, 3, 3.5f, -1, 0, 0.2f);
	ink_ring(-4, -57, 4, 1, C_MUSTARD); ink_ring(4, -57, 4, 1, C_MUSTARD);
	ink_hose(-3, -50, 0, -48, 3, -50, 1, C_INK, 0);
	ink_hose(-14, -30, -30, -26, -34, -12, 4, C_NAVY, 1.2f);
	ink_glove(-34, -10, 6, 2);
	ink_pop();
	ui_draw_nibs(110, 160, 1.4f, 0);
	ink_title_card(120, 10, 160, 30);
	ink_text(200, 18, 13, C_INK, ALIGN_CENTER, "QUILLBY'S EMPORIUM");
	const char* say = s_shopMsg > 0 ? "\"A splendid purchase!\"" : (s_shopMsg < 0 ? "\"No coins, no goods, my friend.\"" : "\"Finest instruments of ink, at fair prices!\"");
	ink_text(200, 214, 10, C_CREAM, ALIGN_CENTER, say);
}

void ui_shop_draw_bottom(void) {
	ui_paper_bg();
	ShopItem it[16];
	int n = shop_items(it);
	char buf[48];
	snprintf(buf, sizeof(buf), "Coins: %d", g_save.coins);
	gfx_text(306, 10, 12, C_BROWN, ALIGN_RIGHT, buf);
	gfx_text(14, 10, 12, C_INK, ALIGN_LEFT, "SHOP");
	for (int i = 0; i < n; i++) {
		float y = 30 + i * 22;
		if (i == s_sel) gfx_rect(10, y - 2, 300, 20, col_alpha(C_MUSTARD, 0.6f));
		gfx_text(18, y, 11, (it[i].kind == 3 || g_save.coins >= it[i].cost) ? C_INK : col_alpha(C_INK, 0.45f), ALIGN_LEFT, it[i].name);
		if (it[i].kind != 3) { snprintf(buf, sizeof(buf), "%d c", it[i].cost); gfx_text(300, y, 11, C_BROWN, ALIGN_RIGHT, buf); }
	}
	if (s_sel < n) {
		gfx_line(10, 196, 310, 196, 1.2f, C_INK);
		gfx_text(160, 204, 10, C_INK, ALIGN_CENTER, it[s_sel].desc);
		if (it[s_sel].kind == 0) weapon_draw_icon(it[s_sel].arg, 290, 220, 1);
	}
	gfx_text(14, 224, 9, C_BROWN, ALIGN_LEFT, "A/tap twice: buy   B: leave");
}

/* ---------------- results ---------------- */
void ui_results_update(void) {
	if (G.sceneTimer > 60 && (menu_ok() || g_in.touchPressed || raw_pressed(BTN_START))) {
		audio_sfx(SFX_UI_OK, 0.7f);
		if (G.bossId == 4 && G.firstClear) game_change_scene(SC_CREDITS);
		else game_change_scene(SC_MAP);
	}
	if (G.sceneTimer == 150) audio_sfx(SFX_BELL, 0.9f);
}

void ui_results_draw_top(void) {
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0xe8cf98), HEXC(0xb8945a));
	for (int k = 0; k < 16; k++) { float a = TAU_F * k / 16 + G.frame * 0.004f; gfx_tri(120, 150, 120 + cosf(a) * 400, 150 + sinf(a) * 400, 120 + cosf(a + 0.2f) * 400, 150 + sinf(a + 0.2f) * 400, col_alpha(C_CREAM, 0.3f)); }
	ui_draw_nibs(120, 200, 2.2f, 1);
	ink_title_card(220, 20, 160, 36);
	ink_text(300, 30, 16, C_INK, ALIGN_CENTER, G.resultIsLevel ? "STAGE CLEAR" : "THE RESULTS");
	if (G.sceneTimer > 150) {
		float s = G.sceneTimer < 165 ? 2.5f - (G.sceneTimer - 150) / 15.0f * 1.5f : 1.0f;
		ink_push(); ink_translate(300, 140); ink_scale(s, s); ink_rotate(-0.15f);
		ink_circle(0, 0, 40, C_RED, 3);
		ink_circle(0, 0, 33, col_alpha(C_CREAM, 0.15f), 0);
		ink_pop();
		ink_text(300, 140 - 22 * s, 44 * s, C_CREAM, ALIGN_CENTER, grade_name(G.lastGrade));
	}
}

void ui_results_draw_bottom(void) {
	ui_paper_bg();
	int bd[6];
	float par = G.bossId >= 0 ? g_bossDefs[G.bossId]->parTime : 150;
	grade_compute(&G.stats, P.hp, P.maxHp, par, G.diff, bd);
	char buf[64];
	int secs = G.stats.frames / 60;
	const char* lines[6] = { "Time", "HP Bonus", "Hits Taken", "Parries", "Super Arts", "Difficulty" };
	char vals[6][24];
	snprintf(vals[0], 24, "%d:%02d", secs / 60, secs % 60);
	snprintf(vals[1], 24, "%d/%d", P.hp, P.maxHp);
	snprintf(vals[2], 24, "%d", G.stats.hitsTaken);
	snprintf(vals[3], 24, "%d", G.stats.parries);
	snprintf(vals[4], 24, "%d", G.stats.supers);
	snprintf(vals[5], 24, "%s", G.diff == DIFF_EASY ? "Easy" : (G.diff == DIFF_NORMAL ? "Normal" : "Expert"));
	for (int i = 0; i < 6; i++) {
		if (G.sceneTimer < 20 + i * 18) break;
		float y = 14 + i * 24;
		gfx_text(24, y, 12, C_INK, ALIGN_LEFT, lines[i]);
		for (float d = 120; d < 220; d += 6) gfx_rect(d, y + 10, 2, 2, col_alpha(C_INK, 0.4f));
		gfx_text(236, y, 12, C_INK, ALIGN_RIGHT, vals[i]);
		snprintf(buf, sizeof(buf), "+%d", bd[i]);
		gfx_text(300, y, 11, C_TEAL, ALIGN_RIGHT, buf);
	}
	if (G.sceneTimer > 150) {
		snprintf(buf, sizeof(buf), "GRADE: %s", grade_name(G.lastGrade));
		ink_text(160, 162, 16, C_RED, ALIGN_CENTER, buf);
		if (G.rewardCoins) { snprintf(buf, sizeof(buf), "+%d coins%s", G.rewardCoins, G.firstClear ? " (first clear!)" : ""); gfx_text(160, 186, 11, C_BROWN, ALIGN_CENTER, buf); }
		if (G.firstClear && G.bossId == 0) gfx_text(160, 200, 10, C_RED, ALIGN_CENTER, "NEW CHARM: Spring Spats (double jump)!");
		if (G.firstClear && G.bossId == 1) gfx_text(160, 200, 10, C_RED, ALIGN_CENTER, "NEW SUPER: Invisible Ink!");
		if (G.firstClear && G.bossId == 3) gfx_text(160, 200, 10, C_RED, ALIGN_CENTER, "NEW SUPER: Big Splash!");
		if ((G.frame / 30) % 2) gfx_text(160, 218, 10, C_INK, ALIGN_CENTER, "Press A");
	}
}

/* ---------------- game over ---------------- */
void ui_gameover_update(void) {
	int n = (G.scene == SC_GAMEOVER && G.levelId >= 0 && g_level.checkHit) ? 3 : 2;
	menu_nav(n);
	int choose = (G.sceneTimer > 40 && menu_ok()) ? s_sel : -1;
	for (int i = 0; i < n; i++) { float y = 90 + i * 44; if (G.sceneTimer > 40 && g_in.touchPressed && g_in.touchX >= 70 && g_in.touchX < 250 && g_in.touchY >= y && g_in.touchY < y + 34) choose = i; }
	if (choose < 0) return;
	audio_sfx(SFX_UI_OK, 0.6f);
	if (n == 3) { if (choose == 0) game_retry(1); else if (choose == 1) game_retry(0); else { save_write(); game_change_scene(SC_MAP); } }
	else { if (choose == 0) game_retry(0); else { save_write(); game_change_scene(SC_MAP); } }
	s_sel = 0;
}

void ui_gameover_draw_top(void) {
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0x3a2a20), HEXC(0x1a120c));
	float s = clampf(G.sceneTimer / 20.0f, 0, 1);
	ink_push(); ink_translate(200, 70); ink_scale(s, s); ink_rotate(-0.08f);
	ink_ellipse(0, 0, 150, 36, C_INK, 0);
	for (int k = 0; k < 9; k++) { float a = TAU_F * k / 9; ink_circle(cosf(a) * 140, sinf(a) * 30, 10 + k % 3 * 4, C_INK, 0); }
	ink_pop();
	ink_text(200, 54, 30 * s, C_RED, ALIGN_CENTER, "BLOTTED OUT!");
	/* progress bar along the fight */
	float k = clampf(G.stats.bossProgress, 0, 1);
	ink_rect(60, 150, 280, 12, C_CREAM, 1.5f);
	gfx_rect(62, 152, 276 * k, 8, C_RED);
	ink_text(200, 108, 11, C_CREAM, ALIGN_CENTER, G.bossId >= 0 ? "So close... try again!" : "Keep going!");
	ui_draw_nibs(62 + 276 * k, 150, 0.8f, 0);
	if (G.bossId >= 0) { ink_circle(346, 156, 14, C_CREAM, 1.5f); g_bossDefs[G.bossId]->portrait(346, 160, 0.45f); }
	else ink_text(346, 150, 11, C_MUSTARD, ALIGN_CENTER, "EXIT");
}

void ui_gameover_draw_bottom(void) {
	ui_paper_bg();
	ink_text(160, 30, 14, C_INK, ALIGN_CENTER, "What now?");
	int n = (G.levelId >= 0 && g_level.checkHit) ? 3 : 2;
	if (n == 3) {
		ui_button(70, 90, 180, 34, "From Checkpoint", s_sel == 0);
		ui_button(70, 134, 180, 34, "Restart Stage", s_sel == 1);
		ui_button(70, 178, 180, 34, "Exit to Map", s_sel == 2);
	} else {
		ui_button(70, 90, 180, 34, "Retry", s_sel == 0);
		ui_button(70, 134, 180, 34, "Exit to Map", s_sel == 1);
	}
}

/* ---------------- credits ---------------- */
static const char* s_credits[] = {
	"INKBOUND", "", "The Inkwell Isles are free!", "", "- STARRING -", "Nibs the Ink Drop", "",
	"- AND THE VILLAINS -", "Baron Bubbles", "Madame Marionette", "Professor Clockwork", "The Rotten King", "The Grand Illusionist", "",
	"- MADE WITH -", "devkitPro / libctru / citro2d", "procedural ink art", "synthesised big band music", "",
	"Thanks for playing!", "", "Try every boss on EXPERT", "for an S rank...", NULL
};
void ui_credits_update(void) {
	if (G.sceneTimer > 120 && (menu_ok() || raw_pressed(BTN_START) || g_in.touchPressed)) game_change_scene(SC_MAP);
	if (G.sceneTimer % 20 == 0) part_burst(PT_CONFETTI, frange(0, 400), -5, 3, 1, 3, irand(2) ? C_RED : C_MUSTARD);
	part_update();
}
void ui_credits_draw_top(void) {
	gfx_rect_grad(0, 0, TOP_W, TOP_H, HEXC(0x2a1e16), HEXC(0x120c08));
	float y = 240 - G.sceneTimer * 0.5f;
	for (int i = 0; s_credits[i]; i++) {
		float yy = y + i * 22;
		if (yy > -20 && yy < 250) ink_text(200, yy, i == 0 ? 26 : 12, i == 0 ? C_MUSTARD : C_CREAM, ALIGN_CENTER, s_credits[i]);
	}
	part_draw(0); part_draw(1);
}
void ui_credits_draw_bottom(void) {
	ui_paper_bg();
	ui_draw_nibs(160, 170, 2.5f, 1);
	ink_text(160, 200, 12, C_INK, ALIGN_CENTER, "THE END");
	gfx_text(160, 220, 9, C_BROWN, ALIGN_CENTER, "Press A to return to the map");
}

/* ---------------- equip card (loadout) ---------------- */
static int s_eqOpen, s_eqSel;
void ui_equip_open(void) { s_eqOpen = 1; s_eqSel = 0; audio_sfx(SFX_UI_OK, 0.6f); }
int ui_equip_active(void) { return s_eqOpen; }

static void eq_cycle(int row, int d) {
	if (row == 0 || row == 1) {
		int cur = g_save.equip[row];
		for (int k = 1; k <= 5; k++) {
			int w = ((cur + 1 + d * k) % 5 + 5) % 5 - 1; /* -1..3 */
			if (row == 0 && w < 0) continue;
			if (w >= 0 && (!g_save.weaponOwned[w] || w == g_save.equip[row ^ 1])) continue;
			g_save.equip[row] = (int8_t)w; break;
		}
	} else if (row == 2) {
		for (int k = 1; k <= NUM_SUPERS; k++) { int s = ((g_save.super + d * k) % NUM_SUPERS + NUM_SUPERS) % NUM_SUPERS; if (g_save.supersOwned & (1 << s)) { g_save.super = (uint8_t)s; break; } }
	} else {
		int cur = g_save.charm;
		for (int k = 1; k <= NUM_CHARMS + 1; k++) {
			int c = ((cur + 1 + d * k) % (NUM_CHARMS + 1) + NUM_CHARMS + 1) % (NUM_CHARMS + 1) - 1;
			if (c < 0 || (g_save.charmsOwned & (1 << c))) { g_save.charm = (int8_t)c; break; }
		}
	}
}

void ui_equip_update(void) {
	if (g_in.dirPressedY) { s_eqSel = (s_eqSel + g_in.dirPressedY + 4) % 4; audio_sfx(SFX_UI_MOVE, 0.4f); }
	if (g_in.dirPressedX) { eq_cycle(s_eqSel, g_in.dirPressedX); audio_sfx(SFX_SWITCH, 0.5f); }
	if (menu_ok()) { eq_cycle(s_eqSel, 1); audio_sfx(SFX_SWITCH, 0.5f); }
	for (int i = 0; i < 4; i++) {
		float y = 34 + i * 44;
		if (g_in.touchPressed && g_in.touchY >= y && g_in.touchY < y + 40 && g_in.touchX < 300) { s_eqSel = i; eq_cycle(i, g_in.touchX > 160 ? 1 : -1); audio_sfx(SFX_SWITCH, 0.5f); }
	}
	if (menu_back() || raw_pressed(BTN_Y) || (g_in.touchPressed && g_in.touchY > 214)) { s_eqOpen = 0; save_write(); audio_sfx(SFX_UI_BACK, 0.5f); }
}

void ui_equip_draw_top(void) {
	gfx_rect(0, 0, TOP_W, TOP_H, col_alpha(C_INK, 0.6f));
	ink_push(); ink_translate(200, 122); ink_rotate(-0.03f);
	ink_rect(-150, -100, 300, 200, C_CREAM, 3);
	ink_rect(-140, -90, 280, 180, col_alpha(C_PAPER, 0.6f), 1.2f);
	ink_pop();
	ink_text(200, 30, 18, C_RED, ALIGN_CENTER, "EQUIP CARD");
	ui_draw_nibs(110, 190, 2.4f, 0);
	weapon_draw_icon(g_save.equip[0], 230, 90, 2.2f);
	if (g_save.equip[1] >= 0) weapon_draw_icon(g_save.equip[1], 300, 90, 2.2f);
	gfx_text(230, 108, 9, C_INK, ALIGN_CENTER, "SHOT A");
	gfx_text(300, 108, 9, C_INK, ALIGN_CENTER, "SHOT B");
	ink_star(230, 150, 13, G.frame * 0.02f, C_MUSTARD, 1.5f);
	gfx_text(230, 168, 9, C_INK, ALIGN_CENTER, g_superNames[g_save.super]);
	ink_circle(300, 150, 13, g_save.charm >= 0 ? C_PINK : col_alpha(C_SEPIA, 0.4f), 1.5f);
	gfx_text(300, 168, 9, C_INK, ALIGN_CENTER, g_save.charm >= 0 ? g_charmNames[g_save.charm] : "no charm");
}

void ui_equip_draw_bottom(void) {
	ui_paper_bg();
	const char* rows[4] = { "Shot A", "Shot B", "Super", "Charm" };
	char buf[64];
	for (int i = 0; i < 4; i++) {
		float y = 34 + i * 44;
		if (i == s_eqSel) gfx_rect(10, y - 4, 300, 40, col_alpha(C_MUSTARD, 0.55f));
		gfx_text(18, y, 12, C_INK, ALIGN_LEFT, rows[i]);
		const char* name = "-"; const char* desc = "";
		if (i < 2) { int w = g_save.equip[i]; name = w >= 0 ? g_weaponDefs[w].name : "(none)"; desc = w >= 0 ? g_weaponDefs[w].desc : "Buy shots in the shop."; }
		else if (i == 2) { name = g_superNames[g_save.super]; desc = g_superDesc[g_save.super]; }
		else { name = g_save.charm >= 0 ? g_charmNames[g_save.charm] : "(none)"; desc = g_save.charm >= 0 ? g_charmDesc[g_save.charm] : "Buy charms in the shop."; }
		snprintf(buf, sizeof(buf), "< %s >", name);
		gfx_text(300, y, 12, C_INK, ALIGN_RIGHT, buf);
		gfx_text(18, y + 17, 8, C_BROWN, ALIGN_LEFT, desc);
	}
	gfx_text(160, 220, 9, C_BROWN, ALIGN_CENTER, "Left/Right: change   B: done");
}
