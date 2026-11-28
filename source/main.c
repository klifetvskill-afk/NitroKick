// NitroKick - 3D-Autofussball fuer den (New) Nintendo 3DS / 2DS
#include <3ds.h>
#include <citro3d.h>
#include <citro2d.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <sys/stat.h>
#include "game.h"
#include "scene.h"
#include "audio.h"

void gfx3ds_init(void);
void gfx3ds_exit(void);

#define DISPLAY_TRANSFER_FLAGS \
	(GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
	 GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
	 GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

#define SAVE_DIR "sdmc:/3ds/NitroKick"
#define SAVE_PATH SAVE_DIR "/save.bin"
#define SAVE_MAGIC 0x4E4B5335u // "NKS5"
#define SAVE_MAGIC_V4 0x4E4B5334u
#define SAVE_MAGIC_V3 0x4E4B5333u
#define SAVE_MAGIC_OLD 0x4E4B5332u

// ---------------------------------------------------------------- Daten
static const char* bodyNames[NUM_BODIES] = { "Falke", "Bulle", "Kaefer", "Pfeil", "Kasten" };
static const char* bodyDesc[NUM_BODIES] = { "Flacher Sportwagen", "Robuster Pickup", "Runder Buggy", "Formelwagen", "Kantiger Kompaktwagen" };
static const char* wheelNames[NUM_WHEELS] = { "Chrom", "Gold", "Schwarz", "Neon" };
static const char* goalFxNames[NUM_GOALFX] = { "Klassisch", "Fontaene", "Schockwelle", "Feuerwerk", "Konfetti" };
static const char* topperNames[NUM_TOPPERS] = { "Keiner", "Antenne", "Pylone", "Krone", "Heiligenschein" };
static const char* diffNames[3] = { "Anfaenger", "Profi", "Champion" };
static const int minuteOpts[3] = { 2, 3, 5 };

typedef struct {
	u32 magic;
	CarStyle style[2];  // eigene Kombi fuer Team Blau [0] und Orange [1]
	u8 map, teamSize, difficulty, minutesIdx, sound, previewTeam, playerTeam, pad;
	u32 wins, losses, goals;
	char name[24];      // Spielername (UTF-8)
	u8 avatar, avatarColor, bannerPattern, bannerColor;
	u8 goalFx[2], pad2[2]; // Torjubel pro Team
} SaveData;

typedef struct { // Speicherstand v1.0.7
	u32 magic;
	CarStyle style[2];
	u8 map, teamSize, difficulty, minutesIdx, sound, previewTeam, playerTeam, pad;
	u32 wins, losses, goals;
} SaveDataV3;

typedef struct { // alter Speicherstand (v1.0.0 - v1.0.6)
	u32 magic;
	CarStyle style;
	u8 map, teamSize, difficulty, minutesIdx, sound, previewTeam;
	u32 wins, losses, goals;
} SaveDataOld;

#define NUM_AVATARS 8
#define NUM_BANNERS 6
#define NUM_BANNER_COLORS 8
static const char* avatarNames[NUM_AVATARS] = { "Ball", "Auto", "Stern", "Krone", "Blitz", "Flamme", "Pokal", "Smiley" };
static const char* bannerNames[NUM_BANNERS] = { "Verlauf", "Streifen", "Karos", "Punkte", "Speed", "Zickzack" };
static const unsigned bannerCols[NUM_BANNER_COLORS][2] = {
	{ 0x1E4FD8, 0x29E6FF }, { 0xFF5A1E, 0xFFD23F }, { 0x8E5CFF, 0xFF4FD8 }, { 0x1B8A4A, 0xB6FF3A },
	{ 0x26262C, 0xE53935 }, { 0x0B1020, 0xA9B2BD }, { 0xFF3D6B, 0xFFB01E }, { 0x16307A, 0xF4F4F4 } };
static const char* bannerColNames[NUM_BANNER_COLORS] = { "Ozean", "Feuer", "Neon", "Gift", "Schatten", "Chrom", "Sonnenuntergang", "Nacht" };

static SaveData s_save;

static void saveDefaults(void) {
	memset(&s_save, 0, sizeof(s_save));
	s_save.magic = SAVE_MAGIC;
	CarStyle blue = { 0, 0, 0, 0, 0, 1 }, orange = { 0, 0, 1, 0, 0, 0 };
	s_save.style[0] = blue;
	s_save.style[1] = orange;
	s_save.teamSize = 1;
	s_save.difficulty = 1;
	s_save.minutesIdx = 1;
	s_save.sound = 1;
	strcpy(s_save.name, "Spieler");
	s_save.avatar = 0; s_save.avatarColor = 5; s_save.bannerPattern = 1; s_save.bannerColor = 0;
}

static void saveLoad(void) {
	saveDefaults();
	FILE* f = fopen(SAVE_PATH, "rb");
	if (!f) return;
	SaveData d;
	memset(&d, 0, sizeof(d));
	size_t n = fread(&d, 1, sizeof(d), f);
	fclose(f);
	if (n == sizeof(d) && d.magic == SAVE_MAGIC) s_save = d;
	else if (n == sizeof(d) - 4 && d.magic == SAVE_MAGIC_V4) { // v1.0.8 - v1.0.12: Torjubel neu
		memcpy(&s_save, &d, sizeof(d) - 4);
		s_save.goalFx[0] = s_save.goalFx[1] = 0;
		s_save.magic = SAVE_MAGIC;
	}
	else if (n >= sizeof(SaveDataV3) && d.magic == SAVE_MAGIC_V3) {
		memcpy(&s_save, &d, sizeof(SaveDataV3)); // Profil bleibt auf Standardwerten
		s_save.magic = SAVE_MAGIC;
	}
	else if (n >= sizeof(SaveDataOld) && d.magic == SAVE_MAGIC_OLD) {
		SaveDataOld o;
		memcpy(&o, &d, sizeof(o));
		s_save.style[0] = s_save.style[1] = o.style;
		s_save.map = o.map; s_save.teamSize = o.teamSize; s_save.difficulty = o.difficulty;
		s_save.minutesIdx = o.minutesIdx; s_save.sound = o.sound;
		s_save.wins = o.wins; s_save.losses = o.losses; s_save.goals = o.goals;
	}
	for (int t = 0; t < 2; t++) {
		CarStyle* st = &s_save.style[t];
		st->body %= NUM_BODIES; st->paint %= NUM_PAINTS; st->accent %= NUM_ACCENTS;
		st->wheel %= NUM_WHEELS; st->topper %= NUM_TOPPERS; st->trail %= NUM_TRAILS;
	}
	s_save.previewTeam &= 1; s_save.playerTeam &= 1;
	s_save.name[sizeof(s_save.name) - 1] = 0;
	if (!s_save.name[0]) strcpy(s_save.name, "Spieler");
	s_save.goalFx[0] %= NUM_GOALFX; s_save.goalFx[1] %= NUM_GOALFX;
	s_save.avatar %= NUM_AVATARS; s_save.avatarColor %= NUM_ACCENTS;
	s_save.bannerPattern %= NUM_BANNERS; s_save.bannerColor %= NUM_BANNER_COLORS;
	s_save.map %= NUM_MAPS; if (s_save.teamSize < 1 || s_save.teamSize > 3) s_save.teamSize = 1;
	s_save.difficulty %= 3; s_save.minutesIdx %= 3;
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

static void text(float x, float y, float size, u32 color, u32 align, const char* fmt, ...) {
	char buf[192];
	va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
	C2D_Text t;
	C2D_TextParse(&t, s_tbuf, buf);
	C2D_TextOptimize(&t);
	C2D_DrawText(&t, C2D_WithColor | align, x, y, 0.5f, size, size, color);
}
static void textShadow(float x, float y, float size, u32 color, u32 align, const char* s) {
	text(x + 2, y + 2, size, RGBA(0, 0, 0, 150), align, "%s", s);
	text(x, y, size, color, align, "%s", s);
}
static void rect(float x, float y, float w, float h, u32 c) { C2D_DrawRectSolid(x, y, 0.5f, w, h, c); }
static void frame(float x, float y, float w, float h, float t, u32 c) {
	rect(x, y, w, t, c); rect(x, y + h - t, w, t, c); rect(x, y, t, h, c); rect(x + w - t, y, t, h, c);
}
static int touched(float x, float y, float w, float h) {
	return s_touchDown && s_touch.px >= x && s_touch.px < x + w && s_touch.py >= y && s_touch.py < y + h;
}
// Knopf; gibt 1 zurueck, wenn angetippt
static int button(float x, float y, float w, float h, const char* label, int selected, u32 col) {
	u32 bg = selected ? col : RGBA(30, 38, 62, 235);
	rect(x, y, w, h, bg);
	frame(x, y, w, h, 2, selected ? RGBA(255, 255, 255, 255) : RGBA(80, 100, 150, 255));
	text(x + w / 2, y + h / 2 - 10, 0.62f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "%s", label);
	return touched(x, y, w, h);
}
static void bottomBg(void) {
	for (int i = 0; i < 12; i++) rect(0, i * 20, 320, 20, RGBA(14 + i * 2, 18 + i * 2, 34 + i * 3, 255));
	rect(0, 0, 320, 3, RGBA(41, 230, 255, 255));
}
static void header(const char* t) {
	rect(0, 3, 320, 30, RGBA(10, 14, 28, 220));
	text(160, 7, 0.7f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "%s", t);
}


// ---------------------------------------------------------------- Profil: Bild, Banner, Spielerkarte
static void tri(float x0, float y0, float x1, float y1, float x2, float y2, u32 c) {
	C2D_DrawTriangle(x0, y0, c, x1, y1, c, x2, y2, c, 0.5f);
}
static void drawAvatar(float cx, float cy, float r, int icon, unsigned colIdx) {
	unsigned bg = g_accentColors[colIdx % NUM_ACCENTS];
	u32 white = RGBA(255, 255, 255, 255), dark = RGBA(25, 28, 40, 255);
	u32 fg = (colIdx % NUM_ACCENTS == 0 || colIdx % NUM_ACCENTS == 3 || colIdx % NUM_ACCENTS == 10) ? dark : white;
	C2D_DrawCircleSolid(cx, cy, 0.5f, r + 2, RGBA(255, 255, 255, 255));
	C2D_DrawCircleSolid(cx, cy, 0.5f, r, hexc(bg, 255));
	float k = r / 20.0f;
	switch (icon % NUM_AVATARS) {
	case 0: // Ball
		C2D_DrawCircleSolid(cx, cy, 0.5f, 12 * k, white);
		C2D_DrawCircleSolid(cx, cy, 0.5f, 4 * k, dark);
		for (int i = 0; i < 5; i++) {
			float a = -PI / 2 + i * 2 * PI / 5;
			C2D_DrawCircleSolid(cx + cosf(a) * 9 * k, cy + sinf(a) * 9 * k, 0.5f, 2.6f * k, dark);
		}
		break;
	case 1: // Auto
		rect(cx - 13 * k, cy - 2 * k, 26 * k, 8 * k, fg);
		tri(cx - 8 * k, cy - 2 * k, cx - 3 * k, cy - 9 * k, cx + 6 * k, cy - 2 * k, fg);
		rect(cx - 3 * k, cy - 9 * k, 6 * k, 7 * k, fg);
		C2D_DrawCircleSolid(cx - 7 * k, cy + 7 * k, 0.5f, 3.5f * k, dark);
		C2D_DrawCircleSolid(cx + 7 * k, cy + 7 * k, 0.5f, 3.5f * k, dark);
		break;
	case 2: // Stern
		for (int i = 0; i < 5; i++) {
			float a = -PI / 2 + i * 2 * PI / 5, b1 = a - PI / 5, b2 = a + PI / 5;
			tri(cx + cosf(a) * 13 * k, cy + sinf(a) * 13 * k, cx + cosf(b1) * 5.5f * k, cy + sinf(b1) * 5.5f * k, cx + cosf(b2) * 5.5f * k, cy + sinf(b2) * 5.5f * k, fg);
		}
		C2D_DrawCircleSolid(cx, cy, 0.5f, 5.6f * k, fg);
		break;
	case 3: // Krone
		rect(cx - 11 * k, cy + 1 * k, 22 * k, 7 * k, fg);
		tri(cx - 11 * k, cy + 2 * k, cx - 11 * k, cy - 10 * k, cx - 3 * k, cy + 2 * k, fg);
		tri(cx - 5 * k, cy + 2 * k, cx, cy - 12 * k, cx + 5 * k, cy + 2 * k, fg);
		tri(cx + 3 * k, cy + 2 * k, cx + 11 * k, cy - 10 * k, cx + 11 * k, cy + 2 * k, fg);
		break;
	case 4: // Blitz
		tri(cx + 3 * k, cy - 14 * k, cx - 8 * k, cy + 2 * k, cx + 1 * k, cy + 2 * k, fg);
		tri(cx - 1 * k, cy - 2 * k, cx + 8 * k, cy - 2 * k, cx - 3 * k, cy + 14 * k, fg);
		break;
	case 5: // Flamme
		C2D_DrawCircleSolid(cx, cy + 4 * k, 0.5f, 8 * k, fg);
		tri(cx - 8 * k, cy + 3 * k, cx + 2 * k, cy - 14 * k, cx + 8 * k, cy + 3 * k, fg);
		C2D_DrawCircleSolid(cx, cy + 6 * k, 0.5f, 4 * k, hexc(bg, 255));
		break;
	case 6: // Pokal
		rect(cx - 9 * k, cy - 11 * k, 18 * k, 10 * k, fg);
		C2D_DrawCircleSolid(cx, cy - 2 * k, 0.5f, 7 * k, fg);
		rect(cx - 2 * k, cy + 3 * k, 4 * k, 6 * k, fg);
		rect(cx - 7 * k, cy + 9 * k, 14 * k, 3 * k, fg);
		break;
	case 7: // Smiley
		C2D_DrawCircleSolid(cx, cy, 0.5f, 13 * k, RGBA(255, 210, 63, 255));
		C2D_DrawCircleSolid(cx - 4.5f * k, cy - 3 * k, 0.5f, 2 * k, dark);
		C2D_DrawCircleSolid(cx + 4.5f * k, cy - 3 * k, 0.5f, 2 * k, dark);
		for (int i = 0; i <= 8; i++) {
			float a = PI * (0.15f + 0.7f * i / 8);
			C2D_DrawCircleSolid(cx + cosf(a) * 7 * k, cy + 1 * k + sinf(a) * 6 * k, 0.5f, 1.3f * k, dark);
		}
		break;
	}
}

static void drawBanner(float x, float y, float w, float h, int pattern, int colIdx) {
	unsigned a = bannerCols[colIdx % NUM_BANNER_COLORS][0], b = bannerCols[colIdx % NUM_BANNER_COLORS][1];
	u32 ca = hexc(a, 255), cb = hexc(b, 255);
	C2D_DrawRectangle(x, y, 0.5f, w, h, ca, cb, ca, cb);
	u32 ov = hexc(b, 90), ov2 = hexc(a, 140);
	switch (pattern % NUM_BANNERS) {
	case 0: break;
	case 1: for (float sx = x + 6; sx < x + w - 4; sx += 16) rect(sx, y, 6, h, ov); break;
	case 2:
		for (int i = 0; i * 8 < w; i++)
			for (int j = 0; j * 8 < h; j++)
				if ((i + j) & 1) rect(x + i * 8, y + j * 8, fminf(8, w - i * 8), fminf(8, h - j * 8), ov2);
		break;
	case 3:
		for (float px = x + 8; px < x + w - 4; px += 14)
			for (float py = y + 7; py < y + h - 3; py += 12) C2D_DrawCircleSolid(px, py, 0.5f, 2.5f, ov);
		break;
	case 4:
		for (int i = 0; i < 7; i++) {
			float ly = y + 4 + i * (h - 8) / 6.0f, lw = w * (0.25f + 0.1f * ((i * 37) % 5));
			rect(x + w - lw, ly, lw, 2, hexc(0xFFFFFF, 90));
		}
		break;
	case 5:
		for (float sx = x; sx < x + w - 8; sx += 16) {
			C2D_DrawLine(sx, y + h - 4, ov, sx + 8, y + 4, ov, 3, 0.5f);
			C2D_DrawLine(sx + 8, y + 4, ov, sx + 16 > x + w ? x + w : sx + 16, y + h - 4, ov, 3, 0.5f);
		}
		break;
	}
	frame(x, y, w, h, 1, RGBA(255, 255, 255, 160));
}

static void drawPlayerCard(float x, float y, float w, float h, int team) {
	drawBanner(x, y, w, h, s_save.bannerPattern, s_save.bannerColor);
	rect(x, y + h - 4, w, 4, team ? hexc(0xFF8A1E, 255) : hexc(0x2F7BFF, 255));
	float r = h * 0.36f;
	drawAvatar(x + 6 + r, y + h * 0.48f, r, s_save.avatar, s_save.avatarColor);
	text(x + 14 + 2 * r + 1, y + h * 0.18f + 1, 0.6f, RGBA(0, 0, 0, 150), 0, "%s", s_save.name);
	text(x + 14 + 2 * r, y + h * 0.18f, 0.6f, RGBA(255, 255, 255, 255), 0, "%s", s_save.name);
	text(x + 14 + 2 * r, y + h * 0.58f, 0.42f, RGBA(255, 255, 255, 220), 0, "Siege %lu   Tore %lu", (unsigned long)s_save.wins, (unsigned long)s_save.goals);
}

// ---------------------------------------------------------------- Zustand
enum { APP_TITLE, APP_SETUP, APP_GARAGE, APP_HELP, APP_MATCH, APP_PAUSE, APP_RESULT, APP_PROFILE };
static int s_wantKeyboard = 0;
static int s_app = APP_TITLE;
static int s_sel = 0;
static Game s_game;       // Laufendes Spiel
static Game s_demo;       // Hintergrund-Demo in Menues
static Camera s_cam, s_demoCam;
static float s_time = 0;
static float s_bannerT = 0;
static int s_quit = 0;
static int s_resultWin = 0;

static void demoInit(void) {
	MatchSetup s = { s_save.map, 2, 2, 5, s_save.style[0], 0 };
	game_init(&s_demo, &s);
	s_demo.cars[0].human = 0;
	s_demo.cars[0].skill = 0.95f;
	scene_set_map(s_save.map);
	scene_camera_reset(&s_demoCam, &s_demo);
}

static void matchStart(void) {
	MatchSetup s = { s_save.map, s_save.teamSize, s_save.difficulty, minuteOpts[s_save.minutesIdx], s_save.style[s_save.playerTeam], s_save.playerTeam, s_save.goalFx[s_save.playerTeam] };
	game_init(&s_game, &s);
	scene_set_map(s_save.map);
	scene_camera_reset(&s_cam, &s_game);
	s_app = APP_MATCH;
	s_bannerT = 0;
}

static void handleEvents(const Game* g, int loud) {
	unsigned e = g->events;
	if (!loud) return;
	if (e & EV_GOAL) audio_play(SFX_GOAL, 1.0f);
	if (e & EV_BIGHIT) audio_play(SFX_BIGHIT, 1.0f);
	else if (e & EV_HIT) audio_play(SFX_HIT, clampf(g->hitStrength / 14, 0.3f, 1));
	if (e & EV_WALL) audio_play(SFX_WALL, 0.5f);
	if (e & EV_JUMP) audio_play(SFX_JUMP, 0.35f);
	if (e & EV_DODGE) audio_play(SFX_DODGE, 0.6f);
	if (e & EV_BEEP) audio_play(SFX_BEEP, 0.8f);
	if (e & EV_GO) audio_play(SFX_GO, 0.9f);
	if (e & EV_PAD) audio_play(SFX_PAD, 0.5f);
	if (e & EV_END) audio_play(SFX_END, 1.0f);
}

// ---------------------------------------------------------------- Steuerung im Spiel
static void readPlayerInput(Car* c, u32 kDown, u32 kHeld) {
	circlePosition cp;
	hidCircleRead(&cp);
	float sx = cp.dx / 150.0f, sy = cp.dy / 150.0f;
	if (fabsf(sx) < 0.15f) sx = 0;
	if (fabsf(sy) < 0.15f) sy = 0;
	if (kHeld & KEY_DLEFT) sx = -1;
	if (kHeld & KEY_DRIGHT) sx = 1;
	if (kHeld & KEY_DUP) sy = 1;
	if (kHeld & KEY_DDOWN) sy = -1;
	c->in.sx = clampf(sx, -1, 1);
	c->in.sy = clampf(sy, -1, 1);
	// Belegung wie Sideswipe am Controller: Stick = fahren/drehen, A = Sprung/Flip, B = Boost
	c->in.jumpPressed = (kDown & KEY_A) ? 1 : 0;
	c->in.boost = (kHeld & KEY_B) ? 1 : 0;
	c->in.rollPressed = 0;
	// L/R: antippen = 180-Grad-Wende, halten = Air Roll
	c->in.lHeld = (kHeld & (KEY_L | KEY_ZL)) ? 1 : 0;
	c->in.rHeld = (kHeld & (KEY_R | KEY_ZR)) ? 1 : 0;
}

// ---------------------------------------------------------------- Oberer Bildschirm: HUD
static void fmtTime(char* out, float t, int ot) {
	int s = (int)ceilf(t);
	if (ot) s = (int)t;
	snprintf(out, 16, "%s%d:%02d", ot ? "+" : "", s / 60, s % 60);
}

static void drawTopHud(const Game* g) {
	char tb[16];
	fmtTime(tb, g->timeLeft, g->overtime);
	// Anzeigetafel
	rect(130, 4, 140, 30, RGBA(10, 14, 28, 200));
	rect(130, 4, 40, 30, hexc(0x2F7BFF, 255));
	rect(230, 4, 40, 30, hexc(0xFF8A1E, 255));
	text(150, 6, 0.8f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "%d", g->score[0]);
	text(250, 6, 0.8f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "%d", g->score[1]);
	text(200, 8, 0.65f, g->overtime ? RGBA(255, 210, 63, 255) : RGBA(255, 255, 255, 255), C2D_AlignCenter, "%s", tb);
	if (g->overtime) text(200, 36, 0.45f, RGBA(255, 210, 63, 255), C2D_AlignCenter, "VERLAENGERUNG");

	if (g->state == ST_COUNTDOWN) {
		int n = (int)ceilf(g->stateTimer);
		float k = g->stateTimer - floorf(g->stateTimer);
		char b[4]; snprintf(b, 4, "%d", n);
		textShadow(200, 80 - k * 10, 2.0f + k * 0.6f, RGBA(255, 255, 255, 255), C2D_AlignCenter, b);
	} else if (g->state == ST_PLAY && g->stateTimer > 0 && g->stateTimer < 0.7f) {
		textShadow(200, 85, 1.6f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "LOS!");
	} else if (g->state == ST_GOAL) {
		u32 c = g->lastGoalTeam == 0 ? hexc(0x5AA0FF, 255) : hexc(0xFFA24A, 255);
		float k = 3.0f - g->stateTimer;
		float sc = k < 0.25f ? 1.0f + (0.25f - k) * 4 : 1.0f;
		textShadow(200, 70, 2.2f * sc, c, C2D_AlignCenter, "TOR!");
		if (g->goalShot > 0) {
			static const char* names[5] = { "", "PURPLE SHOT TOR!", "GOLD SHOT TOR!", "KRITISCHES TOR!", "PINCH TOR!" };
			static const unsigned cols[5] = { 0, 0xC77DFF, 0xFFC93C, 0xFF6A4A, 0x7FF4FF };
			textShadow(200, 165, 0.95f * sc, hexc(cols[g->goalShot % 5], 255), C2D_AlignCenter, names[g->goalShot % 5]);
		}
		const Car* sc_ = g->ball.lastTouch >= 0 ? &g->cars[g->ball.lastTouch] : NULL;
		if (sc_ && sc_->team == g->lastGoalTeam)
			text(200, 140, 0.6f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "%s", sc_->human ? "Tor von dir!" : (sc_->team == 0 ? "Tor fuer Blau" : "Tor fuer Orange"));
		else text(200, 140, 0.6f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "Eigentor!");
	}
	// Boost-Anzeige unten rechts
	const Car* me = &g->cars[0];
	float bx = 330, by = 200;
	C2D_DrawCircleSolid(bx + 30, by, 0.5f, 30, RGBA(10, 14, 28, 200));
	int segs = 24, on = (int)(me->boost / 100.0f * segs + 0.5f);
	for (int i = 0; i < segs; i++) {
		float a = -PI / 2 + i * 2 * PI / segs;
		float r0 = 22, r1 = 28;
		u32 c = i < on ? (me->boost > 99 ? RGBA(255, 210, 63, 255) : RGBA(255, 150, 40, 255)) : RGBA(60, 66, 90, 255);
		C2D_DrawLine(bx + 30 + cosf(a) * r0, by + sinf(a) * r0, c, bx + 30 + cosf(a) * r1, by + sinf(a) * r1, c, 4, 0.5f);
	}
	text(bx + 30, by - 11, 0.7f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "%d", (int)me->boost);
}

// ---------------------------------------------------------------- Unterer Bildschirm: Spiel
static void drawMinimap(const Game* g, float x, float y, float w, float h) {
	float W = g->map.W + g->map.GD, H = g->map.H;
	rect(x, y, w, h, RGBA(10, 14, 28, 230));
	frame(x, y, w, h, 1, RGBA(80, 100, 150, 255));
	float sx = w / (2 * W), sy = h / H;
	float gw = g->map.GD * sx, gh = g->map.GH * sy, gy = y + h - goal_y1(&g->map) * sy;
	rect(x, gy, gw, gh, hexc(0x2F7BFF, 120));
	rect(x + w - gw, gy, gw, gh, hexc(0xFF8A1E, 120));
	for (int i = 0; i < g->npads; i++) {
		float px = x + (g->pads[i].x + W) * sx;
		rect(px - 2, y + h - 3, 4, 3, g->pads[i].timer <= 0 ? RGBA(255, 190, 40, 255) : RGBA(90, 80, 60, 255));
	}
	for (int i = 0; i < g->ncars; i++) {
		const Car* c = &g->cars[i];
		float px = x + (c->pos.x + W) * sx, py = y + h - c->pos.y * sy;
		u32 col = c->team == 0 ? hexc(0x5AA0FF, 255) : hexc(0xFFA24A, 255);
		rect(px - 4, py - 3, 8, 6, col);
		if (c->human) frame(px - 6, py - 5, 12, 10, 1, RGBA(255, 255, 255, 255));
	}
	if (!g->ball.hidden) {
		float px = x + (g->ball.pos.x + W) * sx, py = y + h - g->ball.pos.y * sy;
		C2D_DrawCircleSolid(px, py, 0.5f, 4, RGBA(255, 255, 255, 255));
	}
}

static void drawMatchBottom(const Game* g) {
	bottomBg();
	char tb[16];
	fmtTime(tb, g->timeLeft, g->overtime);
	rect(10, 10, 300, 56, RGBA(10, 14, 28, 220));
	rect(10, 10, 90, 56, hexc(0x2F7BFF, 255));
	rect(220, 10, 90, 56, hexc(0xFF8A1E, 255));
	text(55, 14, 1.3f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "%d", g->score[0]);
	text(265, 14, 1.3f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "%d", g->score[1]);
	text(160, 14, 0.95f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "%s", tb);
	text(160, 46, 0.42f, RGBA(170, 190, 230, 255), C2D_AlignCenter, "%s", g->map.name);

	drawMinimap(g, 10, 74, 300, 92);

	const Car* me = &g->cars[0];
	rect(10, 174, 300, 22, RGBA(10, 14, 28, 220));
	rect(12, 176, 296 * me->boost / 100.0f, 18, me->boost > 99 ? RGBA(255, 210, 63, 255) : RGBA(255, 140, 30, 255));
	text(160, 177, 0.5f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "BOOST %d", (int)me->boost);
	text(10, 206, 0.42f, RGBA(150, 170, 210, 255), 0, "Stick Fahren A Sprung B Boost L/R Wende/Roll");
	if (button(240, 204, 70, 30, "Pause", 0, 0)) { s_app = APP_PAUSE; s_sel = 0; audio_play(SFX_CLICK, 0.6f); }
}

// ---------------------------------------------------------------- Menues
typedef struct { const char* label; char value[48]; unsigned swatch; } Row;

// Zeichnet eine Einstellungszeile mit < > ; gibt -1/+1 bei Tippen zurueck
static float s_rowH = 28; // Zeilenhoehe der Einstellungszeilen
static int optionRow(float y, const Row* r, int selected) {
	float h = s_rowH, ts = h < 26 ? 0.46f : 0.52f, ty = y + (h - 30 * ts) * 0.5f;
	u32 bg = selected ? RGBA(41, 90, 160, 240) : RGBA(24, 30, 52, 230);
	rect(8, y, 304, h, bg);
	if (selected) frame(8, y, 304, h, 2, RGBA(41, 230, 255, 255));
	text(16, ty, ts, RGBA(200, 215, 245, 255), 0, "%s", r->label);
	rect(130, y + 2, 24, h - 4, RGBA(10, 14, 28, 200));
	rect(286, y + 2, 24, h - 4, RGBA(10, 14, 28, 200));
	text(142, ty - 1, ts + 0.08f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "<");
	text(298, ty - 1, ts + 0.08f, RGBA(255, 255, 255, 255), C2D_AlignCenter, ">");
	float cx = 220;
	if (r->swatch != 0xFFFFFFFFu) {
		float sw = h - 10;
		rect(162, y + 5, sw, sw, hexc(r->swatch, 255));
		frame(162, y + 5, sw, sw, 1, RGBA(255, 255, 255, 255));
		cx = 230;
	}
	text(cx, ty, ts, RGBA(255, 255, 255, 255), C2D_AlignCenter, "%s", r->value);
	if (touched(126, y, 32, h)) return -1;
	if (touched(282, y, 32, h)) return 1;
	if (touched(8, y, 304, h)) return 2;
	return 0;
}

static int wrapi(int v, int n) { return ((v % n) + n) % n; }

static void doTitle(u32 kDown) {
	bottomBg();
	static const char* items[6] = { "Spielen", "Garage", "Profil", "Steuerung", "", "Beenden" };
	char snd[32]; snprintf(snd, sizeof snd, "Ton: %s", s_save.sound ? "An" : "Aus");
	if (kDown & KEY_DOWN) { s_sel = wrapi(s_sel + 1, 6); audio_play(SFX_CLICK, 0.5f); }
	if (kDown & KEY_UP) { s_sel = wrapi(s_sel - 1, 6); audio_play(SFX_CLICK, 0.5f); }
	int act = (kDown & KEY_A) ? s_sel : -1;
	for (int i = 0; i < 6; i++) {
		const char* l = i == 4 ? snd : items[i];
		if (button(60, 10 + i * 37, 200, 31, l, s_sel == i, i == 0 ? RGBA(40, 180, 90, 255) : RGBA(41, 120, 220, 255))) { s_sel = i; act = i; }
	}
	if (act >= 0) audio_play(SFX_CLICK, 0.7f);
	switch (act) {
	case 0: s_app = APP_SETUP; s_sel = 5; break;
	case 1: s_app = APP_GARAGE; s_sel = 0; break;
	case 2: s_app = APP_PROFILE; s_sel = 0; break;
	case 3: s_app = APP_HELP; break;
	case 4: s_save.sound = !s_save.sound; audio_set_enabled(s_save.sound); saveWrite(); break;
	case 5: s_quit = 1; break;
	}
}

static void doProfile(u32 kDown) {
	bottomBg();
	header("Profil");
	Row rows[5];
	rows[0].label = "Name"; snprintf(rows[0].value, 48, "%s", s_save.name); rows[0].swatch = 0xFFFFFFFFu;
	rows[1].label = "Profilbild"; snprintf(rows[1].value, 48, "%s", avatarNames[s_save.avatar]); rows[1].swatch = 0xFFFFFFFFu;
	rows[2].label = "Bildfarbe"; snprintf(rows[2].value, 48, "Farbe %d", s_save.avatarColor + 1); rows[2].swatch = g_accentColors[s_save.avatarColor];
	rows[3].label = "Banner"; snprintf(rows[3].value, 48, "%s", bannerNames[s_save.bannerPattern]); rows[3].swatch = 0xFFFFFFFFu;
	rows[4].label = "Bannerfarbe"; snprintf(rows[4].value, 48, "%s", bannerColNames[s_save.bannerColor]); rows[4].swatch = bannerCols[s_save.bannerColor][1];
	if (kDown & KEY_DOWN) { s_sel = wrapi(s_sel + 1, 5); audio_play(SFX_CLICK, 0.5f); }
	if (kDown & KEY_UP) { s_sel = wrapi(s_sel - 1, 5); audio_play(SFX_CLICK, 0.5f); }
	int change = 0, row = s_sel;
	if (kDown & KEY_LEFT) change = -1;
	if (kDown & KEY_RIGHT) change = 1;
	if ((kDown & KEY_A) && s_sel == 0) s_wantKeyboard = 1;
	for (int i = 0; i < 5; i++) {
		int r = optionRow(40 + i * 30, &rows[i], s_sel == i);
		if (r == -1 || r == 1) { s_sel = i; row = i; change = r; }
		else if (r == 2) { s_sel = i; if (i == 0) s_wantKeyboard = 1; }
	}
	if (s_sel == 0) text(160, 192, 0.42f, RGBA(170, 190, 230, 255), C2D_AlignCenter, "A oder antippen: Name eingeben");
	if (change && row > 0) {
		audio_play(SFX_CLICK, 0.6f);
		switch (row) {
		case 1: s_save.avatar = wrapi(s_save.avatar + change, NUM_AVATARS); break;
		case 2: s_save.avatarColor = wrapi(s_save.avatarColor + change, NUM_ACCENTS); break;
		case 3: s_save.bannerPattern = wrapi(s_save.bannerPattern + change, NUM_BANNERS); break;
		case 4: s_save.bannerColor = wrapi(s_save.bannerColor + change, NUM_BANNER_COLORS); break;
		}
	}
	int back = button(110, 208, 100, 28, "Fertig", 0, 0);
	if (kDown & (KEY_B | KEY_START)) back = 1;
	if (back) { audio_play(SFX_CLICK, 0.6f); saveWrite(); s_app = APP_TITLE; s_sel = 2; }
}

static void openNameKeyboard(void) {
	SwkbdState kb;
	char buf[sizeof(s_save.name)];
	swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, 16);
	swkbdSetHintText(&kb, "Dein Spielername");
	swkbdSetInitialText(&kb, s_save.name);
	swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
	swkbdSetButton(&kb, SWKBD_BUTTON_LEFT, "Abbrechen", false);
	swkbdSetButton(&kb, SWKBD_BUTTON_RIGHT, "OK", true);
	memset(buf, 0, sizeof buf);
	if (swkbdInputText(&kb, buf, sizeof buf) == SWKBD_BUTTON_CONFIRM && buf[0]) {
		snprintf(s_save.name, sizeof s_save.name, "%s", buf);
		saveWrite();
	}
}

static void doSetup(u32 kDown) {
	bottomBg();
	header("Spiel einrichten");
	Row rows[5];
	rows[4].label = "Dein Team"; snprintf(rows[4].value, 48, "%s", s_save.playerTeam ? "Orange" : "Blau"); rows[4].swatch = s_save.playerTeam ? 0xFF8A1E : 0x2F7BFF;
	rows[0].label = "Modus"; snprintf(rows[0].value, 48, "%d gegen %d", s_save.teamSize, s_save.teamSize); rows[0].swatch = 0xFFFFFFFFu;
	rows[1].label = "Gegner"; snprintf(rows[1].value, 48, "%s", diffNames[s_save.difficulty]); rows[1].swatch = 0xFFFFFFFFu;
	rows[2].label = "Arena"; snprintf(rows[2].value, 48, "%d. %s", s_save.map + 1, g_maps[s_save.map].name); rows[2].swatch = 0xFFFFFFFFu;
	rows[3].label = "Spielzeit"; snprintf(rows[3].value, 48, "%d Minuten", minuteOpts[s_save.minutesIdx]); rows[3].swatch = 0xFFFFFFFFu;
	if (kDown & KEY_DOWN) { s_sel = wrapi(s_sel + 1, 6); audio_play(SFX_CLICK, 0.5f); }
	if (kDown & KEY_UP) { s_sel = wrapi(s_sel - 1, 6); audio_play(SFX_CLICK, 0.5f); }
	int change = 0, changedRow = -1;
	if (s_sel < 5) {
		if (kDown & KEY_LEFT) change = -1;
		if (kDown & KEY_RIGHT) change = 1;
		if (change) changedRow = s_sel;
	}
	for (int i = 0; i < 5; i++) {
		int r = optionRow(38 + i * 29, &rows[i], s_sel == i);
		if (r == -1 || r == 1) { s_sel = i; change = r; changedRow = i; }
		else if (r == 2) s_sel = i;
	}
	text(160, 184, 0.42f, RGBA(170, 190, 230, 255), C2D_AlignCenter, "%s", g_maps[s_save.map].desc);
	if (changedRow >= 0 && change) {
		audio_play(SFX_CLICK, 0.6f);
		switch (changedRow) {
		case 0: s_save.teamSize = wrapi(s_save.teamSize - 1 + change, 3) + 1; break;
		case 1: s_save.difficulty = wrapi(s_save.difficulty + change, 3); break;
		case 2: s_save.map = wrapi(s_save.map + change, NUM_MAPS); demoInit(); break;
		case 3: s_save.minutesIdx = wrapi(s_save.minutesIdx + change, 3); break;
		case 4: s_save.playerTeam = !s_save.playerTeam; break;
		}
	}
	int go = button(170, 200, 140, 36, "Los geht's!", s_sel == 5, RGBA(40, 180, 90, 255));
	int back = button(10, 200, 100, 36, "Zurueck", 0, 0);
	if ((kDown & KEY_A) && s_sel == 5) go = 1;
	if (kDown & KEY_START) go = 1;
	if (kDown & KEY_B) back = 1;
	if (go) { audio_play(SFX_GO, 0.7f); saveWrite(); matchStart(); }
	else if (back) { audio_play(SFX_CLICK, 0.6f); saveWrite(); s_app = APP_TITLE; s_sel = 0; }
}

static void doGarage(u32 kDown) {
	bottomBg();
	header("Garage");
	CarStyle* st = &s_save.style[s_save.previewTeam];
	unsigned paintCol = s_save.previewTeam ? g_paintOrange[st->paint] : g_paintBlue[st->paint];
	Row rows[8];
	rows[7].label = "Torjubel"; snprintf(rows[7].value, 48, "%s", goalFxNames[s_save.goalFx[s_save.previewTeam] % NUM_GOALFX]); rows[7].swatch = 0xFFFFFFFFu;
	rows[6].label = "Team-Kombi"; snprintf(rows[6].value, 48, "%s", s_save.previewTeam ? "Orange" : "Blau"); rows[6].swatch = s_save.previewTeam ? 0xFF8A1E : 0x2F7BFF;
	rows[0].label = "Karosserie"; snprintf(rows[0].value, 48, "%s", bodyNames[st->body]); rows[0].swatch = 0xFFFFFFFFu;
	rows[1].label = "Lack"; snprintf(rows[1].value, 48, "Ton %d", st->paint + 1); rows[1].swatch = paintCol;
	rows[2].label = "Akzent"; snprintf(rows[2].value, 48, "Farbe %d", st->accent + 1); rows[2].swatch = g_accentColors[st->accent];
	rows[3].label = "Felgen"; snprintf(rows[3].value, 48, "%s", wheelNames[st->wheel]); rows[3].swatch = g_rimColors[st->wheel];
	rows[4].label = "Aufsatz"; snprintf(rows[4].value, 48, "%s", topperNames[st->topper]); rows[4].swatch = 0xFFFFFFFFu;
	rows[5].label = "Boost"; snprintf(rows[5].value, 48, "Farbe %d", st->trail + 1); rows[5].swatch = g_trailColors[st->trail];
	if (kDown & KEY_DOWN) { s_sel = wrapi(s_sel + 1, 8); audio_play(SFX_CLICK, 0.5f); }
	if (kDown & KEY_UP) { s_sel = wrapi(s_sel - 1, 8); audio_play(SFX_CLICK, 0.5f); }
	int change = 0, row = s_sel;
	if (kDown & KEY_LEFT) change = -1;
	if (kDown & KEY_RIGHT) change = 1;
	s_rowH = 21;
	for (int i = 0; i < 8; i++) {
		int r = optionRow(36 + i * 22.0f, &rows[i], s_sel == i);
		if (i == 5) rect(8, 36 + 6 * 22.0f - 1, 304, 1, RGBA(41, 230, 255, 120));
		if (r == -1 || r == 1) { s_sel = i; row = i; change = r; }
		else if (r == 2) s_sel = i;
	}
	if (change) {
		audio_play(SFX_CLICK, 0.6f);
		switch (row) {
		case 0: st->body = wrapi(st->body + change, NUM_BODIES); break;
		case 1: st->paint = wrapi(st->paint + change, NUM_PAINTS); break;
		case 2: st->accent = wrapi(st->accent + change, NUM_ACCENTS); break;
		case 3: st->wheel = wrapi(st->wheel + change, NUM_WHEELS); break;
		case 4: st->topper = wrapi(st->topper + change, NUM_TOPPERS); break;
		case 5: st->trail = wrapi(st->trail + change, NUM_TRAILS); break;
		case 6: s_save.previewTeam = !s_save.previewTeam; break;
		case 7: s_save.goalFx[s_save.previewTeam] = wrapi(s_save.goalFx[s_save.previewTeam] + change, NUM_GOALFX); break;
		}
	}
	s_rowH = 28;
	int back = button(110, 213, 100, 25, "Fertig", 0, 0);
	if (kDown & (KEY_B | KEY_START)) back = 1;
	if (back) { audio_play(SFX_CLICK, 0.6f); saveWrite(); demoInit(); s_app = APP_TITLE; s_sel = 1; }
}

static void doHelp(u32 kDown) {
	bottomBg();
	header("Steuerung");
	static const char* lines[] = {
		"Stick: Fahren / Luft: Nase zeigt zum Stick",
		"A: Springen, nochmal = Doppelsprung/Flip",
		"B: Boost   L/R tippen: Wende  halten: Air Roll",
		"PURPLE SHOT: springen, waehrend der",
		"   Unterboden den Ball beruehrt",
		"GOLD SHOT: springen, waehrend das Heck",
		"   den Ball beruehrt",
		"KRITISCH: Flip trifft sofort mit der Front",
		"PINCH: Ball in Wand/Boden einklemmen",
	};
	for (int i = 0; i < 9; i++) text(12, 40 + i * 19, 0.45f, RGBA(220, 230, 250, 255), 0, "%s", lines[i]);
	int back = button(110, 212, 100, 26, "Zurueck", 0, 0);
	if (kDown & (KEY_B | KEY_A | KEY_START)) back = 1;
	if (back) { audio_play(SFX_CLICK, 0.6f); s_app = APP_TITLE; s_sel = 2; }
}

static void doPause(u32 kDown) {
	drawMatchBottom(&s_game);
	rect(0, 0, 320, 240, RGBA(0, 0, 0, 170));
	text(160, 20, 1.0f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "PAUSE");
	static const char* items[3] = { "Weiterspielen", "Neu starten", "Aufgeben" };
	if (kDown & KEY_DOWN) { s_sel = wrapi(s_sel + 1, 3); audio_play(SFX_CLICK, 0.5f); }
	if (kDown & KEY_UP) { s_sel = wrapi(s_sel - 1, 3); audio_play(SFX_CLICK, 0.5f); }
	int act = (kDown & KEY_A) ? s_sel : -1;
	if (kDown & (KEY_START | KEY_B)) act = 0;
	for (int i = 0; i < 3; i++)
		if (button(70, 70 + i * 50, 180, 40, items[i], s_sel == i, RGBA(41, 120, 220, 255))) act = i;
	if (act >= 0) audio_play(SFX_CLICK, 0.7f);
	if (act == 0) s_app = APP_MATCH;
	else if (act == 1) matchStart();
	else if (act == 2) { s_save.losses++; saveWrite(); demoInit(); s_app = APP_TITLE; s_sel = 0; }
}

static void doResult(u32 kDown) {
	bottomBg();
	const Game* g = &s_game;
	header(s_resultWin ? "Sieg!" : "Niederlage");
	rect(10, 40, 300, 50, RGBA(10, 14, 28, 220));
	rect(10, 40, 90, 50, hexc(0x2F7BFF, 255));
	rect(220, 40, 90, 50, hexc(0xFF8A1E, 255));
	text(55, 44, 1.2f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "%d", g->score[0]);
	text(265, 44, 1.2f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "%d", g->score[1]);
	text(160, 54, 0.6f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "Endstand");
	text(20, 98, 0.45f, RGBA(150, 170, 210, 255), 0, "Spieler");
	text(200, 98, 0.45f, RGBA(150, 170, 210, 255), C2D_AlignCenter, "Tore");
	text(260, 98, 0.45f, RGBA(150, 170, 210, 255), C2D_AlignCenter, "Schuesse");
	for (int i = 0; i < g->ncars && i < 6; i++) {
		const Car* c = &g->cars[i];
		float y = 114 + i * 14;
		rect(14, y + 3, 8, 8, c->team == 0 ? hexc(0x5AA0FF, 255) : hexc(0xFFA24A, 255));
		text(28, y, 0.42f, RGBA(255, 255, 255, 255), 0, "%s", c->human ? s_save.name : (c->team == g->cars[0].team ? "Mitspieler (Bot)" : "Gegner (Bot)"));
		text(200, y, 0.42f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "%d", c->goals);
		text(260, y, 0.42f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "%d", c->shots);
	}
	if (kDown & KEY_DOWN) s_sel = 1;
	if (kDown & KEY_UP) s_sel = 0;
	if (kDown & KEY_LEFT) s_sel = 0;
	if (kDown & KEY_RIGHT) s_sel = 1;
	int act = (kDown & KEY_A) ? s_sel : -1;
	if (button(10, 200, 145, 34, "Revanche", s_sel == 0, RGBA(40, 180, 90, 255))) act = 0;
	if (button(165, 200, 145, 34, "Hauptmenue", s_sel == 1, RGBA(41, 120, 220, 255))) act = 1;
	if (act >= 0) audio_play(SFX_CLICK, 0.7f);
	if (act == 0) matchStart();
	else if (act == 1) { demoInit(); s_app = APP_TITLE; s_sel = 0; }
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
	scene_init();
	demoInit();

	u64 last = osGetTime();
	while (aptMainLoop() && !s_quit) {
		if (s_wantKeyboard) { s_wantKeyboard = 0; openNameKeyboard(); last = osGetTime(); }
		hidScanInput();
		u32 kDown = hidKeysDown(), kHeld = hidKeysHeld();
		s_touchDown = (kDown & KEY_TOUCH) != 0;
		if (s_touchDown) hidTouchRead(&s_touch);

		u64 now = osGetTime();
		float dt = (now - last) / 1000.0f;
		last = now;
		if (dt > 0.05f) dt = 0.05f;
		const float step = 1.0f / 60.0f;
		s_time += dt;

		// ---- Logik
		int inMatch = (s_app == APP_MATCH || s_app == APP_PAUSE || s_app == APP_RESULT);
		if (s_app == APP_MATCH) {
			if (kDown & KEY_START) { s_app = APP_PAUSE; s_sel = 0; audio_play(SFX_CLICK, 0.6f); }
			readPlayerInput(&s_game.cars[0], kDown, kHeld);
			game_update(&s_game, step);
			handleEvents(&s_game, 1);
			audio_boost(s_game.cars[0].boosting ? 1.0f : 0.0f);
			scene_camera_update(&s_cam, &s_game, step);
			if (s_game.state == ST_END) {
				int me = s_game.cars[0].team;
				s_resultWin = s_game.score[me] > s_game.score[1 - me];
				if (s_resultWin) s_save.wins++; else s_save.losses++;
				s_save.goals += s_game.cars[0].goals;
				saveWrite();
				s_app = APP_RESULT; s_sel = 0;
			}
		} else if (s_app == APP_RESULT) {
			game_update(&s_game, step); // Autos rollen aus, Partikel laufen weiter
			scene_camera_update(&s_cam, &s_game, step);
			audio_boost(0);
		} else if (!inMatch) {
			game_update(&s_demo, step);
			scene_camera_update(&s_demoCam, &s_demo, step);
			if (s_demo.state == ST_END) demoInit();
			audio_boost(0);
		} else audio_boost(0);

		// ---- Zeichnen
		C2D_TextBufClear(s_tbuf);
		C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
		const Game* shown = inMatch ? &s_game : &s_demo;
		unsigned sky = (s_app == APP_GARAGE || s_app == APP_TITLE || s_app == APP_PROFILE) ? 0x05070D : shown->map.sky;
		C3D_RenderTargetClear(top, C3D_CLEAR_ALL, (sky << 8) | 0xFF, 0);
		C3D_FrameDrawOn(top);
		if (s_app == APP_GARAGE) scene_draw_garage(&s_save.style[s_save.previewTeam], s_save.previewTeam, s_time);
		else if (s_app == APP_TITLE || s_app == APP_PROFILE) scene_draw_showroom(&s_save.style[s_save.playerTeam], s_save.playerTeam, s_time);
		else if (inMatch) scene_draw_game(&s_game, &s_cam);
		else scene_draw_game(&s_demo, &s_demoCam);

		// 2D auf dem oberen Bildschirm
		C2D_Prepare();
		C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
		C2D_SceneBegin(top);
		if (s_app == APP_MATCH || s_app == APP_PAUSE) drawTopHud(&s_game);
		else if (s_app == APP_RESULT) {
			drawTopHud(&s_game);
			textShadow(200, 70, 1.8f, s_resultWin ? RGBA(255, 210, 63, 255) : RGBA(220, 220, 230, 255), C2D_AlignCenter, s_resultWin ? "SIEG!" : "NIEDERLAGE");
			drawPlayerCard(95, 160, 210, 50, s_game.cars[0].team);
		} else if (s_app == APP_GARAGE) {
			const CarStyle* st = &s_save.style[s_save.previewTeam];
			textShadow(200, 10, 0.9f, RGBA(255, 255, 255, 255), C2D_AlignCenter, bodyNames[st->body]);
			text(200, 42, 0.5f, s_save.previewTeam ? hexc(0xFFA24A, 255) : hexc(0x5AA0FF, 255), C2D_AlignCenter, "%s  -  Kombi Team %s", bodyDesc[st->body], s_save.previewTeam ? "Orange" : "Blau");
		} else if (s_app == APP_TITLE) {
			textShadow(14, 8, 1.15f, RGBA(255, 255, 255, 255), 0, "NITROKICK");
			text(16, 44, 0.45f, RGBA(41, 230, 255, 255), 0, "3D Autofussball");
			drawPlayerCard(10, 180, 210, 50, s_save.playerTeam);
		} else if (s_app == APP_PROFILE) {
			textShadow(14, 8, 0.8f, RGBA(255, 255, 255, 255), 0, "Dein Profil");
			drawPlayerCard(10, 70, 260, 64, s_save.playerTeam);
			drawAvatar(60, 185, 34, s_save.avatar, s_save.avatarColor);
		} else {
			float wob = sinf(s_time * 2) * 3;
			rect(0, 0, 400, 62, RGBA(5, 8, 20, 120));
			textShadow(200, 6 + wob, 1.5f, RGBA(255, 255, 255, 255), C2D_AlignCenter, "NITROKICK");
			text(200, 46 + wob, 0.48f, RGBA(41, 230, 255, 255), C2D_AlignCenter, "3D Autofussball  -  Arena: %s", g_maps[s_save.map].name);
		}

		// Unterer Bildschirm
		C2D_TargetClear(bottom, RGBA(14, 18, 34, 255));
		C2D_SceneBegin(bottom);
		switch (s_app) {
		case APP_TITLE: doTitle(kDown); break;
		case APP_SETUP: doSetup(kDown); break;
		case APP_GARAGE: doGarage(kDown); break;
		case APP_HELP: doHelp(kDown); break;
		case APP_MATCH: drawMatchBottom(&s_game); break;
		case APP_PAUSE: doPause(kDown); break;
		case APP_RESULT: doResult(kDown); break;
		case APP_PROFILE: doProfile(kDown); break;
		}
		C3D_FrameEnd(0);
	}

	saveWrite();
	audio_exit();
	gfx3ds_exit();
	C2D_TextBufDelete(s_tbuf);
	C2D_Fini();
	C3D_Fini();
	gfxExit();
	return 0;
}
