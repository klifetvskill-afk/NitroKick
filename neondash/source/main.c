// NeonDash - 3D-Endlos-Runner fuer den (New) Nintendo 3DS / 2DS
#include <3ds.h>
#include <citro3d.h>
#include <citro2d.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "run.h"
#include "world.h"
#include "audio.h"

void gfx3ds_init(void);
void gfx3ds_exit(void);

#define DISPLAY_TRANSFER_FLAGS \
	(GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
	 GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
	 GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

#define SAVE_DIR "sdmc:/3ds/NeonDash"
#define SAVE_PATH SAVE_DIR "/save.bin"
#define SAVE_MAGIC 0x4E445331u // "NDS1"

typedef struct {
	u32 magic;
	u32 bank;          // Muenzen auf dem Konto
	u32 best;          // Highscore
	u32 bestDist;
	u32 runs, totalCoins;
	u8 upgrade[4];
	u8 owned;          // Bitmaske gekaufter Laeufer
	u8 character, sound, music;
} SaveData;

static SaveData s_save;

static void saveDefaults(void) {
	memset(&s_save, 0, sizeof(s_save));
	s_save.magic = SAVE_MAGIC;
	s_save.owned = 1;
	s_save.sound = 1;
	s_save.music = 1;
}
static void saveLoad(void) {
	saveDefaults();
	FILE* f = fopen(SAVE_PATH, "rb");
	if (!f) return;
	SaveData d;
	size_t n = fread(&d, 1, sizeof(d), f);
	fclose(f);
	if (n == sizeof(d) && d.magic == SAVE_MAGIC) s_save = d;
	for (int i = 0; i < 4; i++) if (s_save.upgrade[i] > 5) s_save.upgrade[i] = 5;
	s_save.owned |= 1;
	s_save.character %= NUM_CHARS;
	if (!(s_save.owned & (1 << s_save.character))) s_save.character = 0;
}
static void saveWrite(void) {
	mkdir("sdmc:/3ds", 0777);
	mkdir(SAVE_DIR, 0777);
	FILE* f = fopen(SAVE_PATH, "wb");
	if (!f) return;
	fwrite(&s_save, sizeof(s_save), 1, f);
	fclose(f);
}

// ---------------------------------------------------------------- 2D-Helfer
static C2D_TextBuf s_tbuf;
static touchPosition s_touch;
static int s_touchDown;

#define RGBA(r, g, b, a) C2D_Color32(r, g, b, a)
static u32 hexc(unsigned c, u8 a) { return C2D_Color32((c >> 16) & 255, (c >> 8) & 255, c & 255, a); }
#define WHITE RGBA(255, 255, 255, 255)
#define GOLD RGBA(255, 210, 63, 255)
#define CYAN RGBA(41, 230, 255, 255)
#define PINK RGBA(255, 79, 216, 255)
#define DIM RGBA(170, 180, 220, 255)

static void text(float x, float y, float size, u32 color, u32 align, const char* fmt, ...) {
	char buf[192];
	va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
	C2D_Text t;
	C2D_TextParse(&t, s_tbuf, buf);
	C2D_TextOptimize(&t);
	C2D_DrawText(&t, C2D_WithColor | align, x, y, 0.5f, size, size, color);
}
static void textShadow(float x, float y, float size, u32 color, u32 align, const char* s) {
	text(x + 2, y + 2, size, RGBA(0, 0, 0, 160), align, "%s", s);
	text(x, y, size, color, align, "%s", s);
}
static void rect(float x, float y, float w, float h, u32 c) { C2D_DrawRectSolid(x, y, 0.5f, w, h, c); }
static int touched(float x, float y, float w, float h) {
	return s_touchDown && s_touch.px >= x && s_touch.px < x + w && s_touch.py >= y && s_touch.py < y + h;
}
static void coinIcon(float x, float y, float r) {
	C2D_DrawCircleSolid(x, y, 0.5f, r, RGBA(232, 168, 30, 255));
	C2D_DrawCircleSolid(x, y, 0.5f, r * 0.72f, GOLD);
	rect(x - r * 0.15f, y - r * 0.45f, r * 0.3f, r * 0.9f, RGBA(255, 240, 160, 255));
}
// Knopf: gibt 1 zurueck, wenn angetippt
static int button(float x, float y, float w, float h, const char* label, int sel, u32 col) {
	rect(x, y, w, h, sel ? col : RGBA(36, 42, 74, 255));
	rect(x, y + h - 4, w, 4, sel ? RGBA(0, 0, 0, 70) : RGBA(20, 24, 46, 255));
	if (sel) { rect(x - 2, y - 2, w + 4, 2, WHITE); rect(x - 2, y + h, w + 4, 2, WHITE); rect(x - 2, y, 2, h, WHITE); rect(x + w, y, 2, h, WHITE); }
	text(x + w / 2, y + h / 2 - 10, 0.6f, WHITE, C2D_AlignCenter, "%s", label);
	return touched(x, y, w, h);
}
static void header(const char* t) {
	rect(0, 0, 320, 34, RGBA(24, 16, 52, 255));
	rect(0, 34, 320, 2, PINK);
	text(160, 6, 0.72f, WHITE, C2D_AlignCenter, "%s", t);
}

// ---------------------------------------------------------------- Zustand
enum { APP_TITLE, APP_CHARS, APP_SHOP, APP_HELP, APP_PLAY, APP_PAUSE, APP_OVER };
static int s_app = APP_TITLE, s_sel = 0, s_quit = 0;
static Run s_run, s_menuRun;
static Cam s_cam;
static float s_time = 0;
static int s_charSel = 0;
static int s_newBest = 0, s_runFinished = 0;
static float s_msgT = 0; static char s_msg[64];
static int s_reviveCost = 0;

// Touch-Wischen
static int s_swipeActive = 0, s_swipeUsed = 0, s_sx = 0, s_sy = 0;

static const int upgradeCost[5] = { 150, 400, 900, 1800, 3500 };
static const char* upgradeNames[4] = { "Magnet", "Jetpack", "Sprungfedern", "Doppelpunkte" };
static const char* puNames[PU_COUNT] = { "Muenze", "Magnet", "Jetpack", "Sprungfedern", "Doppelpunkte", "Schild" };
static const unsigned puCols[PU_COUNT] = { 0xFFD23F, 0xE53935, 0xFFB01E, 0x3CB46E, 0xFFD23F, 0x29E6FF };

static RunSetup makeSetup(void) {
	RunSetup st;
	for (int i = 0; i < 4; i++) st.upgrade[i] = s_save.upgrade[i];
	st.character = s_save.character;
	return st;
}

static void menuRunInit(void) {
	RunSetup st = makeSetup();
	run_init(&s_menuRun, &st, (unsigned)osGetTime());
}

static void startRun(void) {
	RunSetup st = makeSetup();
	run_init(&s_run, &st, (unsigned)osGetTime() | 1);
	run_start(&s_run);
	world_cam_reset(&s_cam, &s_run);
	s_app = APP_PLAY;
	s_runFinished = 0;
	s_newBest = 0;
	s_swipeActive = 0;
	audio_play(SFX_POWER, 0.6f);
}

static void finishRun(void) {
	if (s_runFinished) return;
	s_runFinished = 1;
	s_save.bank += s_run.coins;
	s_save.totalCoins += s_run.coins;
	s_save.runs++;
	if ((u32)s_run.score > s_save.best) { s_save.best = (u32)s_run.score; s_newBest = 1; }
	if ((u32)s_run.p.s > s_save.bestDist) s_save.bestDist = (u32)s_run.p.s;
	saveWrite();
}

static void message(const char* m) { snprintf(s_msg, sizeof s_msg, "%s", m); s_msgT = 2.0f; }

// ---------------------------------------------------------------- Eingabe im Lauf
static void playInput(u32 kDown, u32 kHeld) {
	int dir = 0, jump = 0, slide = 0;
	if (kDown & (KEY_LEFT | KEY_L)) dir = -1;
	if (kDown & (KEY_RIGHT | KEY_R)) dir = 1;
	if (kDown & (KEY_UP | KEY_A | KEY_X)) jump = 1;
	if (kDown & (KEY_DOWN | KEY_B | KEY_Y)) slide = 1;
	// Wischen auf dem Touchscreen
	if (kHeld & KEY_TOUCH) {
		touchPosition tp; hidTouchRead(&tp);
		if (kDown & KEY_TOUCH) {
			s_swipeActive = !(tp.px > 270 && tp.py < 44); // Pause-Knopf ausnehmen
			s_swipeUsed = 0; s_sx = tp.px; s_sy = tp.py;
		} else if (s_swipeActive && !s_swipeUsed) {
			int dx = tp.px - s_sx, dy = tp.py - s_sy;
			if (dx * dx + dy * dy > 22 * 22) {
				s_swipeUsed = 1;
				if (abs(dx) > abs(dy)) dir = dx > 0 ? 1 : -1;
				else if (dy < 0) jump = 1;
				else slide = 1;
			}
		}
	} else s_swipeActive = 0;
	run_input(&s_run, dir, jump, slide);
}

static void handleEvents(unsigned ev) {
	if (ev & EV_COIN) audio_play(SFX_COIN, 0.45f);
	if (ev & EV_JUMP) audio_play(SFX_JUMP, 0.5f);
	if (ev & EV_SLIDE) audio_play(SFX_SLIDE, 0.6f);
	if (ev & EV_LANE) audio_play(SFX_LANE, 0.4f);
	if (ev & EV_STUMBLE) audio_play(SFX_STUMBLE, 0.8f);
	if (ev & EV_CRASH) audio_play(SFX_CRASH, 1.0f);
	if (ev & EV_POWER) audio_play(SFX_POWER, 0.7f);
	if (ev & EV_SHIELD) audio_play(SFX_SHIELD, 0.8f);
	if (ev & EV_ZONE) { audio_play(SFX_ZONE, 0.6f); snprintf(s_msg, sizeof s_msg, "%s", g_zones[s_run.zone].name); s_msgT = 2.2f; }
}

// ---------------------------------------------------------------- HUD oben
static void drawTopHud(const Run* r) {
	// Punkte + Muenzen rechts oben
	rect(262, 6, 132, 52, RGBA(10, 8, 30, 150));
	text(388, 6, 0.85f, WHITE, C2D_AlignRight, "%u", (unsigned)r->score);
	coinIcon(276, 44, 8);
	text(388, 34, 0.62f, GOLD, C2D_AlignRight, "%d", r->coins);
	// Multiplikator
	u32 mc = r->puTime[PU_X2] > 0 ? GOLD : CYAN;
	C2D_DrawCircleSolid(238, 24, 0.5f, 18, RGBA(10, 8, 30, 160));
	text(238, 12, 0.6f, mc, C2D_AlignCenter, "x%d", r->multiplier);
	// Power-ups links oben
	float y = 8;
	for (int k = 1; k < PU_COUNT; k++) {
		if (r->puTime[k] <= 0) continue;
		rect(6, y, 120, 22, RGBA(10, 8, 30, 150));
		C2D_DrawCircleSolid(17, y + 11, 0.5f, 7, hexc(puCols[k], 255));
		text(28, y + 2, 0.45f, WHITE, 0, "%s", puNames[k]);
		if (k != PU_SHIELD) {
			float f = clampf(r->puTime[k] / (r->puMax[k] > 0 ? r->puMax[k] : 1), 0, 1);
			rect(28, y + 17, 92, 3, RGBA(60, 60, 90, 255));
			rect(28, y + 17, 92 * f, 3, hexc(puCols[k], 255));
		}
		y += 26;
	}
	if (r->p.stumble > 0 && r->state == RS_RUN) {
		float a = 0.5f + 0.5f * sinf(s_time * 12);
		text(200, 205, 0.6f, RGBA(255, 90, 60, (u8)(120 + 135 * a)), C2D_AlignCenter, "Vorsicht! Nochmal stolpern = Aus");
	}
	if (s_msgT > 0) {
		float a = clampf(s_msgT, 0, 1);
		textShadow(200, 70, 1.0f, RGBA(255, 255, 255, (u8)(255 * a)), C2D_AlignCenter, s_msg);
	}
	if (r->state == RS_RUN && r->t < 1.2f) textShadow(200, 80, 1.6f, GOLD, C2D_AlignCenter, "LAUF!");
}

// ---------------------------------------------------------------- Bildschirme unten
static void doTitle(u32 kDown) {
	header("NEON DASH");
	coinIcon(20, 52, 9);
	text(34, 42, 0.6f, GOLD, 0, "%lu", (unsigned long)s_save.bank);
	text(306, 42, 0.5f, DIM, C2D_AlignRight, "Rekord: %lu", (unsigned long)s_save.best);
	const char* items[5] = { "LOS!", "Laeufer", "Shop", "Hilfe", s_save.sound ? "Ton: An" : "Ton: Aus" };
	if (kDown & KEY_DOWN) { s_sel = (s_sel + 1) % 5; audio_play(SFX_CLICK, 0.5f); }
	if (kDown & KEY_UP) { s_sel = (s_sel + 4) % 5; audio_play(SFX_CLICK, 0.5f); }
	int act = -1;
	if (button(60, 70, 200, 42, items[0], s_sel == 0, RGBA(255, 79, 216, 255))) act = 0;
	for (int i = 1; i < 5; i++) {
		float x = (i - 1) % 2 ? 165 : 15, y = 122 + ((i - 1) / 2) * 50;
		if (button(x, y, 140, 40, items[i], s_sel == i, RGBA(46, 125, 220, 255))) act = i;
	}
	if (kDown & KEY_A) act = s_sel;
	if (kDown & KEY_START) act = 0;
	if (act < 0) return;
	audio_play(SFX_CLICK, 0.6f);
	s_sel = act;
	switch (act) {
	case 0: startRun(); break;
	case 1: s_app = APP_CHARS; s_charSel = s_save.character; s_sel = 0; break;
	case 2: s_app = APP_SHOP; s_sel = 0; break;
	case 3: s_app = APP_HELP; break;
	case 4:
		s_save.sound = !s_save.sound;
		audio_set_enabled(s_save.sound);
		audio_music(s_save.sound);
		saveWrite();
		break;
	}
}

static void doChars(u32 kDown) {
	header("Laeufer");
	coinIcon(20, 52, 9);
	text(34, 42, 0.6f, GOLD, 0, "%lu", (unsigned long)s_save.bank);
	if (kDown & KEY_LEFT) { s_charSel = (s_charSel + NUM_CHARS - 1) % NUM_CHARS; audio_play(SFX_CLICK, 0.5f); }
	if (kDown & KEY_RIGHT) { s_charSel = (s_charSel + 1) % NUM_CHARS; audio_play(SFX_CLICK, 0.5f); }
	if (button(10, 80, 40, 60, "<", 0, 0)) { s_charSel = (s_charSel + NUM_CHARS - 1) % NUM_CHARS; audio_play(SFX_CLICK, 0.5f); }
	if (button(270, 80, 40, 60, ">", 0, 0)) { s_charSel = (s_charSel + 1) % NUM_CHARS; audio_play(SFX_CLICK, 0.5f); }
	const CharInfo* c = &g_chars[s_charSel];
	text(160, 72, 0.9f, WHITE, C2D_AlignCenter, "%s", c->name);
	text(160, 104, 0.5f, DIM, C2D_AlignCenter, "%s", c->desc);
	int owned = s_save.owned & (1 << s_charSel);
	int active = s_save.character == s_charSel;
	char lbl[48];
	if (active) snprintf(lbl, sizeof lbl, "Ausgewaehlt");
	else if (owned) snprintf(lbl, sizeof lbl, "Waehlen");
	else snprintf(lbl, sizeof lbl, "Kaufen: %d", c->cost);
	int act = button(70, 140, 180, 44, lbl, 1, active ? RGBA(60, 180, 110, 255) : (owned ? RGBA(46, 125, 220, 255) : RGBA(220, 150, 30, 255)));
	if (kDown & KEY_A) act = 1;
	if (act && !active) {
		if (owned) { s_save.character = s_charSel; audio_play(SFX_CLICK, 0.6f); saveWrite(); }
		else if (s_save.bank >= (u32)c->cost) {
			s_save.bank -= c->cost; s_save.owned |= 1 << s_charSel; s_save.character = s_charSel;
			audio_play(SFX_BUY, 0.8f); saveWrite(); message("Neuer Laeufer!");
		} else { audio_play(SFX_STUMBLE, 0.5f); message("Nicht genug Muenzen"); }
	}
	if (button(110, 196, 100, 36, "Zurueck", 0, 0) || (kDown & KEY_B)) { s_app = APP_TITLE; s_sel = 1; audio_play(SFX_CLICK, 0.5f); }
}

static void doShop(u32 kDown) {
	header("Shop - Power-ups");
	coinIcon(20, 52, 9);
	text(34, 42, 0.6f, GOLD, 0, "%lu", (unsigned long)s_save.bank);
	if (kDown & KEY_DOWN) { s_sel = (s_sel + 1) % 5; audio_play(SFX_CLICK, 0.5f); }
	if (kDown & KEY_UP) { s_sel = (s_sel + 4) % 5; audio_play(SFX_CLICK, 0.5f); }
	const int kinds[4] = { PU_MAGNET, PU_JET, PU_SPRING, PU_X2 };
	RunSetup st = makeSetup();
	int buy = -1;
	for (int i = 0; i < 4; i++) {
		float y = 62 + i * 34;
		int lvl = s_save.upgrade[i];
		int sel = s_sel == i;
		rect(8, y, 304, 30, sel ? RGBA(52, 40, 100, 255) : RGBA(30, 34, 62, 255));
		C2D_DrawCircleSolid(22, y + 15, 0.5f, 8, hexc(puCols[kinds[i]], 255));
		text(36, y + 2, 0.5f, WHITE, 0, "%s", upgradeNames[i]);
		text(36, y + 16, 0.38f, DIM, 0, "%.0f s", run_powerDuration(&st, kinds[i]));
		for (int k = 0; k < 5; k++) rect(130 + k * 16, y + 10, 12, 10, k < lvl ? hexc(puCols[kinds[i]], 255) : RGBA(70, 74, 110, 255));
		if (lvl < 5) {
			rect(222, y + 4, 84, 22, RGBA(220, 150, 30, 255));
			coinIcon(234, y + 15, 6);
			text(300, y + 6, 0.45f, WHITE, C2D_AlignRight, "%d", upgradeCost[lvl]);
			if (touched(222, y + 4, 84, 22)) buy = i;
		} else text(264, y + 8, 0.45f, GOLD, C2D_AlignCenter, "MAX");
		if (touched(8, y, 200, 30)) s_sel = i;
	}
	if ((kDown & KEY_A) && s_sel < 4) buy = s_sel;
	if (buy >= 0) {
		int lvl = s_save.upgrade[buy];
		if (lvl < 5 && s_save.bank >= (u32)upgradeCost[lvl]) {
			s_save.bank -= upgradeCost[lvl]; s_save.upgrade[buy]++;
			audio_play(SFX_BUY, 0.8f); saveWrite();
		} else audio_play(SFX_STUMBLE, 0.5f);
	}
	if (button(110, 200, 100, 34, "Zurueck", s_sel == 4, RGBA(46, 125, 220, 255)) || (kDown & KEY_B) || ((kDown & KEY_A) && s_sel == 4)) {
		s_app = APP_TITLE; s_sel = 2; audio_play(SFX_CLICK, 0.5f);
	}
}

static void doHelp(u32 kDown) {
	header("Hilfe");
	const char* lines[] = {
		"Links/Rechts, L/R: Spur wechseln",
		"Oben, A oder X: Springen",
		"Unten, B oder Y: Rutschen (in der Luft: Sturz)",
		"Oder auf dem Touchscreen wischen!",
		"Tiefe Sperre: springen. Hohe Schranke: rutschen.",
		"Rampen fuehren auf die Waggons. Wand: ausweichen.",
		"Seitlich anecken = stolpern, 2x = Aus.",
		"Power-ups: Magnet, Jetpack, Sprungfedern,",
		"Doppelpunkte und Schild. Im Shop verlaengern!",
	};
	for (int i = 0; i < 9; i++) text(12, 44 + i * 17, 0.43f, i < 4 ? WHITE : DIM, 0, "%s", lines[i]);
	if (button(110, 200, 100, 34, "Zurueck", 1, RGBA(46, 125, 220, 255)) || (kDown & (KEY_A | KEY_B))) { s_app = APP_TITLE; s_sel = 3; audio_play(SFX_CLICK, 0.5f); }
}

static void drawPlayBottom(const Run* r) {
	rect(0, 0, 320, 240, RGBA(14, 12, 34, 255));
	// Pause-Knopf
	rect(274, 6, 40, 34, RGBA(36, 42, 74, 255));
	rect(286, 14, 5, 18, WHITE); rect(297, 14, 5, 18, WHITE);
	text(12, 8, 0.5f, DIM, 0, "Strecke");
	text(12, 22, 0.9f, WHITE, 0, "%d m", (int)r->p.s);
	text(150, 8, 0.5f, DIM, 0, "Zone");
	text(150, 24, 0.6f, CYAN, 0, "%s", g_zones[r->zone].name);
	text(12, 60, 0.45f, DIM, 0, "Rekord: %lu", (unsigned long)s_save.best);
	// Spuranzeige
	for (int l = -1; l <= 1; l++) {
		float x = 160 + l * 60;
		rect(x - 24, 92, 48, 90, RGBA(30, 28, 60, 255));
		rect(x - 2, 92, 4, 90, RGBA(60, 56, 100, 255));
	}
	float px = 160 + r->p.x / LANE_W * 60;
	C2D_DrawCircleSolid(px, 160 - r->p.y * 6, 0.5f, 10, PINK);
	text(160, 196, 0.42f, DIM, C2D_AlignCenter, "Wischen: < > Spur   ^ Springen   v Rutschen");
}

static void doPause(u32 kDown) {
	header("Pause");
	if (kDown & KEY_DOWN) { s_sel = (s_sel + 1) % 2; audio_play(SFX_CLICK, 0.5f); }
	if (kDown & KEY_UP) { s_sel = (s_sel + 1) % 2; audio_play(SFX_CLICK, 0.5f); }
	int act = -1;
	if (button(60, 70, 200, 44, "Weiter", s_sel == 0, RGBA(60, 180, 110, 255))) act = 0;
	if (button(60, 130, 200, 44, "Aufgeben", s_sel == 1, RGBA(220, 70, 60, 255))) act = 1;
	if (kDown & KEY_A) act = s_sel;
	if (kDown & (KEY_START | KEY_B)) act = 0;
	if (act == 0) { s_app = APP_PLAY; audio_play(SFX_CLICK, 0.5f); }
	if (act == 1) { finishRun(); s_app = APP_OVER; s_sel = 1; s_run.state = RS_OVER; audio_play(SFX_CLICK, 0.5f); }
}

static void doOver(u32 kDown) {
	header(s_newBest ? "NEUER REKORD!" : "Lauf vorbei");
	text(160, 44, 0.5f, DIM, C2D_AlignCenter, "Punkte");
	text(160, 58, 1.1f, s_newBest ? GOLD : WHITE, C2D_AlignCenter, "%u", (unsigned)s_run.score);
	coinIcon(110, 108, 8);
	text(124, 98, 0.6f, GOLD, 0, "+%d", s_run.coins);
	text(210, 98, 0.6f, WHITE, C2D_AlignCenter, "%d m", (int)s_run.p.s);
	int canRevive = !s_runFinished && (u32)s_reviveCost <= s_save.bank + s_run.coins;
	int n = s_runFinished ? 2 : 3;
	if (kDown & KEY_DOWN) { s_sel = (s_sel + 1) % n; audio_play(SFX_CLICK, 0.5f); }
	if (kDown & KEY_UP) { s_sel = (s_sel + n - 1) % n; audio_play(SFX_CLICK, 0.5f); }
	int act = -1;
	int base = 0;
	if (!s_runFinished) {
		char lbl[48]; snprintf(lbl, sizeof lbl, "Weiterlaufen (%d)", s_reviveCost);
		if (button(40, 124, 240, 34, lbl, s_sel == 0, canRevive ? RGBA(220, 150, 30, 255) : RGBA(90, 90, 110, 255))) act = 0;
		base = 1;
	}
	if (button(40, 124 + base * 38, 115, 34, "Nochmal", s_sel == base, RGBA(255, 79, 216, 255))) act = base;
	if (button(165, 124 + base * 38, 115, 34, "Menue", s_sel == base + 1, RGBA(46, 125, 220, 255))) act = base + 1;
	if (kDown & KEY_A) act = s_sel;
	if (act < 0) return;
	if (!s_runFinished && act == 0) {
		if (!canRevive) { audio_play(SFX_STUMBLE, 0.5f); return; }
		int cost = s_reviveCost;
		if (s_run.coins >= cost) s_run.coins -= cost;
		else { cost -= s_run.coins; s_run.coins = 0; s_save.bank -= cost; }
		run_revive(&s_run);
		s_app = APP_PLAY;
		audio_play(SFX_POWER, 0.7f);
		return;
	}
	finishRun();
	audio_play(SFX_CLICK, 0.6f);
	if (act == base) startRun();
	else { s_app = APP_TITLE; s_sel = 0; menuRunInit(); }
}

// ---------------------------------------------------------------- main
int main(int argc, char** argv) {
	osSetSpeedupEnable(true);
	gfxInitDefault();
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 2);
	C2D_Init(C2D_DEFAULT_MAX_OBJECTS * 2);
	C2D_Prepare();

	C3D_RenderTarget* top = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
	C3D_RenderTargetSetOutput(top, GFX_TOP, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);
	C3D_RenderTarget* bottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);

	s_tbuf = C2D_TextBufNew(4096);
	gfx3ds_init();
	saveLoad();
	audio_init();
	audio_set_enabled(s_save.sound);
	audio_music(s_save.sound);
	world_init();
	menuRunInit();

	u64 last = osGetTime();
	float acc = 0;
	while (aptMainLoop() && !s_quit) {
		hidScanInput();
		u32 kDown = hidKeysDown(), kHeld = hidKeysHeld();
		s_touchDown = (kDown & KEY_TOUCH) != 0;
		if (s_touchDown) hidTouchRead(&s_touch);

		u64 now = osGetTime();
		float dt = (now - last) / 1000.0f;
		last = now;
		if (dt > 0.1f) dt = 0.1f;
		s_time += dt;
		if (s_msgT > 0) s_msgT -= dt;

		// ---- Logik (feste Schritte)
		if (s_app == APP_PLAY) {
			if ((kDown & KEY_START) || (s_touchDown && s_touch.px > 270 && s_touch.py < 44)) {
				s_app = APP_PAUSE; s_sel = 0; audio_play(SFX_CLICK, 0.6f);
			} else {
				playInput(kDown, kHeld);
				acc += dt;
				int steps = 0;
				while (acc >= 1 / 60.0f && steps < 4) {
					run_update(&s_run, 1 / 60.0f);
					handleEvents(s_run.events);
					world_cam_update(&s_cam, &s_run, 1 / 60.0f);
					acc -= 1 / 60.0f; steps++;
					if (s_run.state == RS_OVER) break;
				}
				if (acc > 0.1f) acc = 0;
				if (s_run.state == RS_OVER) {
					s_app = APP_OVER; s_sel = 0;
					s_reviveCost = 150 << (s_run.revives < 5 ? s_run.revives : 5);
					if ((u32)s_reviveCost > s_save.bank + s_run.coins) s_sel = 1;
				}
			}
		} else if (s_app == APP_OVER) {
			run_update(&s_run, dt); // Partikel laufen aus
		} else if (s_app != APP_PAUSE) {
			run_update(&s_menuRun, dt);
		}

		// ---- Zeichnen
		C2D_TextBufClear(s_tbuf);
		C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
		int inRun = s_app == APP_PLAY || s_app == APP_PAUSE || s_app == APP_OVER;
		unsigned sky = inRun ? world_sky_color(&s_run) : (s_app == APP_CHARS ? 0x100C28 : world_sky_color(&s_menuRun));
		C3D_RenderTargetClear(top, C3D_CLEAR_ALL, (sky << 8) | 0xFF, 0);
		C3D_FrameDrawOn(top);
		if (inRun) world_draw(&s_run, &s_cam);
		else if (s_app == APP_CHARS) world_draw_showcase(s_charSel, s_time, 0);
		else world_draw_menu(&s_menuRun, s_save.character, s_time);

		C2D_Prepare();
		C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
		C2D_SceneBegin(top);
		if (inRun) {
			drawTopHud(&s_run);
			if (s_app == APP_PAUSE) { rect(0, 0, 400, 240, RGBA(0, 0, 0, 110)); textShadow(200, 96, 1.4f, WHITE, C2D_AlignCenter, "PAUSE"); }
			if (s_app == APP_OVER) {
				rect(0, 80, 400, 70, RGBA(0, 0, 0, 120));
				textShadow(200, 88, 1.3f, s_newBest ? GOLD : WHITE, C2D_AlignCenter, s_newBest ? "NEUER REKORD!" : "AUTSCH!");
			}
		} else if (s_app == APP_CHARS) {
			textShadow(200, 8, 1.0f, WHITE, C2D_AlignCenter, g_chars[s_charSel].name);
			if (s_msgT > 0) textShadow(200, 200, 0.7f, GOLD, C2D_AlignCenter, s_msg);
		} else {
			float wob = sinf(s_time * 2) * 3;
			rect(0, 0, 400, 64, RGBA(10, 6, 30, 120));
			textShadow(200, 4 + wob, 1.55f, WHITE, C2D_AlignCenter, "NEON DASH");
			text(200, 46 + wob, 0.5f, CYAN, C2D_AlignCenter, "3D Endlos-Runner  -  Rekord %lu", (unsigned long)s_save.best);
			if (s_msgT > 0) textShadow(200, 200, 0.7f, GOLD, C2D_AlignCenter, s_msg);
		}

		C2D_TargetClear(bottom, RGBA(14, 12, 34, 255));
		C2D_SceneBegin(bottom);
		switch (s_app) {
		case APP_TITLE: doTitle(kDown); break;
		case APP_CHARS: doChars(kDown); break;
		case APP_SHOP: doShop(kDown); break;
		case APP_HELP: doHelp(kDown); break;
		case APP_PLAY: drawPlayBottom(&s_run); break;
		case APP_PAUSE: doPause(kDown); break;
		case APP_OVER: doOver(kDown); break;
		}
		C3D_FrameEnd(0);
	}

	if (s_app == APP_PLAY || s_app == APP_PAUSE || s_app == APP_OVER) finishRun();
	saveWrite();
	audio_exit();
	gfx3ds_exit();
	C2D_TextBufDelete(s_tbuf);
	C2D_Fini();
	C3D_Fini();
	gfxExit();
	return 0;
}
