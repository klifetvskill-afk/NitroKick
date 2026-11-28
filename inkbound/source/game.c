/* game.c - Main game state machine: scenes, fight/level loop, rendering order */
#include "game.h"
#include "player.h"
#include "projectile.h"
#include "particles.h"
#include "boss.h"
#include "enemy.h"
#include "level.h"
#include "weapons.h"
#include "audio.h"
#include "save.h"
#include "ui.h"
#include "worldmap.h"

Game G;
uint32_t g_rng = 0x9E3779B9u;

static int s_winTimer;     /* "INKED OUT!" banner before results */
static int s_fromCheckpoint;

float diff_mul(float e, float n, float x) { return G.diff == DIFF_EASY ? e : (G.diff == DIFF_NORMAL ? n : x); }
void cam_shake(float a) { if (a > G.shake) G.shake = a; }
void hitstop(int f) { if (f > G.hitstop) G.hitstop = f; }
void game_toast(const char* msg) { strncpy(G.toast, msg, sizeof(G.toast) - 1); G.toast[sizeof(G.toast) - 1] = 0; G.toastTimer = 120; }

static void on_damage(Owner own, int idx, float dmg, float x, float y) {
	if (own == OWN_BOSS) boss_damage(dmg, x, y);
	else if (own == OWN_ENEMY) enemy_damage(idx, dmg, x, y);
}

void game_init(void) {
	memset(&G, 0, sizeof(G));
	G.bossId = G.levelId = -1;
	g_onDamage = on_damage;
	save_load();
	G.diff = (Difficulty)clampi(g_save.lastDiff, 0, 2);
	map_init();
	game_change_scene(SC_TITLE);
}

void game_change_scene(Scene s) {
	G.scene = s;
	G.iris = 0;
	G.sceneTimer = 0;
	G.paused = 0;
	switch (s) {
	case SC_TITLE: audio_music(SONG_TITLE); break;
	case SC_MAP: map_enter(); audio_music(SONG_MAP); break;
	case SC_SHOP: audio_music(SONG_SHOP); break;
	case SC_RESULTS: audio_music(SONG_WIN); break;
	case SC_GAMEOVER: audio_music(SONG_LOSE); break;
	case SC_CREDITS: audio_music(SONG_TITLE); break;
	default: break;
	}
}

static void reset_fight_common(void) {
	memset(&G.stats, 0, sizeof(G.stats));
	proj_clear();
	part_clear();
	hz_clear(); hurt_clear();
	G.shake = 0; G.hitstop = 0; G.camX = G.camY = 0;
	s_winTimer = 0;
	g_rng ^= (uint32_t)G.frame * 2654435761u;
	P.energy = 0;
}

void game_start_boss(int boss, Difficulty d) {
	G.bossId = boss; G.levelId = -1; G.diff = d;
	g_save.lastDiff = (uint8_t)d;
	reset_fight_common();
	world_clear(TOP_W, TOP_H);
	world_add(-20, FLOOR_Y, TOP_W + 40, 60, SF_SOLID, 0);
	boss_start(boss);
	player_reset(70, FLOOR_Y, 1);
	P.state = PS_INTRO; P.stateTimer = 100;
	audio_music((SongId)g_bossDefs[boss]->song);
	audio_sfx(SFX_INTRO, 0.9f);
	game_change_scene(SC_BOSS);
}

void game_start_level(int level) {
	G.levelId = level; G.bossId = -1;
	reset_fight_common();
	level_load(level);
	if (s_fromCheckpoint && g_level.checkX > 0) {
		P.body.x = g_level.checkX + 10; P.body.y = g_level.checkY - 2;
		g_level.checkHit = 1;
		G.camX = clampf(P.body.x - 170, 0, g_level.length - TOP_W);
	}
	s_fromCheckpoint = 0;
	P.state = PS_INTRO; P.stateTimer = 60;
	audio_music((SongId)(SONG_LEVEL1 + level));
	audio_sfx(SFX_INTRO, 0.7f);
	game_change_scene(SC_LEVEL);
}

void game_fight_won(void) {
	if (s_winTimer) return;
	s_winTimer = 1;
	P.state = PS_WIN;
	P.invuln = 0;
	audio_sfx(SFX_KNOCKOUT, 1.0f);
}

void game_player_died(void) {
	g_save.deaths++;
	if (G.scene == SC_LEVEL) G.stats.bossProgress = level_progress();
	game_change_scene(SC_GAMEOVER);
}

void game_retry(int fromCheckpoint) {
	if (G.bossId >= 0) game_start_boss(G.bossId, G.diff);
	else if (G.levelId >= 0) { s_fromCheckpoint = fromCheckpoint; game_start_level(G.levelId); }
}

/* evaluate the fight and save progress */
static void finish_fight(void) {
	int dummy[6];
	float par = G.bossId >= 0 ? g_bossDefs[G.bossId]->parTime : 150;
	G.lastGrade = grade_compute(&G.stats, P.hp, P.maxHp, par, G.diff, dummy);
	G.resultIsLevel = G.levelId >= 0;
	G.firstClear = 0; G.rewardCoins = 0;
	if (G.bossId >= 0) {
		int bit = 1 << G.diff;
		if (!g_save.bossBeaten[G.bossId]) { G.firstClear = 1; G.rewardCoins = 3; }
		g_save.bossBeaten[G.bossId] |= (uint8_t)bit;
		if (G.lastGrade > g_save.bossGrade[G.bossId]) g_save.bossGrade[G.bossId] = (int8_t)G.lastGrade;
		if (G.bossId == 0) g_save.charmsOwned |= 1 << CHARM_SPRING;
		if (G.bossId == 1) g_save.supersOwned |= 1 << SUPER_INVIS;
		if (G.bossId == 3) g_save.supersOwned |= 1 << SUPER_SPLASH;
	} else {
		int id = G.levelId;
		if (!g_save.levelDone[id]) { G.firstClear = 1; G.rewardCoins = 1; }
		g_save.levelDone[id] = 1;
		for (int i = 0; i < 5; i++) if (g_level.coinsThisRun & (1 << i)) {
			if (!(g_save.levelCoins[id] & (1 << i))) { g_save.levelCoins[id] |= (uint8_t)(1 << i); G.rewardCoins++; }
		}
		if (G.lastGrade > g_save.levelGrade[id]) g_save.levelGrade[id] = (int8_t)G.lastGrade;
	}
	g_save.coins += (uint16_t)G.rewardCoins;
	g_save.totalCoins += (uint16_t)G.rewardCoins;
	save_write();
	game_change_scene(SC_RESULTS);
}

/* ---------------- update ---------------- */
static void update_play(void) {
	if (G.paused) { ui_pause_update(); return; }
	if (act_pressed(ACT_PAUSE) || ui_hud_pause_tapped()) { ui_pause_open(); return; }
	if (act_pressed(ACT_OPTIONS)) { ui_pause_open(); ui_options_open(); return; }
	G.stats.frames += (s_winTimer == 0 && P.state != PS_DEAD) ? 1 : 0;
	if (G.hitstop > 0) { G.hitstop--; return; }
	world_update();
	hz_clear();
	hurt_clear();
	if (G.scene == SC_BOSS) boss_update();
	else { enemy_update(); level_update(); }
	player_update();
	proj_update();
	part_update();
	if (G.scene == SC_LEVEL) level_camera();
	if (s_winTimer) {
		s_winTimer++;
		if (s_winTimer % 8 == 0) part_burst(PT_CONFETTI, frange(40, 360) + G.camX, -5, 3, 1.5f, 3, (s_winTimer / 8) % 2 ? C_RED : C_MUSTARD);
		if (s_winTimer > 170) finish_fight();
	}
}

void game_update(void) {
	G.frame++;
	G.sceneTimer++;
	if (G.toastTimer > 0) G.toastTimer--;
	G.shake *= 0.85f; if (G.shake < 0.2f) G.shake = 0;
	G.flash *= 0.86f;
	G.iris = approachf(G.iris, 1, 0.035f);
	G.beat = fmodf(G.beat + music_bpm() / 3600.0f * 0.5f, 1.0f); /* one bounce every two beats */
	if (G.scene != SC_TITLE) g_save.playFrames++;
	if (ui_options_active()) { ui_options_update(); return; }
	switch (G.scene) {
	case SC_TITLE: ui_title_update(); break;
	case SC_MAP: map_update(); break;
	case SC_SHOP: ui_shop_update(); break;
	case SC_BOSS: case SC_LEVEL: update_play(); break;
	case SC_RESULTS: ui_results_update(); break;
	case SC_GAMEOVER: ui_gameover_update(); break;
	case SC_CREDITS: ui_credits_update(); break;
	}
}

/* ---------------- drawing ---------------- */
static void draw_banner(const char* txt, float t, uint32_t c) {
	float s = t < 0.15f ? t / 0.15f * 1.3f : (t < 0.25f ? 1.3f - (t - 0.15f) * 3 : 1.0f);
	ink_push(); ink_translate(200, 100); ink_scale(s, s);
	ink_ellipse(0, 6, 120, 28, col_alpha(C_INK, 0.85f), 0);
	for (int k = 0; k < 10; k++) { float a = TAU_F * k / 10 + G.frame * 0.01f; ink_tri(cosf(a) * 100, sinf(a) * 24 + 6, cosf(a + 0.2f) * 140, sinf(a + 0.2f) * 40 + 6, cosf(a + 0.35f) * 100, sinf(a + 0.35f) * 24 + 6, col_alpha(C_INK, 0.7f), 0); }
	ink_pop();
	ink_text(200, 92 - 10 * s, 26 * s, c, ALIGN_CENTER, txt);
}

static void draw_play_top(void) {
	float sx = G.shake ? frange(-G.shake, G.shake) : 0, sy = G.shake ? frange(-G.shake, G.shake) : 0;
	ink_reset();
	if (G.scene == SC_BOSS) boss_draw_bg(); else level_draw_bg();
	gfx_set_depth(0);
	ink_reset();
	ink_translate(-G.camX + sx, -G.camY + sy);
	if (G.scene == SC_LEVEL) { level_draw_world(); enemy_draw(); }
	part_draw(0);
	if (G.scene == SC_BOSS) boss_draw();
	player_draw();
	proj_draw_shots();
	proj_draw_bullets();
	part_draw(1);
	if (G.scene == SC_LEVEL) level_draw_fg();
	ink_reset();
	gfx_set_depth(-0.5f);
	if (G.scene == SC_BOSS) boss_draw_fg();
	boss_warn_draw();
	/* intro / outro banners */
	if (G.scene == SC_BOSS && G.sceneTimer < 110) {
		if (G.sceneTimer > 15 && G.sceneTimer < 60) draw_banner("READY...", (G.sceneTimer - 15) / 45.0f, C_CREAM);
		else if (G.sceneTimer >= 60) draw_banner("DRAW!", (G.sceneTimer - 60) / 50.0f, C_MUSTARD);
		if (G.sceneTimer < 60) {
			const BossDef* d = g_bossDefs[G.bossId];
			ink_text(200, 160, 12, C_CREAM, ALIGN_CENTER, d->name);
			ink_text(200, 176, 9, C_SEPIA, ALIGN_CENTER, d->quote);
		}
	}
	if (G.scene == SC_LEVEL && G.sceneTimer < 90) {
		draw_banner(g_levelNames[G.levelId], G.sceneTimer / 90.0f, C_CREAM);
		if (G.sceneTimer > 40) ink_text(200, 150, 14, C_MUSTARD, ALIGN_CENTER, "RUN & INK!");
	}
	if (s_winTimer) draw_banner(G.scene == SC_BOSS ? "INKED OUT!" : "STAGE CLEAR!", s_winTimer / 120.0f, C_MUSTARD);
	if (G.toastTimer > 0) {
		float a = clampf(G.toastTimer / 20.0f, 0, 1);
		float w = gfx_text_width(11, G.toast) + 20;
		gfx_rect(200 - w / 2, 14, w, 20, col_alpha(C_INK, 0.7f * a));
		gfx_text(200, 18, 11, col_alpha(C_CREAM, a), ALIGN_CENTER, G.toast);
	}
	if (G.paused) ui_pause_draw_top();
}

void game_draw_top(float eye) {
	(void)eye;
	int realFrame = G.frame;
	G.frame = (int)ink_anim_time((float)G.frame); /* animate drawings on 24 fps like hand-drawn film */
	ink_frame_begin((uint32_t)G.frame);
	gfx_set_depth(0);
	if (ui_options_active()) { ui_options_draw_top(); }
	else switch (G.scene) {
	case SC_TITLE: ui_title_draw_top(); break;
	case SC_MAP: map_draw_top(); break;
	case SC_SHOP: ui_shop_draw_top(); break;
	case SC_BOSS: case SC_LEVEL: draw_play_top(); break;
	case SC_RESULTS: ui_results_draw_top(); break;
	case SC_GAMEOVER: ui_gameover_draw_top(); break;
	case SC_CREDITS: ui_credits_draw_top(); break;
	}
	gfx_set_depth(0);
	ink_reset();
	if (G.flash > 0.02f) gfx_rect(0, 0, TOP_W, TOP_H, col_alpha(C_WHITE, G.flash * 0.75f));
	if (g_save.grain) ink_film_overlay(TOP_W, TOP_H, 1.0f, (uint32_t)G.frame);
	if (G.iris < 1) {
		float cx = 200, cy = 120;
		if (G.scene == SC_BOSS || G.scene == SC_LEVEL) { cx = P.body.x - G.camX; cy = P.body.y - 16 - G.camY; }
		float k = smoothf(G.iris);
		ink_iris(cx, cy, k * k * 480, TOP_W, TOP_H);
	}
	G.frame = realFrame;
}

void game_draw_bottom(void) {
	ink_reset();
	gfx_set_depth(0);
	if (ui_options_active()) { ui_options_draw_bottom(); }
	else switch (G.scene) {
	case SC_TITLE: ui_title_draw_bottom(); break;
	case SC_MAP: map_draw_bottom(); break;
	case SC_SHOP: ui_shop_draw_bottom(); break;
	case SC_BOSS: case SC_LEVEL: if (G.paused) ui_pause_draw_bottom(); else ui_hud_draw_bottom(); break;
	case SC_RESULTS: ui_results_draw_bottom(); break;
	case SC_GAMEOVER: ui_gameover_draw_bottom(); break;
	case SC_CREDITS: ui_credits_draw_bottom(); break;
	}
	ink_reset();
	if (g_save.grain) ink_film_overlay(BOT_W, BOT_H, 0.5f, (uint32_t)G.frame + 77);
}
