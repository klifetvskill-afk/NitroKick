/*
 * main_pc.c - PC test harness for INKBOUND (no 3DS needed).
 *   ./inktest sim     : bots fight every boss on every difficulty and run every
 *                       level; reports time, damage, completion (regression test)
 *   ./inktest shots D : renders screenshots (PPM + text sidecar) into directory D
 *   ./inktest music D : renders every song to WAV into directory D
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include "../source/game.h"
#include "../source/player.h"
#include "../source/boss.h"
#include "../source/level.h"
#include "../source/enemy.h"
#include "../source/projectile.h"
#include "../source/audio.h"
#include "../source/save.h"
#include "../source/ui.h"

void soft_target(int screen); void soft_clear(uint32_t c); void soft_save(const char* path); void soft_set_eye(float e);

/* ---- platform stubs ---- */
static char s_dir[256] = "pc/out";
int plat_read_file(const char* name, void* buf, int maxLen) { (void)name; (void)buf; (void)maxLen; return -1; }
int plat_write_file(const char* name, const void* buf, int len) { (void)name; (void)buf; return len; }
void audio_init(void) { music_init(); }
void audio_exit(void) {}
void audio_sfx(SfxId id, float vol) { (void)id; (void)vol; }
void audio_music(SongId s) { music_select(s); }
void audio_set_volume(float m, float s) { (void)m; (void)s; }

/* ---- bot ---- */
static int solid_except(float x, float y, int skip) {
	for (int i = 0; i < g_world.n; i++) {
		Solid* s = &g_world.s[i];
		if (i == skip || (s->flags & (SF_DEAD | SF_SECRET | SF_HAZARD)) || !(s->flags & (SF_SOLID | SF_ONEWAY))) continue;
		if (x >= s->x && x <= s->x + s->w && y >= s->y && y <= s->y + s->h) return 1;
	}
	return 0;
}
static int s_god;
static uint32_t bot_buttons(int frame) {
	const uint32_t KJ = g_bind[ACT_JUMP], KD = g_bind[ACT_DASH], KL = g_bind[ACT_LOCK], KX = g_bind[ACT_EX];
	uint32_t b = BTN_Y; /* always shooting */
	float px = player_cx(), py = player_cy();
	/* aim at the nearest hurtbox */
	float best = 1e9f, tx = px + 100, ty = py;
	for (int i = 0; i < g_hurtCount; i++) {
		Hurt* h = &g_hurt[i];
		float hx = h->circle ? h->x : h->x + h->w / 2, hy = h->circle ? h->y : h->y + h->h / 2;
		float d = dist2f(px, py, hx, hy);
		if (d < best) { best = d; tx = hx; ty = hy; }
	}
	float dx = tx - px, dy = ty - py;
	static float bestX; static int stuck, unstick;
	if (G.scene == SC_LEVEL && G.sceneTimer < 2) { bestX = 0; stuck = unstick = 0; }
	if (G.scene == SC_LEVEL && !g_level.mbActive) {
		if (P.body.x > bestX + 4) { bestX = P.body.x; stuck = 0; }
		else if (++stuck > 180) { unstick = 70; stuck = 0; }
		if (unstick > 0) {
			/* back off, then take a running jump */
			unstick--;
			if (unstick > 45) return b | BTN_LEFT;
			return b | BTN_RIGHT | ((unstick < 40 && P.body.onGround && !(g_in.raw & KJ)) || (!P.body.onGround) ? KJ : 0);
		}
		/* run right, jump over walls/gaps */
		float ahead = P.body.x + 14;
		int gap = !world_point_solid(ahead, P.body.y + 6) && !world_point_solid(ahead + 8, P.body.y + 6);
		int wall = world_point_solid(ahead, P.body.y - 6);
		/* is there something to land on 30..95 px ahead? */
		int landing = 0;
		for (float lx = P.body.x + 30; lx < P.body.x + 95 && !landing; lx += 6)
			for (float ly = P.body.y - 55; ly < P.body.y + 80; ly += 4) if (solid_except(lx, ly, P.body.ground) && !solid_except(lx, ly - 4, P.body.ground)) { landing = 1; break; }
		if (P.body.onGround) {
			if (gap && !landing) { /* wait for a moving platform */ }
			else b |= BTN_RIGHT;
			if (((gap && landing) || wall) && !(g_in.raw & KJ)) b |= KJ; /* re-press for a new jump */
		} else {
			b |= BTN_RIGHT;
			b |= KJ; /* hold for full jump height */
		}
		if (fabsf(dy) > 40 && fabsf(dx) < 120 && dy < 0) b |= BTN_UP;
	} else {
		/* boss: lock aim in 8 directions, hop around dangers */
		b |= KL;
		if (dx > 20) b |= BTN_RIGHT; else if (dx < -20) b |= BTN_LEFT;
		if (dy < -30) b |= BTN_UP; else if (dy > 30) b |= BTN_DOWN;
		for (int i = 0; i < MAX_BULLETS; i++) {
			Bullet* bl = &g_bullets[i];
			if (!bl->active) continue;
			if (dist2f(bl->x, bl->y, px, py) < 40 * 40) { b &= ~KL; b |= KJ; if (bl->flags & BF_PARRY) b |= KJ; break; }
		}
		if (frame % 240 == 0) b |= KD;
		if (P.energy >= 100 && frame % 30 == 0) b |= KX;
	}
	return b;
}

static int run_frames(int maxFrames, Scene until) {
	int f;
	for (f = 0; f < maxFrames; f++) {
		input_update(bot_buttons(f), 0, 0, 0);
		if (s_god) { P.hp = P.maxHp; }
		game_update();
		if (G.scene == until || G.scene == SC_GAMEOVER) break;
	}
	return f;
}

static int sim(void) {
	int fails = 0;
	const char* dn[3] = { "Easy", "Normal", "Expert" };
	printf("== Boss fights (god-mode bot: checks the fight can be completed) ==\n");
	for (int b = 0; b < 5; b++) for (int d = 0; d < 3; d++) {
		s_god = 1;
		game_start_boss(b, (Difficulty)d);
		int f = run_frames(60 * 600, SC_RESULTS);
		int ok = G.scene == SC_RESULTS;
		printf("%-22s %-6s %s  time %5.1fs  hits %2d  parries %2d  grade %s\n", g_bossDefs[b]->name, dn[d], ok ? "WON " : "FAIL", f / 60.0f, G.stats.hitsTaken, G.stats.parries, ok ? grade_name(G.lastGrade) : "-");
		if (!ok) fails++;
	}
	printf("== Boss fights (mortal bot: how far a naive bot gets) ==\n");
	for (int b = 0; b < 5; b++) {
		s_god = 0;
		game_start_boss(b, DIFF_EASY);
		int f = run_frames(60 * 400, SC_RESULTS);
		printf("%-22s Easy   %s after %5.1fs, boss damaged %3.0f%%\n", g_bossDefs[b]->name, G.scene == SC_RESULTS ? "WON " : "died", f / 60.0f, G.stats.bossProgress * 100);
	}
	printf("== Run & gun levels (god-mode bot) ==\n");
	for (int l = 0; l < 3; l++) {
		s_god = 1;
		game_start_level(l);
		int f = run_frames(60 * 600, SC_RESULTS);
		int ok = G.scene == SC_RESULTS;
		printf("%-20s %s  time %5.1fs  x=%6.0f  coins %d  miniboss %s\n", g_levelNames[l], ok ? "DONE" : "FAIL", f / 60.0f, P.body.x, G.stats.coins, g_level.mbDone ? "beaten" : "alive");
		if (!ok) fails++;
	}
	printf("%s\n", fails ? "SOME TESTS FAILED" : "ALL TESTS PASSED");
	return fails ? 1 : 0;
}

extern long g_softVerts;
static void shot(const char* name, int both) {
	char p[512];
	g_softVerts = 0;
	soft_target(0); soft_clear(0xFF11161D); soft_set_eye(0);
	game_draw_top(0);
	snprintf(p, sizeof(p), "%s/%s_top.ppm", s_dir, name); soft_save(p);
	printf("%-12s top: %ld vertices\n", name, g_softVerts);
	if (both) { soft_target(1); soft_clear(0xFFC6E4F2); game_draw_bottom(); snprintf(p, sizeof(p), "%s/%s_bot.ppm", s_dir, name); soft_save(p); }
}

static void advance(int n) { for (int i = 0; i < n; i++) { int play = G.scene == SC_BOSS || G.scene == SC_LEVEL; input_update(play ? bot_buttons(i) : 0, 0, 0, 0); if (play) P.hp = P.maxHp; game_update(); } }

static void shots(void) {
	g_save.grain = 1;
	G.scene = SC_TITLE; G.sceneTimer = 100; advance(0); shot("title", 1);
	g_save.started = 1; g_save.bossBeaten[0] = g_save.bossBeaten[1] = 1;
	game_change_scene(SC_MAP); advance(30); shot("map", 1);
	game_change_scene(SC_SHOP); g_save.coins = 9; advance(10); shot("shop", 1);
	for (int b = 0; b < 5; b++) {
		char n[32];
		game_start_boss(b, DIFF_NORMAL);
		advance(250); snprintf(n, sizeof(n), "boss%d_p1", b + 1); shot(n, b == 0);
		B.hp = B.maxHp * 0.6f; boss_damage(1, 0, 0); advance(220); snprintf(n, sizeof(n), "boss%d_p2", b + 1); shot(n, 0);
		B.hp = B.maxHp * 0.3f; boss_damage(1, 0, 0); advance(240); snprintf(n, sizeof(n), "boss%d_p3", b + 1); shot(n, b == 4);
		B.hp = B.maxHp * 0.2f; boss_damage(1, 0, 0); advance(60); snprintf(n, sizeof(n), "boss%d_p4t", b + 1); shot(n, 0);
		advance(260); snprintf(n, sizeof(n), "boss%d_p4", b + 1); shot(n, 0);
		B.hp = 1; boss_damage(5, 0, 0); advance(140); snprintf(n, sizeof(n), "boss%d_ko", b + 1); shot(n, 0);
	}
	for (int l = 0; l < 3; l++) {
		char n[32];
		game_start_level(l); advance(400); snprintf(n, sizeof(n), "level%d_a", l + 1); shot(n, l == 0);
		advance(900); snprintf(n, sizeof(n), "level%d_b", l + 1); shot(n, 0);
	}
	game_start_boss(0, DIFF_NORMAL); advance(200); G.stats.parries = 3; game_fight_won(); advance(400); shot("results", 1);
	game_start_boss(1, DIFF_NORMAL); advance(100); G.stats.bossProgress = 0.55f; game_change_scene(SC_GAMEOVER); advance(60); shot("gameover", 1);
}

static void wav(const char* path, int song, float secs) {
	int n = (int)(secs * AUDIO_RATE);
	int16_t* buf = malloc(n * 2);
	music_select((SongId)song);
	for (int i = 0; i < n; i += 1024) music_render(buf + i, (n - i) < 1024 ? n - i : 1024, 0.8f);
	FILE* f = fopen(path, "wb");
	uint32_t sz = n * 2;
	fwrite("RIFF", 1, 4, f); uint32_t v = 36 + sz; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
	v = 16; fwrite(&v, 4, 1, f); uint16_t s = 1; fwrite(&s, 2, 1, f); fwrite(&s, 2, 1, f);
	v = AUDIO_RATE; fwrite(&v, 4, 1, f); v = AUDIO_RATE * 2; fwrite(&v, 4, 1, f); s = 2; fwrite(&s, 2, 1, f); s = 16; fwrite(&s, 2, 1, f);
	fwrite("data", 1, 4, f); fwrite(&sz, 4, 1, f); fwrite(buf, 2, n, f); fclose(f);
	int peak = 0; for (int i = 0; i < n; i++) if (abs(buf[i]) > peak) peak = abs(buf[i]);
	printf("%s  peak %d\n", path, peak);
	free(buf);
}

int main(int argc, char** argv) {
	audio_init();
	game_init();
	if (argc > 2) snprintf(s_dir, sizeof(s_dir), "%s", argv[2]);
	if (argc > 1 && !strcmp(argv[1], "shots")) { shots(); return 0; }
	if (argc > 1 && !strcmp(argv[1], "bench")) {
		/* CPU cost of building one frame (logic + vector tessellation) */
		g_save.started = 1; g_save.bossBeaten[0] = g_save.bossBeaten[1] = 1;
		const char* names[3] = { "map", "boss1", "boss5" };
		for (int sc = 0; sc < 3; sc++) {
			if (sc == 0) game_change_scene(SC_MAP); else game_start_boss(sc == 1 ? 0 : 4, DIFF_NORMAL);
			for (int i = 0; i < 200; i++) { input_update(0, 0, 0, 0); game_update(); }
			soft_target(0);
			extern int g_softNoRaster;
			g_softNoRaster = 1;
			clock_t c0 = clock();
			for (int i = 0; i < 300; i++) { input_update(0, 0, 0, 0); game_update(); game_draw_top(0); game_draw_bottom(); }
			double ms = (double)(clock() - c0) * 1000.0 / CLOCKS_PER_SEC / 300;
			g_softNoRaster = 0;
			printf("%-6s %.3f ms per frame on this PC (geometry only)\n", names[sc], ms);
		}
		return 0;
	}
	if (argc > 1 && !strcmp(argv[1], "sheet")) {
		/* model sheet: Nibs in every pose, 3x size */
		char p[512];
		soft_target(0); soft_clear(0xFFC6E4F2); ink_frame_begin(1);
		G.frame = 40;
		const int states[8] = { PS_IDLE, PS_RUN, PS_RUN, PS_AIR, PS_AIR, PS_DUCK, PS_DASH, PS_HURT };
		const float anims[8] = { 40, 3, 12, 0, 0, 0, 0, 0 };
		const float vys[8] = { 0, 0, 0, -4, 3, 0, 0, 0 };
		for (int i = 0; i < 8; i++) {
			memset(&P, 0, sizeof(P));
			P.body.x = 0; P.body.y = 0; P.body.h = 26; P.body.vy = vys[i]; P.state = (PlayerState)states[i];
			P.facing = 1; P.aimX = 1; P.anim = anims[i]; P.hp = 3; P.maxHp = 3; P.weapon = 0;
			if (i == 3) { P.aimX = 0.7071f; P.aimY = -0.7071f; P.shootAnim = 5; }
			ink_reset(); ink_translate(52 + (i % 4) * 98, 108 + (i / 4) * 116); ink_scale(2.6f, 2.6f);
			player_draw();
		}
		snprintf(p, sizeof(p), "%s/sheet.ppm", s_dir); soft_save(p);
		return 0;
	}
	if (argc > 1 && !strcmp(argv[1], "meta")) {
		char p[512];
		/* icon: Nibs close-up on a sunburst */
		G.frame = 50; soft_target(0); soft_clear(0xFF5AA0E0); ink_frame_begin(3); ink_set_boil(0);
		for (int k = 0; k < 12; k++) { float a = TAU_F * k / 12; gfx_tri(200, 120, 200 + cosf(a) * 300, 120 + sinf(a) * 300, 200 + cosf(a + 0.26f) * 300, 120 + sinf(a + 0.26f) * 300, RGB(232, 200, 120)); }
		ui_draw_nibs(198, 205, 4.6f, 0);
		snprintf(p, sizeof(p), "%s/icon.ppm", s_dir); soft_save(p);
		/* banner: logo, hero and villains */
		soft_target(0); soft_clear(0xFF000000);
		G.scene = SC_TITLE; G.frame = 40; G.sceneTimer = 100; g_save.grain = 0;
		game_draw_top(0);
		snprintf(p, sizeof(p), "%s/banner.ppm", s_dir); soft_save(p);
		/* banner jingle */
		snprintf(p, sizeof(p), "%s/banner_jingle.wav", s_dir); wav(p, SONG_WIN, 2.4f);
		return 0;
	}
	if (argc > 1 && !strcmp(argv[1], "music")) {
		const char* names[SONG_COUNT] = { "title", "map", "level1", "level2", "level3", "boss1", "boss2", "boss3", "boss4", "boss5", "shop", "win", "lose" };
		for (int s = 0; s < SONG_COUNT; s++) { char p[512]; snprintf(p, sizeof(p), "%s/%s.wav", s_dir, names[s]); wav(p, s, s >= SONG_WIN ? 4 : 30); }
		return 0;
	}
	return sim();
}
