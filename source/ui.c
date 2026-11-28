// NitroKick - Menues, HUD und Spielablauf (plattformunabhaengig, zeichnet ueber ui_draw.h)
#include "ui.h"
#include "ui_draw.h"
#include "game.h"
#include "scene.h"
#include "audio.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <sys/stat.h>

// ================================================================ Farben (Design-System)
#define C_BG0     UC(9, 13, 30, 255)
#define C_BG1     UC(20, 28, 60, 255)
#define C_PANEL   UC(20, 28, 58, 235)
#define C_PANEL2  UC(30, 42, 84, 240)
#define C_LINE    UC(70, 92, 150, 255)
#define C_ACC     UC(41, 230, 255, 255)
#define C_ACC2    UC(255, 61, 154, 255)
#define C_GOLD    UC(255, 201, 60, 255)
#define C_GREEN   UC(43, 214, 123, 255)
#define C_TXT     UC(255, 255, 255, 255)
#define C_MUTED   UC(147, 164, 207, 255)
#define C_SHADOW  UC(0, 0, 0, 140)
#define C_BLUE    UHEX(0x2F7BFF, 255)
#define C_ORANGE  UHEX(0xFF8A1E, 255)
#define C_BLUE_L  UHEX(0x6FAAFF, 255)
#define C_ORANGE_L UHEX(0xFFB46A, 255)

// ================================================================ Daten
static const char* bodyNames[NUM_BODIES] = { "Falke", "Bulle", "Kaefer", "Pfeil", "Kasten" };
static const char* bodyDesc[NUM_BODIES] = { "Flacher Sportwagen", "Robuster Pickup", "Runder Buggy", "Formelwagen", "Kantiger Kompaktwagen" };
static const char* wheelNames[NUM_WHEELS] = { "Chrom", "Gold", "Schwarz", "Neon" };
static const char* goalFxNames[NUM_GOALFX] = { "Klassisch", "Fontaene", "Schockwelle", "Feuerwerk", "Konfetti" };
static const char* topperNames[NUM_TOPPERS] = { "Keiner", "Antenne", "Pylone", "Krone", "Heiligenschein" };
static const char* diffNames[3] = { "Anfaenger", "Profi", "Champion" };
static const int minuteOpts[3] = { 2, 3, 5 };

#define NUM_AVATARS 8
#define NUM_BANNERS 6
#define NUM_BANNER_COLORS 8
static const char* avatarNames[NUM_AVATARS] = { "Ball", "Auto", "Stern", "Krone", "Blitz", "Flamme", "Pokal", "Smiley" };
static const char* bannerNames[NUM_BANNERS] = { "Verlauf", "Streifen", "Karos", "Punkte", "Speed", "Zickzack" };
static const unsigned bannerCols[NUM_BANNER_COLORS][2] = {
	{ 0x1E4FD8, 0x29E6FF }, { 0xFF5A1E, 0xFFD23F }, { 0x8E5CFF, 0xFF4FD8 }, { 0x1B8A4A, 0xB6FF3A },
	{ 0x26262C, 0xE53935 }, { 0x0B1020, 0xA9B2BD }, { 0xFF3D6B, 0xFFB01E }, { 0x16307A, 0xF4F4F4 } };
static const char* bannerColNames[NUM_BANNER_COLORS] = { "Ozean", "Feuer", "Neon", "Gift", "Schatten", "Chrom", "Abendrot", "Nacht" };

// ================================================================ Speicherstand
#define SAVE_MAGIC 0x4E4B5335u // "NKS5"
#define SAVE_MAGIC_V4 0x4E4B5334u
#define SAVE_MAGIC_V3 0x4E4B5333u
#define SAVE_MAGIC_OLD 0x4E4B5332u

typedef struct {
	uint32_t magic;
	CarStyle style[2];  // eigene Kombi fuer Team Blau [0] und Orange [1]
	uint8_t map, teamSize, difficulty, minutesIdx, sound, previewTeam, playerTeam, pad;
	uint32_t wins, losses, goals;
	char name[24];
	uint8_t avatar, avatarColor, bannerPattern, bannerColor;
	uint8_t goalFx[2], pad2[2];
} SaveData;
typedef struct {
	uint32_t magic;
	CarStyle style[2];
	uint8_t map, teamSize, difficulty, minutesIdx, sound, previewTeam, playerTeam, pad;
	uint32_t wins, losses, goals;
} SaveDataV3;
typedef struct {
	uint32_t magic;
	CarStyle style;
	uint8_t map, teamSize, difficulty, minutesIdx, sound, previewTeam;
	uint32_t wins, losses, goals;
} SaveDataOld;

static SaveData s_save;
static char s_savePath[256], s_saveDir[256];

static void saveDefaults(void) {
	memset(&s_save, 0, sizeof(s_save));
	s_save.magic = SAVE_MAGIC;
	CarStyle blue = { 0, 0, 0, 0, 0, 1 }, orange = { 0, 0, 1, 0, 0, 0 };
	s_save.style[0] = blue;
	s_save.style[1] = orange;
	s_save.teamSize = 1; s_save.difficulty = 1; s_save.minutesIdx = 1; s_save.sound = 1;
	strcpy(s_save.name, "Spieler");
	s_save.avatarColor = 5; s_save.bannerPattern = 1;
}

static void saveLoad(void) {
	saveDefaults();
	if (!s_savePath[0]) return;
	FILE* f = fopen(s_savePath, "rb");
	if (!f) return;
	SaveData d;
	memset(&d, 0, sizeof(d));
	size_t n = fread(&d, 1, sizeof(d), f);
	fclose(f);
	if (n == sizeof(d) && d.magic == SAVE_MAGIC) s_save = d;
	else if (n == sizeof(d) - 4 && d.magic == SAVE_MAGIC_V4) {
		memcpy(&s_save, &d, sizeof(d) - 4);
		s_save.goalFx[0] = s_save.goalFx[1] = 0;
	} else if (n >= sizeof(SaveDataV3) && d.magic == SAVE_MAGIC_V3) {
		memcpy(&s_save, &d, sizeof(SaveDataV3));
	} else if (n >= sizeof(SaveDataOld) && d.magic == SAVE_MAGIC_OLD) {
		SaveDataOld o;
		memcpy(&o, &d, sizeof(o));
		s_save.style[0] = s_save.style[1] = o.style;
		s_save.map = o.map; s_save.teamSize = o.teamSize; s_save.difficulty = o.difficulty;
		s_save.minutesIdx = o.minutesIdx; s_save.sound = o.sound;
		s_save.wins = o.wins; s_save.losses = o.losses; s_save.goals = o.goals;
	}
	s_save.magic = SAVE_MAGIC;
	for (int t = 0; t < 2; t++) {
		CarStyle* st = &s_save.style[t];
		st->body %= NUM_BODIES; st->paint %= NUM_PAINTS; st->accent %= NUM_ACCENTS;
		st->wheel %= NUM_WHEELS; st->topper %= NUM_TOPPERS; st->trail %= NUM_TRAILS;
		s_save.goalFx[t] %= NUM_GOALFX;
	}
	s_save.previewTeam &= 1; s_save.playerTeam &= 1;
	s_save.name[sizeof(s_save.name) - 1] = 0;
	if (!s_save.name[0]) strcpy(s_save.name, "Spieler");
	s_save.avatar %= NUM_AVATARS; s_save.avatarColor %= NUM_ACCENTS;
	s_save.bannerPattern %= NUM_BANNERS; s_save.bannerColor %= NUM_BANNER_COLORS;
	s_save.map %= NUM_MAPS;
	if (s_save.teamSize < 1 || s_save.teamSize > 3) s_save.teamSize = 1;
	s_save.difficulty %= 3; s_save.minutesIdx %= 3;
}

void ui_save(void) {
	if (!s_savePath[0]) return;
	if (s_saveDir[0]) mkdir(s_saveDir, 0777);
	FILE* f = fopen(s_savePath, "wb");
	if (!f) return;
	fwrite(&s_save, sizeof(s_save), 1, f);
	fclose(f);
}

// ================================================================ Zustand
enum { APP_TITLE, APP_SETUP, APP_GARAGE, APP_HELP, APP_MATCH, APP_PAUSE, APP_RESULT, APP_PROFILE };
static int s_app = APP_TITLE, s_prevApp = -1;
static int s_sel = 0;
static Game s_game, s_demo;
static Camera s_cam, s_demoCam;
static float s_time = 0, s_fade = 1, s_flash = 0, s_selAnim = 0;
static int s_quit = 0, s_wantKb = 0, s_resultWin = 0;
static UiInput s_in;
static int s_mvp = -1;

static void go(int app, int sel) { s_app = app; s_sel = sel; }

// ================================================================ Zeichen-Helfer
static void textf(float x, float y, float size, ucol c, int align, const char* fmt, ...) {
	char buf[160];
	va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
	ud_text(x, y, size, c, align, buf);
}
// "fette" Schrift mit Schatten
static void textBold(float x, float y, float size, ucol c, int align, const char* s) {
	ud_text(x + 1.5f, y + 2, size, C_SHADOW, align, s);
	ud_text(x, y, size, c, align, s);
	ud_text(x + 0.8f, y, size, c, align, s);
}
static void rrect(float x, float y, float w, float h, float r, ucol c) {
	if (r * 2 > h) r = h / 2;
	if (r * 2 > w) r = w / 2;
	ud_rect(x + r, y, w - 2 * r, h, c);
	ud_rect(x, y + r, r, h - 2 * r, c);
	ud_rect(x + w - r, y + r, r, h - 2 * r, c);
	ud_circle(x + r, y + r, r, c); ud_circle(x + w - r, y + r, r, c);
	ud_circle(x + r, y + h - r, r, c); ud_circle(x + w - r, y + h - r, r, c);
}
// abgerundetes Rechteck mit vertikalem Verlauf (Ecken in der Mischfarbe)
static void rrectGrad(float x, float y, float w, float h, float r, ucol top, ucol bot) {
	rrect(x, y, w, h, r, top);
	ud_grad(x, y + r, w, h - 2 * r, top, top, bot, bot);
	ud_rect(x + r, y + h - r, w - 2 * r, r, bot);
	ud_circle(x + r, y + h - r, r, bot); ud_circle(x + w - r, y + h - r, r, bot);
	ud_rect(x, y + h - r - 0.5f, r, 1, bot); ud_rect(x + w - r, y + h - r - 0.5f, r, 1, bot);
}
static void rframe(float x, float y, float w, float h, float r, float t, ucol c) {
	rrect(x - t, y - t, w + 2 * t, h + 2 * t, r + t, c);
}
// schraeges Parallelogramm (dynamischer Look)
static void slant(float x, float y, float w, float h, float sk, ucol c) {
	ud_tri(x + sk, y, x + w + sk, y, x, y + h, c);
	ud_tri(x + w + sk, y, x + w, y + h, x, y + h, c);
}
static void slantGrad(float x, float y, float w, float h, float sk, ucol a, ucol b) {
	int n = 12;
	for (int i = 0; i < n; i++) {
		float t0 = (float)i / n, t1 = (float)(i + 1) / n;
		int r = (int)(((a & 255) * (1 - t0)) + ((b & 255) * t0));
		int g = (int)((((a >> 8) & 255) * (1 - t0)) + (((b >> 8) & 255) * t0));
		int bl = (int)((((a >> 16) & 255) * (1 - t0)) + (((b >> 16) & 255) * t0));
		int al = (int)((((a >> 24) & 255) * (1 - t0)) + (((b >> 24) & 255) * t0));
		ucol c = UC(r, g, bl, al);
		float xa = x + w * t0, xb = x + w * t1;
		ud_tri(xa + sk, y, xb + sk, y, xa, y + h, c);
		ud_tri(xb + sk, y, xb, y + h, xa, y + h, c);
	}
}
static int touched(float x, float y, float w, float h) {
	return s_in.touchDown && s_in.tx >= x && s_in.tx < x + w && s_in.ty >= y && s_in.ty < y + h;
}
static int wrapi(int v, int n) { return ((v % n) + n) % n; }
static float pulse(void) { return 0.5f + 0.5f * sinf(s_time * 5.0f); }
static ucol mixc(ucol a, ucol b, float t) {
	int r = (int)((a & 255) * (1 - t) + (b & 255) * t), g = (int)(((a >> 8) & 255) * (1 - t) + ((b >> 8) & 255) * t);
	int bl = (int)(((a >> 16) & 255) * (1 - t) + ((b >> 16) & 255) * t), al = (int)(((a >> 24) & 255) * (1 - t) + ((b >> 24) & 255) * t);
	return UC(r, g, bl, al);
}

// ---- Symbole
static void icPlay(float cx, float cy, float s, ucol c) { ud_tri(cx - s * 0.5f, cy - s * 0.6f, cx - s * 0.5f, cy + s * 0.6f, cx + s * 0.6f, cy, c); }
static void icCar(float cx, float cy, float s, ucol c, ucol bg) {
	rrect(cx - s, cy - s * 0.1f, s * 2, s * 0.6f, s * 0.15f, c);
	ud_tri(cx - s * 0.55f, cy - s * 0.1f, cx - s * 0.2f, cy - s * 0.55f, cx + s * 0.5f, cy - s * 0.1f, c);
	ud_rect(cx - s * 0.2f, cy - s * 0.55f, s * 0.45f, s * 0.45f, c);
	ud_circle(cx - s * 0.55f, cy + s * 0.5f, s * 0.28f, bg); ud_circle(cx + s * 0.55f, cy + s * 0.5f, s * 0.28f, bg);
	ud_circle(cx - s * 0.55f, cy + s * 0.5f, s * 0.16f, c); ud_circle(cx + s * 0.55f, cy + s * 0.5f, s * 0.16f, c);
}
static void icUser(float cx, float cy, float s, ucol c) {
	ud_circle(cx, cy - s * 0.35f, s * 0.38f, c);
	rrect(cx - s * 0.65f, cy + s * 0.1f, s * 1.3f, s * 0.7f, s * 0.3f, c);
}
static void icPad(float cx, float cy, float s, ucol c, ucol bg) {
	rrect(cx - s, cy - s * 0.45f, s * 2, s * 0.95f, s * 0.4f, c);
	ud_rect(cx - s * 0.62f, cy - s * 0.08f, s * 0.42f, s * 0.13f, bg); ud_rect(cx - s * 0.48f, cy - s * 0.22f, s * 0.13f, s * 0.42f, bg);
	ud_circle(cx + s * 0.4f, cy - s * 0.1f, s * 0.11f, bg); ud_circle(cx + s * 0.62f, cy + s * 0.1f, s * 0.11f, bg);
}
static void icSound(float cx, float cy, float s, ucol c, int on) {
	ud_rect(cx - s * 0.7f, cy - s * 0.25f, s * 0.35f, s * 0.5f, c);
	ud_tri(cx - s * 0.4f, cy - s * 0.25f, cx + s * 0.05f, cy - s * 0.65f, cx + s * 0.05f, cy + s * 0.65f, c);
	ud_tri(cx - s * 0.4f, cy - s * 0.25f, cx + s * 0.05f, cy + s * 0.65f, cx - s * 0.4f, cy + s * 0.25f, c);
	if (on) { ud_line(cx + s * 0.3f, cy - s * 0.35f, cx + s * 0.45f, cy, s * 0.12f, c); ud_line(cx + s * 0.45f, cy, cx + s * 0.3f, cy + s * 0.35f, s * 0.12f, c); }
	else { ud_line(cx + s * 0.25f, cy - s * 0.3f, cx + s * 0.75f, cy + s * 0.3f, s * 0.13f, c); ud_line(cx + s * 0.75f, cy - s * 0.3f, cx + s * 0.25f, cy + s * 0.3f, s * 0.13f, c); }
}
static void icPower(float cx, float cy, float s, ucol c, ucol bg) {
	ud_circle(cx, cy + s * 0.08f, s * 0.62f, c); ud_circle(cx, cy + s * 0.08f, s * 0.45f, bg);
	ud_rect(cx - s * 0.2f, cy - s * 0.75f, s * 0.4f, s * 0.4f, bg);
	ud_rect(cx - s * 0.08f, cy - s * 0.7f, s * 0.16f, s * 0.6f, c);
}
static void icPause(float cx, float cy, float s, ucol c) { ud_rect(cx - s * 0.45f, cy - s * 0.5f, s * 0.3f, s, c); ud_rect(cx + s * 0.15f, cy - s * 0.5f, s * 0.3f, s, c); }
static void icStar(float cx, float cy, float r, ucol c) {
	for (int i = 0; i < 5; i++) {
		float a = -PI / 2 + i * 2 * PI / 5, b1 = a - PI / 5, b2 = a + PI / 5;
		ud_tri(cx + cosf(a) * r, cy + sinf(a) * r, cx + cosf(b1) * r * 0.42f, cy + sinf(b1) * r * 0.42f, cx + cosf(b2) * r * 0.42f, cy + sinf(b2) * r * 0.42f, c);
	}
	ud_circle(cx, cy, r * 0.43f, c);
}
// Tastensymbol (z.B. "A") als farbiger Kreis
static void keyGlyph(float cx, float cy, const char* k, ucol c) {
	float w = strlen(k) > 1 ? 30 : 18;
	rrect(cx - w / 2, cy - 9, w, 18, 9, c);
	ud_text(cx, cy - 8, 0.45f, C_TXT, UA_CENTER, k);
}

// ---- Profilbild / Banner / Spielerkarte
static void drawAvatar(float cx, float cy, float r, int icon, unsigned colIdx) {
	unsigned bg = g_accentColors[colIdx % NUM_ACCENTS];
	ucol white = C_TXT, dark = UC(25, 28, 40, 255);
	int light = (colIdx % NUM_ACCENTS == 0 || colIdx % NUM_ACCENTS == 3 || colIdx % NUM_ACCENTS == 10);
	ucol fg = light ? dark : white;
	ud_circle(cx, cy, r + 2.5f, C_TXT);
	ud_circle(cx, cy, r, UHEX(bg, 255));
	ud_circle(cx - r * 0.25f, cy - r * 0.3f, r * 0.55f, UHEX(0xFFFFFF, 30)); // Glanz
	float k = r / 20.0f;
	switch (icon % NUM_AVATARS) {
	case 0:
		ud_circle(cx, cy, 12 * k, white); ud_circle(cx, cy, 4 * k, dark);
		for (int i = 0; i < 5; i++) { float a = -PI / 2 + i * 2 * PI / 5; ud_circle(cx + cosf(a) * 9 * k, cy + sinf(a) * 9 * k, 2.6f * k, dark); }
		break;
	case 1: icCar(cx, cy, 12 * k, fg, UHEX(bg, 255)); break;
	case 2: icStar(cx, cy, 13 * k, fg); break;
	case 3:
		ud_rect(cx - 11 * k, cy + 1 * k, 22 * k, 7 * k, fg);
		ud_tri(cx - 11 * k, cy + 2 * k, cx - 11 * k, cy - 10 * k, cx - 3 * k, cy + 2 * k, fg);
		ud_tri(cx - 5 * k, cy + 2 * k, cx, cy - 12 * k, cx + 5 * k, cy + 2 * k, fg);
		ud_tri(cx + 3 * k, cy + 2 * k, cx + 11 * k, cy - 10 * k, cx + 11 * k, cy + 2 * k, fg);
		break;
	case 4:
		ud_tri(cx + 3 * k, cy - 14 * k, cx - 8 * k, cy + 2 * k, cx + 1 * k, cy + 2 * k, fg);
		ud_tri(cx - 1 * k, cy - 2 * k, cx + 8 * k, cy - 2 * k, cx - 3 * k, cy + 14 * k, fg);
		break;
	case 5:
		ud_circle(cx, cy + 4 * k, 8 * k, fg);
		ud_tri(cx - 8 * k, cy + 3 * k, cx + 2 * k, cy - 14 * k, cx + 8 * k, cy + 3 * k, fg);
		ud_circle(cx, cy + 6 * k, 4 * k, UHEX(bg, 255));
		break;
	case 6:
		ud_rect(cx - 9 * k, cy - 11 * k, 18 * k, 10 * k, fg); ud_circle(cx, cy - 2 * k, 7 * k, fg);
		ud_rect(cx - 2 * k, cy + 3 * k, 4 * k, 6 * k, fg); ud_rect(cx - 7 * k, cy + 9 * k, 14 * k, 3 * k, fg);
		break;
	case 7:
		ud_circle(cx, cy, 13 * k, UC(255, 210, 63, 255));
		ud_circle(cx - 4.5f * k, cy - 3 * k, 2 * k, dark); ud_circle(cx + 4.5f * k, cy - 3 * k, 2 * k, dark);
		for (int i = 0; i <= 8; i++) { float a = PI * (0.15f + 0.7f * i / 8); ud_circle(cx + cosf(a) * 7 * k, cy + 1 * k + sinf(a) * 6 * k, 1.3f * k, dark); }
		break;
	}
}

static void drawBanner(float x, float y, float w, float h, int pattern, int colIdx) {
	unsigned a = bannerCols[colIdx % NUM_BANNER_COLORS][0], b = bannerCols[colIdx % NUM_BANNER_COLORS][1];
	ucol ca = UHEX(a, 255), cb = UHEX(b, 255);
	ud_grad(x, y, w, h, ca, cb, mixc(ca, UC(0, 0, 0, 255), 0.3f), mixc(cb, UC(0, 0, 0, 255), 0.3f));
	ucol ov = UHEX(b, 80), ov2 = UHEX(a, 120);
	switch (pattern % NUM_BANNERS) {
	case 0: break;
	case 1: for (float sx = x + 6; sx < x + w - 10; sx += 18) slant(sx, y, 7, h, 6, ov); break;
	case 2:
		for (int i = 0; i * 8 < w; i++)
			for (int j = 0; j * 8 < h; j++)
				if ((i + j) & 1) ud_rect(x + i * 8, y + j * 8, fminf(8, w - i * 8), fminf(8, h - j * 8), ov2);
		break;
	case 3:
		for (float px = x + 8; px < x + w - 4; px += 14)
			for (float py = y + 7; py < y + h - 3; py += 12) ud_circle(px, py, 2.5f, ov);
		break;
	case 4:
		for (int i = 0; i < 7; i++) {
			float ly = y + 4 + i * (h - 8) / 6.0f, lw = w * (0.25f + 0.1f * ((i * 37) % 5));
			ud_rect(x + w - lw, ly, lw, 2, UC(255, 255, 255, 70));
		}
		break;
	case 5:
		for (float sx = x; sx < x + w - 8; sx += 16) {
			ud_line(sx, y + h - 4, sx + 8, y + 4, 3, ov);
			ud_line(sx + 8, y + 4, fminf(sx + 16, x + w), y + h - 4, 3, ov);
		}
		break;
	}
	ud_grad(x, y, w, h * 0.45f, UC(255, 255, 255, 40), UC(255, 255, 255, 40), UC(255, 255, 255, 0), UC(255, 255, 255, 0)); // Glanz
}

static void drawPlayerCard(float x, float y, float w, float h, int team) {
	ud_rect(x + 3, y + 4, w, h, UC(0, 0, 0, 110));
	drawBanner(x, y, w, h, s_save.bannerPattern, s_save.bannerColor);
	ud_rect(x, y + h - 4, w, 4, team ? C_ORANGE : C_BLUE);
	float r = h * 0.34f;
	drawAvatar(x + 8 + r, y + h * 0.47f, r, s_save.avatar, s_save.avatarColor);
	float tx = x + 18 + 2 * r;
	textBold(tx, y + h * 0.14f, h > 56 ? 0.75f : 0.6f, C_TXT, UA_LEFT, s_save.name);
	textf(tx, y + h * 0.56f, 0.4f, UC(255, 255, 255, 220), UA_LEFT, "Siege %lu   Tore %lu", (unsigned long)s_save.wins, (unsigned long)s_save.goals);
}

// ================================================================ Bausteine des Touchscreens
static void bottomBg(void) {
	ud_grad(0, 0, 320, 240, C_BG0, C_BG0, C_BG1, C_BG1);
	for (int i = -10; i < 22; i++) slant(i * 24.0f, 0, 2, 240, 70, UC(255, 255, 255, 6)); // feine Diagonalen
	ud_grad(0, 0, 320, 2, C_ACC, C_ACC2, C_ACC, C_ACC2);
}

static void header(const char* title, const char* hint) {
	ud_rect(0, 2, 320, 30, UC(6, 9, 22, 200));
	slantGrad(-8, 2, 14, 30, 6, C_ACC, C_ACC2);
	textBold(16, 6, 0.68f, C_TXT, UA_LEFT, title);
	if (hint) ud_text(312, 11, 0.4f, C_MUTED, UA_RIGHT, hint);
	ud_rect(0, 32, 320, 1, UC(70, 92, 150, 120));
}

// Grosse Kachel mit Symbol; gibt 1 zurueck, wenn angetippt
typedef void (*IconFn)(float cx, float cy, float s, ucol c, ucol bg);
static void icPlay2(float cx, float cy, float s, ucol c, ucol bg) { (void)bg; icPlay(cx, cy, s, c); }
static void icUser2(float cx, float cy, float s, ucol c, ucol bg) { (void)bg; icUser(cx, cy, s, c); }
static void icSoundOn(float cx, float cy, float s, ucol c, ucol bg) { (void)bg; icSound(cx, cy, s, c, 1); }
static void icSoundOff(float cx, float cy, float s, ucol c, ucol bg) { (void)bg; icSound(cx, cy, s, c, 0); }

static int tile(float x, float y, float w, float h, const char* title, const char* sub, IconFn icon, int selected, ucol accent) {
	float lift = selected ? 1.5f : 0;
	y -= lift;
	ud_rect(x + 2, y + 3 + lift, w, h, UC(0, 0, 0, 90));
	ucol top = selected ? mixc(accent, UC(255, 255, 255, 255), 0.15f) : C_PANEL2;
	ucol bot = selected ? mixc(accent, UC(0, 0, 0, 255), 0.35f) : C_PANEL;
	rrectGrad(x, y, w, h, 7, top, bot);
	if (selected) {
		float p = pulse();
		rframe(x, y, w, h, 7, 1.5f, UALPHA(C_TXT, (int)(150 + 100 * p)));
		rrectGrad(x, y, w, h, 7, top, bot);
	} else {
		ud_rect(x + 7, y, w - 14, 1, UC(255, 255, 255, 40));
	}
	ud_rect(x + 7, y + h - 3, w - 14, 3, selected ? C_TXT : UALPHA(accent, 200)); // Akzentleiste
	float ic = h < 45 ? h * 0.22f : h * 0.24f;
	float ix = x + (h < 45 ? 15 : 26);
	ucol icc = selected ? C_TXT : accent;
	if (icon) icon(ix, y + h * 0.48f, ic, icc, selected ? bot : C_PANEL);
	float tx = icon ? ix + ic + (h < 45 ? 7 : 12) : x + w / 2;
	int al = icon ? UA_LEFT : UA_CENTER;
	if (sub && h >= 45) {
		textBold(tx, y + h * 0.18f, h > 60 ? 0.85f : 0.62f, C_TXT, al, title);
		ud_text(tx, y + h * (h > 60 ? 0.58f : 0.56f), 0.4f, selected ? UC(255, 255, 255, 220) : C_MUTED, al, sub);
	} else {
		float ts = (icon && w < 120) ? 0.4f : 0.5f;
		textBold(tx, y + h / 2 - ts * 18, ts, C_TXT, al, title);
	}
	return touched(x, y, w, h);
}

static int button(float x, float y, float w, float h, const char* label, int selected, ucol accent) {
	return tile(x, y, w, h, label, NULL, NULL, selected, accent);
}

// Auswahl-Chips (z.B. 1v1 / 2v2 / 3v3); gibt angetippten Index oder -1 zurueck
static int chips(float x, float y, float w, float h, const char** labels, int n, int cur, int rowSel, ucol accent) {
	float gap = 4, cw = (w - gap * (n - 1)) / n;
	int hit = -1;
	for (int i = 0; i < n; i++) {
		float cx = x + i * (cw + gap);
		int on = i == cur;
		if (on) rrectGrad(cx, y, cw, h, h / 2, mixc(accent, C_TXT, 0.15f), mixc(accent, UC(0, 0, 0, 255), 0.25f));
		else rrect(cx, y, cw, h, h / 2, rowSel ? C_PANEL2 : UC(16, 22, 48, 255));
		if (on && rowSel) rframe(cx, y, cw, h, h / 2, 1, UALPHA(C_TXT, (int)(140 + 110 * pulse())));
		if (on && rowSel) rrectGrad(cx, y, cw, h, h / 2, mixc(accent, C_TXT, 0.15f), mixc(accent, UC(0, 0, 0, 255), 0.25f));
		ud_text(cx + cw / 2, y + h / 2 - 8, 0.43f, on ? C_TXT : C_MUTED, UA_CENTER, labels[i]);
		if (touched(cx, y, cw, h)) hit = i;
	}
	return hit;
}

// Einstellungszeile mit < Wert >; Rueckgabe: -1/+1 Pfeil, 2 Zeile angetippt
static float s_rowH = 24;
static int optionRow(float y, const char* label, const char* value, unsigned swatch, int selected) {
	float h = s_rowH, ty = y + h / 2 - 8;
	if (selected) {
		rrectGrad(6, y, 308, h, 6, UC(40, 70, 140, 255), UC(28, 46, 100, 255));
		ud_rect(6, y + 3, 3, h - 6, C_ACC);
	} else rrect(6, y, 308, h, 6, UC(18, 25, 54, 230));
	ud_text(16, ty, 0.43f, selected ? C_TXT : C_MUTED, UA_LEFT, label);
	float ax0 = 124, ax1 = 296;
	ud_circle(ax0, y + h / 2, h / 2 - 3, selected ? UALPHA(C_ACC, 220) : UC(40, 52, 96, 255));
	ud_circle(ax1, y + h / 2, h / 2 - 3, selected ? UALPHA(C_ACC, 220) : UC(40, 52, 96, 255));
	ucol ac = selected ? C_BG0 : C_MUTED;
	float s = (h / 2 - 3) * 0.45f;
	ud_tri(ax0 + s * 0.6f, y + h / 2 - s, ax0 + s * 0.6f, y + h / 2 + s, ax0 - s * 0.8f, y + h / 2, ac);
	ud_tri(ax1 - s * 0.6f, y + h / 2 - s, ax1 - s * 0.6f, y + h / 2 + s, ax1 + s * 0.8f, y + h / 2, ac);
	float cx = (ax0 + ax1) / 2;
	if (swatch != 0xFFFFFFFFu) {
		float sw = h - 10;
		rrect(144, y + 5, sw, sw, 3, UHEX(swatch, 255));
		cx += 8;
	}
	ud_text(cx, ty, 0.45f, C_TXT, UA_CENTER, value);
	if (touched(ax0 - 16, y, 32, h)) return -1;
	if (touched(ax1 - 16, y, 32, h)) return 1;
	if (touched(6, y, 308, h)) return 2;
	return 0;
}

// Navigation in Listen
static int navUpDown(int n) {
	if (s_in.down & K_DOWN) { audio_play(SFX_CLICK, 0.5f); return wrapi(s_sel + 1, n); }
	if (s_in.down & K_UP) { audio_play(SFX_CLICK, 0.5f); return wrapi(s_sel - 1, n); }
	return s_sel;
}

// ================================================================ Spielsteuerung
static void demoInit(void) {
	MatchSetup s = { s_save.map, 2, 2, 5, s_save.style[0], 0, 0 };
	game_init(&s_demo, &s);
	s_demo.cars[0].human = 0;
	s_demo.cars[0].skill = 0.95f;
	scene_set_map(s_save.map);
	scene_camera_reset(&s_demoCam, &s_demo);
}

static void matchStart(void) {
	MatchSetup s = { s_save.map, s_save.teamSize, s_save.difficulty, minuteOpts[s_save.minutesIdx],
	                 s_save.style[s_save.playerTeam], s_save.playerTeam, s_save.goalFx[s_save.playerTeam] };
	game_init(&s_game, &s);
	scene_set_map(s_save.map);
	scene_camera_reset(&s_cam, &s_game);
	go(APP_MATCH, 0);
}

static void handleEvents(const Game* g) {
	unsigned e = g->events;
	if (e & EV_GOAL) { audio_play(SFX_GOAL, 1.0f); s_flash = 1; }
	if (e & EV_BIGHIT) audio_play(SFX_BIGHIT, 1.0f);
	else if (e & EV_HIT) audio_play(SFX_HIT, clampf(g->hitStrength / 14, 0.3f, 1));
	if (e & EV_WALL) audio_play(SFX_WALL, 0.5f);
	if (e & EV_JUMP) audio_play(SFX_JUMP, 0.35f);
	if (e & EV_DODGE) audio_play(SFX_DODGE, 0.6f);
	if (e & EV_BEEP) audio_play(SFX_BEEP, 0.8f);
	if (e & EV_GO) audio_play(SFX_GO, 0.9f);
	if (e & EV_PAD) audio_play(SFX_PAD, 0.4f);
	if (e & EV_END) audio_play(SFX_END, 1.0f);
}

static void readPlayerInput(Car* c) {
	float sx = s_in.cx, sy = s_in.cy;
	if (fabsf(sx) < 0.15f) sx = 0;
	if (fabsf(sy) < 0.15f) sy = 0;
	if (s_in.held & K_DLEFT) sx = -1;
	if (s_in.held & K_DRIGHT) sx = 1;
	if (s_in.held & K_DUP) sy = 1;
	if (s_in.held & K_DDOWN) sy = -1;
	c->in.sx = clampf(sx, -1, 1);
	c->in.sy = clampf(sy, -1, 1);
	c->in.jumpPressed = (s_in.down & K_A) ? 1 : 0;
	c->in.boost = (s_in.held & K_B) ? 1 : 0;
	c->in.rollPressed = 0;
	c->in.lHeld = (s_in.held & K_L) ? 1 : 0;
	c->in.rHeld = (s_in.held & K_R) ? 1 : 0;
}

void ui_init(const char* savePath, const char* saveDir) {
	snprintf(s_savePath, sizeof s_savePath, "%s", savePath ? savePath : "");
	snprintf(s_saveDir, sizeof s_saveDir, "%s", saveDir ? saveDir : "");
	saveLoad();
	audio_set_enabled(s_save.sound);
	demoInit();
}

void ui_update(const UiInput* in, float dt) {
	s_in = *in;
	s_time += dt;
	if (s_app != s_prevApp) { s_fade = 1; s_prevApp = s_app; s_selAnim = 0; }
	s_fade = fmaxf(0, s_fade - dt * 5);
	s_flash = fmaxf(0, s_flash - dt * 2.2f);
	s_selAnim += dt;
	const float step = 1.0f / 60.0f;
	int inMatch = (s_app == APP_MATCH || s_app == APP_PAUSE || s_app == APP_RESULT);
	if (s_app == APP_MATCH) {
		if (in->down & K_START) { go(APP_PAUSE, 0); audio_play(SFX_CLICK, 0.6f); }
		readPlayerInput(&s_game.cars[0]);
		// Zeitlupe direkt nach einem Tor
		float sdt = (s_game.state == ST_GOAL && s_game.stateTimer > 2.2f) ? step * 0.35f : step;
		game_update(&s_game, sdt);
		handleEvents(&s_game);
		audio_boost(s_game.cars[0].boosting ? 1.0f : 0.0f);
		scene_camera_update(&s_cam, &s_game, step);
		if (s_game.state == ST_END) {
			int me = s_game.cars[0].team;
			s_resultWin = s_game.score[me] > s_game.score[1 - me];
			if (s_resultWin) s_save.wins++; else s_save.losses++;
			s_save.goals += s_game.cars[0].goals;
			s_mvp = 0;
			for (int i = 1; i < s_game.ncars; i++) {
				const Car* a = &s_game.cars[i]; const Car* b = &s_game.cars[s_mvp];
				if (a->goals * 3 + a->shots > b->goals * 3 + b->shots) s_mvp = i;
			}
			ui_save();
			go(APP_RESULT, 0);
		}
	} else if (s_app == APP_RESULT) {
		game_update(&s_game, step);
		scene_camera_update(&s_cam, &s_game, step);
		audio_boost(0);
	} else if (!inMatch) {
		game_update(&s_demo, step);
		scene_camera_update(&s_demoCam, &s_demo, step);
		if (s_demo.state == ST_END) demoInit();
		audio_boost(0);
	} else audio_boost(0);
}

unsigned ui_top_clear_color(void) {
	if (s_app == APP_GARAGE || s_app == APP_TITLE || s_app == APP_PROFILE) return 0x05070D;
	int inMatch = (s_app == APP_MATCH || s_app == APP_PAUSE || s_app == APP_RESULT);
	return inMatch ? s_game.map.sky : s_demo.map.sky;
}

void ui_draw_top3d(void) {
	int inMatch = (s_app == APP_MATCH || s_app == APP_PAUSE || s_app == APP_RESULT);
	if (s_app == APP_GARAGE) scene_draw_garage(&s_save.style[s_save.previewTeam], s_save.previewTeam, s_time);
	else if (s_app == APP_TITLE || s_app == APP_PROFILE) scene_draw_showroom(&s_save.style[s_save.playerTeam], s_save.playerTeam, s_time);
	else if (inMatch) scene_draw_game(&s_game, &s_cam);
	else scene_draw_game(&s_demo, &s_demoCam);
}

// ================================================================ Oberer Bildschirm: HUD
static void fmtTime(char* out, float t, int ot) {
	int s = ot ? (int)t : (int)ceilf(t);
	snprintf(out, 16, "%s%d:%02d", ot ? "+" : "", s / 60, s % 60);
}

static void scorePlate(float cx, float y, const Game* g) {
	char tb[16];
	fmtTime(tb, g->timeLeft, g->overtime);
	// Teamplatten (schraeg) + Zeit in der Mitte
	ud_rect(cx - 98, y + 3, 196, 30, UC(0, 0, 0, 90));
	slantGrad(cx - 96, y, 58, 30, 8, UHEX(0x1E4FD8, 245), C_BLUE);
	slantGrad(cx + 38, y, 58, 30, -8, C_ORANGE, UHEX(0xD8601E, 245));
	rrect(cx - 38, y - 2, 76, 34, 6, UC(8, 12, 28, 235));
	textBold(cx - 64, y + 2, 0.85f, C_TXT, UA_CENTER, "");
	textf(cx - 65, y + 2, 0.85f, C_TXT, UA_CENTER, "%d", g->score[0]);
	textf(cx - 64.2f, y + 2, 0.85f, C_TXT, UA_CENTER, "%d", g->score[0]);
	textf(cx + 65, y + 2, 0.85f, C_TXT, UA_CENTER, "%d", g->score[1]);
	textf(cx + 65.8f, y + 2, 0.85f, C_TXT, UA_CENTER, "%d", g->score[1]);
	ud_text(cx, y + 5, 0.66f, g->overtime ? C_GOLD : C_TXT, UA_CENTER, tb);
	if (g->overtime) { rrect(cx - 50, y + 34, 100, 15, 7, UALPHA(C_GOLD, 230)); ud_text(cx, y + 34, 0.4f, C_BG0, UA_CENTER, "VERLAENGERUNG"); }
}

static void boostGauge(float cx, float cy, float boost) {
	ud_circle(cx, cy, 31, UC(0, 0, 0, 90));
	ud_circle(cx, cy, 29, UC(8, 12, 28, 220));
	int segs = 28, on = (int)(boost / 100.0f * segs + 0.5f);
	for (int i = 0; i < segs; i++) {
		float a = PI * 0.75f + i * (PI * 1.5f) / (segs - 1);
		ucol c = i < on ? (boost > 99 ? C_GOLD : mixc(UHEX(0xFF7A1A, 255), C_GOLD, (float)i / segs)) : UC(46, 54, 90, 255);
		ud_line(cx + cosf(a) * 20, cy + sinf(a) * 20, cx + cosf(a) * 27, cy + sinf(a) * 27, 3.2f, c);
	}
	textf(cx, cy - 13, 0.75f, C_TXT, UA_CENTER, "%d", (int)boost);
	ud_text(cx, cy + 9, 0.32f, C_MUTED, UA_CENTER, "BOOST");
}

static void drawMatchTop(const Game* g) {
	scorePlate(200, 6, g);
	// Namensschild ueber dem eigenen Auto
	const Car* me = &g->cars[0];
	float px, py;
	if (g->state != ST_END && g->state != ST_GOAL && scene_project(&s_cam, v3(me->pos.x, me->pos.y + 1.4f, 0), &px, &py) && py > 20) {
		ucol tc = me->team ? C_ORANGE : C_BLUE;
		float w = ud_text_w(0.38f, s_save.name) + 12;
		rrect(px - w / 2, py - 20, w, 14, 7, UALPHA(tc, 220));
		ud_text(px, py - 20, 0.38f, C_TXT, UA_CENTER, s_save.name);
		ud_tri(px - 4, py - 6, px + 4, py - 6, px, py - 1, UALPHA(tc, 220));
	}
	if (g->state == ST_COUNTDOWN) {
		int n = (int)ceilf(g->stateTimer);
		float k = g->stateTimer - floorf(g->stateTimer);
		char b[4]; snprintf(b, 4, "%d", n);
		float r = 34 + k * 14;
		ud_circle(200, 118, r + 4, UALPHA(C_ACC, (int)(120 * k)));
		ud_circle(200, 118, r, UC(8, 12, 28, 200));
		textBold(200, 118 - 26 - k * 6, 1.7f + k * 0.5f, C_TXT, UA_CENTER, b);
	} else if (g->state == ST_PLAY && g->stateTimer > 0 && g->stateTimer < 0.7f) {
		float a = 1 - g->stateTimer / 0.7f;
		slant(110, 92, 180, 52, 14, UALPHA(C_ACC, (int)(200 * a)));
		textBold(200, 96, 1.5f, UALPHA(C_BG0, (int)(255 * a)), UA_CENTER, "LOS!");
	} else if (g->state == ST_GOAL) {
		ucol c = g->lastGoalTeam == 0 ? C_BLUE : C_ORANGE;
		float k = 3.0f - g->stateTimer;
		float sc = k < 0.25f ? 1.0f + (0.25f - k) * 3 : 1.0f;
		float bw = 400 * fminf(1, k * 4);
		slantGrad(200 - bw / 2, 72, bw, 66, 16, UALPHA(c, 230), UALPHA(mixc(c, UC(0, 0, 0, 255), 0.4f), 230));
		textBold(200, 76 - (sc - 1) * 20, 1.9f * sc, C_TXT, UA_CENTER, "TOR!");
		const Car* scr = g->ball.lastTouch >= 0 ? &g->cars[g->ball.lastTouch] : NULL;
		char who[64];
		if (scr && scr->team == g->lastGoalTeam) snprintf(who, sizeof who, "%s trifft!", scr->human ? s_save.name : (scr->team == g->cars[0].team ? "Mitspieler" : "Gegner"));
		else snprintf(who, sizeof who, "Eigentor!");
		ud_text(200, 142, 0.55f, C_TXT, UA_CENTER, who);
		if (g->goalShot > 0) {
			static const char* names[5] = { "", "PURPLE SHOT TOR!", "GOLD SHOT TOR!", "KRITISCHES TOR!", "PINCH TOR!" };
			static const unsigned cols[5] = { 0, 0xC77DFF, 0xFFC93C, 0xFF6A4A, 0x7FF4FF };
			float w = 190;
			rrect(200 - w / 2, 164, w, 24, 12, UC(8, 12, 28, 220));
			textBold(200, 166, 0.6f, UHEX(cols[g->goalShot % 5], 255), UA_CENTER, names[g->goalShot % 5]);
		}
	}
	boostGauge(362, 202, me->boost);
}

void ui_draw_top2d(void) {
	if (s_app == APP_MATCH || s_app == APP_PAUSE) drawMatchTop(&s_game);
	else if (s_app == APP_RESULT) {
		scorePlate(200, 6, &s_game);
		ucol c = s_resultWin ? C_GOLD : UC(200, 208, 230, 255);
		slantGrad(40, 66, 320, 62, 16, UALPHA(s_resultWin ? UHEX(0x7A5A10, 255) : UHEX(0x30364A, 255), 230), UALPHA(C_BG0, 230));
		textBold(200, 70, 1.8f, c, UA_CENTER, s_resultWin ? "SIEG!" : "NIEDERLAGE");
		drawPlayerCard(95, 160, 210, 54, s_game.cars[0].team);
	} else if (s_app == APP_GARAGE) {
		const CarStyle* st = &s_save.style[s_save.previewTeam];
		ucol tc = s_save.previewTeam ? C_ORANGE : C_BLUE;
		slantGrad(-10, 186, 250, 44, 12, UALPHA(C_BG0, 235), UALPHA(C_BG0, 120));
		ud_rect(0, 186, 6, 44, tc);
		textBold(16, 188, 0.85f, C_TXT, UA_LEFT, bodyNames[st->body]);
		textf(17, 213, 0.42f, C_MUTED, UA_LEFT, "%s  |  Team %s", bodyDesc[st->body], s_save.previewTeam ? "Orange" : "Blau");
		textBold(14, 8, 0.6f, C_TXT, UA_LEFT, "GARAGE");
		ud_rect(14, 30, 60, 3, C_ACC);
	} else if (s_app == APP_TITLE) {
		// Logo
		float wob = sinf(s_time * 1.6f) * 1.5f;
		textBold(16, 10 + wob, 1.25f, C_TXT, UA_LEFT, "NITROKICK");
		slantGrad(16, 50 + wob, 190, 5, 4, C_ACC, C_ACC2);
		ud_text(18, 58 + wob, 0.42f, C_MUTED, UA_LEFT, "3D-AUTOFUSSBALL");
		drawPlayerCard(12, 176, 220, 52, s_save.playerTeam);
	} else if (s_app == APP_PROFILE) {
		textBold(14, 8, 0.6f, C_TXT, UA_LEFT, "PROFIL");
		ud_rect(14, 30, 60, 3, C_ACC);
		drawPlayerCard(20, 150, 300, 70, s_save.playerTeam);
	} else {
		// Arena-Vorschau (Spiel einrichten / Steuerung)
		const MapDef* m = &g_maps[s_save.map];
		slantGrad(-10, 186, 290, 44, 12, UALPHA(C_BG0, 235), UALPHA(C_BG0, 110));
		ud_rect(0, 186, 6, 44, C_ACC);
		textf(16, 189, 0.4f, C_ACC, UA_LEFT, "ARENA %d/%d", s_save.map + 1, NUM_MAPS);
		textBold(16, 201, 0.7f, C_TXT, UA_LEFT, m->name);
		textf(150, 206, 0.4f, C_MUTED, UA_LEFT, "%s", m->desc);
	}
	if (s_flash > 0 && (s_app == APP_MATCH)) ud_rect(0, 0, 400, 240, UC(255, 255, 255, (int)(170 * s_flash * s_flash)));
	if (s_fade > 0) ud_rect(0, 0, 400, 240, UC(5, 7, 16, (int)(255 * s_fade)));
}

// ================================================================ Unterer Bildschirm: Spiel
static void drawMinimap(const Game* g, float x, float y, float w, float h) {
	rrect(x, y, w, h, 8, UC(10, 15, 34, 235));
	float W = g->map.W + g->map.GD, H = g->map.H;
	float pad = 6, sx = (w - 2 * pad) / (2 * W), sy = (h - 2 * pad) / H;
	float ox = x + pad + W * sx, oy = y + h - pad;
	// Arenaumriss aus den Kollisionssegmenten
	for (int i = 0; i < g->nsegs; i++) {
		const Seg* s = &g->segs[i];
		float mx = 0.5f * (s->a.x + s->b.x);
		ucol c = fabsf(mx) > g->map.W + 0.1f ? (mx < 0 ? C_BLUE_L : C_ORANGE_L) : UC(90, 112, 170, 255);
		ud_line(ox + s->a.x * sx, oy - s->a.y * sy, ox + s->b.x * sx, oy - s->b.y * sy, 1.5f, c);
	}
	ud_line(ox, oy, ox, oy - H * sy, 1, UC(90, 112, 170, 90));
	for (int i = 0; i < g->ncars; i++) {
		const Car* c = &g->cars[i];
		float px = ox + c->pos.x * sx, py = oy - c->pos.y * sy;
		ucol col = c->team == 0 ? C_BLUE_L : C_ORANGE_L;
		if (c->human) ud_circle(px, py, 6.5f, UALPHA(C_TXT, (int)(120 + 120 * pulse())));
		ud_circle(px, py, 4.5f, col);
	}
	if (!g->ball.hidden) {
		float px = ox + g->ball.pos.x * sx, py = oy - g->ball.pos.y * sy;
		ud_circle(px, py, 4, C_TXT);
		ud_circle(px, py, 2, UC(40, 44, 60, 255));
	}
}

static void drawMatchBottom(const Game* g) {
	bottomBg();
	char tb[16];
	fmtTime(tb, g->timeLeft, g->overtime);
	// Anzeigetafel
	ud_rect(10, 12, 300, 52, UC(0, 0, 0, 90));
	slantGrad(8, 8, 110, 52, 12, UHEX(0x1E4FD8, 255), C_BLUE);
	slantGrad(202, 8, 110, 52, -12, C_ORANGE, UHEX(0xD8601E, 255));
	rrect(110, 6, 100, 56, 10, UC(8, 12, 28, 245));
	textf(62, 12, 1.3f, C_TXT, UA_CENTER, "%d", g->score[0]);
	textf(63, 12, 1.3f, C_TXT, UA_CENTER, "%d", g->score[0]);
	textf(258, 12, 1.3f, C_TXT, UA_CENTER, "%d", g->score[1]);
	textf(259, 12, 1.3f, C_TXT, UA_CENTER, "%d", g->score[1]);
	textBold(160, 12, 0.8f, g->overtime ? C_GOLD : C_TXT, UA_CENTER, tb);
	ud_text(160, 42, 0.38f, C_MUTED, UA_CENTER, g->map.name);
	drawMinimap(g, 8, 70, 304, 100);
	// Boost-Leiste in Segmenten
	const Car* me = &g->cars[0];
	rrect(8, 176, 232, 24, 6, UC(10, 15, 34, 235));
	int segs = 10, on = (int)(me->boost / 10.0f + 0.5f);
	for (int i = 0; i < segs; i++) {
		float sx0 = 12 + i * 22.4f;
		ucol c = i < on ? mixc(UHEX(0xFF7A1A, 255), C_GOLD, (float)i / segs) : UC(36, 44, 80, 255);
		slant(sx0, 180, 19, 16, 4, c);
	}
	textBold(276, 179, 0.5f, C_TXT, UA_CENTER, "BOOST");
	// Pause
	int p = button(248, 206, 64, 28, "", 0, C_ACC);
	icPause(280, 220, 14, C_TXT);
	if (p) { go(APP_PAUSE, 0); audio_play(SFX_CLICK, 0.6f); }
	ud_text(10, 206, 0.36f, C_MUTED, UA_LEFT, "A Sprung/Flip   B Boost");
	ud_text(10, 220, 0.36f, C_MUTED, UA_LEFT, "L/R tippen: Wende   halten: Air Roll");
}

// ================================================================ Menues
static void doTitle(void) {
	bottomBg();
	// Raster: 0 | 1 2 | 3 4 5
	static const int row[6] = { 0, 1, 1, 2, 2, 2 };
	int r = row[s_sel];
	if (s_in.down & K_DOWN) { s_sel = r == 0 ? 1 : (r == 1 ? s_sel + 2 : s_sel); audio_play(SFX_CLICK, 0.5f); }
	if (s_in.down & K_UP) { s_sel = r == 2 ? (s_sel == 3 ? 1 : 2) : 0; audio_play(SFX_CLICK, 0.5f); }
	if (s_in.down & K_RIGHT) { if ((r == 1 && s_sel < 2) || (r == 2 && s_sel < 5)) { s_sel++; audio_play(SFX_CLICK, 0.5f); } }
	if (s_in.down & K_LEFT) { if ((r == 1 && s_sel > 1) || (r == 2 && s_sel > 3)) { s_sel--; audio_play(SFX_CLICK, 0.5f); } }
	if (s_sel > 5) s_sel = 5;
	int act = (s_in.down & K_A) ? s_sel : -1;
	char sub[64];
	snprintf(sub, sizeof sub, "%dv%d  |  %s  |  %s", s_save.teamSize, s_save.teamSize, diffNames[s_save.difficulty], g_maps[s_save.map].name);
	if (tile(8, 10, 304, 72, "SPIELEN", sub, icPlay2, s_sel == 0, C_GREEN)) { s_sel = 0; act = 0; }
	if (tile(8, 90, 150, 60, "GARAGE", bodyNames[s_save.style[s_save.playerTeam].body], icCar, s_sel == 1, C_ACC)) { s_sel = 1; act = 1; }
	if (tile(162, 90, 150, 60, "PROFIL", s_save.name, icUser2, s_sel == 2, C_ACC2)) { s_sel = 2; act = 2; }
	if (tile(8, 158, 98, 44, "Steuerung", NULL, icPad, s_sel == 3, UHEX(0x8E5CFF, 255))) { s_sel = 3; act = 3; }
	if (tile(111, 158, 98, 44, s_save.sound ? "Ton an" : "Ton aus", NULL, s_save.sound ? icSoundOn : icSoundOff, s_sel == 4, UHEX(0x8E5CFF, 255))) { s_sel = 4; act = 4; }
	if (tile(214, 158, 98, 44, "Beenden", NULL, icPower, s_sel == 5, UHEX(0xE53935, 255))) { s_sel = 5; act = 5; }
	textf(160, 212, 0.38f, C_MUTED, UA_CENTER, "Siege %lu   |   Niederlagen %lu   |   Tore %lu",
	      (unsigned long)s_save.wins, (unsigned long)s_save.losses, (unsigned long)s_save.goals);
	ud_text(160, 226, 0.32f, UC(90, 104, 150, 255), UA_CENTER, "NitroKick v2.0");
	if (act >= 0) audio_play(SFX_CLICK, 0.7f);
	switch (act) {
	case 0: go(APP_SETUP, 5); break;
	case 1: go(APP_GARAGE, 0); break;
	case 2: go(APP_PROFILE, 0); break;
	case 3: go(APP_HELP, 0); break;
	case 4: s_save.sound = !s_save.sound; audio_set_enabled(s_save.sound); ui_save(); break;
	case 5: s_quit = 1; break;
	}
}

static void doSetup(void) {
	bottomBg();
	header("SPIEL EINRICHTEN", "B  Zurueck");
	s_sel = navUpDown(6);
	static const char* modes[3] = { "1 gegen 1", "2 gegen 2", "3 gegen 3" };
	static const char* times[3] = { "2 Min", "3 Min", "5 Min" };
	static const char* teams[2] = { "Blau", "Orange" };
	static const char* labels[5] = { "Modus", "Gegner", "Arena", "Spielzeit", "Dein Team" };
	int change = 0;
	if (s_sel < 5) { if (s_in.down & K_LEFT) change = -1; if (s_in.down & K_RIGHT) change = 1; }
	for (int i = 0; i < 5; i++) {
		float y = 40 + i * 29;
		int selr = s_sel == i;
		if (selr) { rrect(4, y - 2, 312, 27, 7, UC(30, 46, 96, 200)); ud_rect(4, y + 2, 3, 19, C_ACC); }
		ud_text(14, y + 4, 0.43f, selr ? C_TXT : C_MUTED, UA_LEFT, labels[i]);
		int hit = -1;
		switch (i) {
		case 0: hit = chips(92, y, 220, 23, modes, 3, s_save.teamSize - 1, selr, C_ACC); if (hit >= 0) s_save.teamSize = hit + 1; break;
		case 1: hit = chips(92, y, 220, 23, diffNames, 3, s_save.difficulty, selr, UHEX(0x8E5CFF, 255)); if (hit >= 0) s_save.difficulty = hit; break;
		case 2: {
			// Arena-Karussell
			const MapDef* m = &g_maps[s_save.map];
			rrect(92, y, 220, 23, 11, selr ? C_PANEL2 : UC(16, 22, 48, 255));
			ud_grad(118, y + 4, 22, 15, UHEX(m->sky, 255), UHEX(m->sky, 255), UHEX(m->floorA, 255), UHEX(m->floorA, 255));
			ud_text(212, y + 3, 0.45f, C_TXT, UA_CENTER, m->name);
			ud_circle(103, y + 11.5f, 8, selr ? C_ACC : UC(40, 52, 96, 255));
			ud_circle(301, y + 11.5f, 8, selr ? C_ACC : UC(40, 52, 96, 255));
			ud_tri(106, y + 7.5f, 106, y + 15.5f, 99.5f, y + 11.5f, selr ? C_BG0 : C_MUTED);
			ud_tri(298, y + 7.5f, 298, y + 15.5f, 304.5f, y + 11.5f, selr ? C_BG0 : C_MUTED);
			if (touched(90, y, 26, 23)) { s_sel = 2; change = -1; }
			else if (touched(288, y, 26, 23)) { s_sel = 2; change = 1; }
		} break;
		case 3: hit = chips(92, y, 220, 23, times, 3, s_save.minutesIdx, selr, C_GOLD); if (hit >= 0) s_save.minutesIdx = hit; break;
		case 4: hit = chips(92, y, 220, 23, teams, 2, s_save.playerTeam, selr, s_save.playerTeam ? C_ORANGE : C_BLUE); if (hit >= 0) s_save.playerTeam = hit; break;
		}
		if (hit >= 0) { s_sel = i; audio_play(SFX_CLICK, 0.6f); }
	}
	if (change) {
		audio_play(SFX_CLICK, 0.6f);
		switch (s_sel) {
		case 0: s_save.teamSize = wrapi(s_save.teamSize - 1 + change, 3) + 1; break;
		case 1: s_save.difficulty = wrapi(s_save.difficulty + change, 3); break;
		case 2: s_save.map = wrapi(s_save.map + change, NUM_MAPS); demoInit(); break;
		case 3: s_save.minutesIdx = wrapi(s_save.minutesIdx + change, 3); break;
		case 4: s_save.playerTeam = !s_save.playerTeam; break;
		}
	}
	if (scene_current_map() != s_save.map) demoInit();
	int goNow = tile(122, 188, 190, 46, "LOS GEHT'S!", NULL, icPlay2, s_sel == 5, C_GREEN);
	int back = button(8, 194, 104, 36, "Zurueck", 0, C_MUTED);
	if (((s_in.down & K_A) && s_sel == 5) || (s_in.down & K_START)) goNow = 1;
	if (s_in.down & K_B) back = 1;
	if (goNow) { audio_play(SFX_GO, 0.7f); ui_save(); matchStart(); }
	else if (back) { audio_play(SFX_CLICK, 0.6f); ui_save(); go(APP_TITLE, 0); }
}

static void doGarage(void) {
	bottomBg();
	header("GARAGE", "B  Fertig");
	CarStyle* st = &s_save.style[s_save.previewTeam];
	unsigned paintCol = s_save.previewTeam ? g_paintOrange[st->paint] : g_paintBlue[st->paint];
	s_sel = navUpDown(8);
	// Zeile 0: Team-Kombi
	static const char* teams[2] = { "Kombi Blau", "Kombi Orange" };
	int sel0 = s_sel == 0;
	if (sel0) { rrect(4, 36, 312, 24, 7, UC(30, 46, 96, 200)); ud_rect(4, 40, 3, 16, C_ACC); }
	int hit = chips(8, 37, 304, 22, teams, 2, s_save.previewTeam, sel0, s_save.previewTeam ? C_ORANGE : C_BLUE);
	if (hit >= 0 && hit != s_save.previewTeam) { s_save.previewTeam = hit; s_sel = 0; audio_play(SFX_CLICK, 0.6f); }
	char v[7][32];
	snprintf(v[0], 32, "%s", bodyNames[st->body]);
	snprintf(v[1], 32, "Ton %d", st->paint + 1);
	snprintf(v[2], 32, "Farbe %d", st->accent + 1);
	snprintf(v[3], 32, "%s", wheelNames[st->wheel]);
	snprintf(v[4], 32, "%s", topperNames[st->topper]);
	snprintf(v[5], 32, "Farbe %d", st->trail + 1);
	snprintf(v[6], 32, "%s", goalFxNames[s_save.goalFx[s_save.previewTeam] % NUM_GOALFX]);
	static const char* lab[7] = { "Karosserie", "Lack", "Akzent", "Felgen", "Aufsatz", "Boost", "Torjubel" };
	unsigned sw[7] = { 0xFFFFFFFFu, paintCol, g_accentColors[st->accent], g_rimColors[st->wheel], 0xFFFFFFFFu, g_trailColors[st->trail], 0xFFFFFFFFu };
	int change = 0, row = s_sel;
	if (s_in.down & K_LEFT) change = -1;
	if (s_in.down & K_RIGHT) change = 1;
	s_rowH = 22;
	for (int i = 0; i < 7; i++) {
		int r = optionRow(64 + i * 24.0f, lab[i], v[i], sw[i], s_sel == i + 1);
		if (r == -1 || r == 1) { s_sel = i + 1; row = i + 1; change = r; }
		else if (r == 2) s_sel = i + 1;
	}
	s_rowH = 24;
	if (change) {
		audio_play(SFX_CLICK, 0.6f);
		switch (row) {
		case 0: s_save.previewTeam = !s_save.previewTeam; break;
		case 1: st->body = wrapi(st->body + change, NUM_BODIES); break;
		case 2: st->paint = wrapi(st->paint + change, NUM_PAINTS); break;
		case 3: st->accent = wrapi(st->accent + change, NUM_ACCENTS); break;
		case 4: st->wheel = wrapi(st->wheel + change, NUM_WHEELS); break;
		case 5: st->topper = wrapi(st->topper + change, NUM_TOPPERS); break;
		case 6: st->trail = wrapi(st->trail + change, NUM_TRAILS); break;
		case 7: s_save.goalFx[s_save.previewTeam] = wrapi(s_save.goalFx[s_save.previewTeam] + change, NUM_GOALFX); break;
		}
	}
	if ((s_in.down & (K_B | K_START)) || touched(250, 2, 70, 30)) { audio_play(SFX_CLICK, 0.6f); ui_save(); demoInit(); go(APP_TITLE, 1); }
}

static void doProfile(void) {
	bottomBg();
	header("PROFIL", "B  Fertig");
	s_sel = navUpDown(5);
	char v[5][40];
	snprintf(v[0], 40, "%s", s_save.name);
	snprintf(v[1], 40, "%s", avatarNames[s_save.avatar]);
	snprintf(v[2], 40, "Farbe %d", s_save.avatarColor + 1);
	snprintf(v[3], 40, "%s", bannerNames[s_save.bannerPattern]);
	snprintf(v[4], 40, "%s", bannerColNames[s_save.bannerColor]);
	static const char* lab[5] = { "Name", "Profilbild", "Bildfarbe", "Banner", "Bannerfarbe" };
	unsigned sw[5] = { 0xFFFFFFFFu, 0xFFFFFFFFu, g_accentColors[s_save.avatarColor], 0xFFFFFFFFu, bannerCols[s_save.bannerColor][1] };
	int change = 0, row = s_sel;
	if (s_in.down & K_LEFT) change = -1;
	if (s_in.down & K_RIGHT) change = 1;
	if ((s_in.down & K_A) && s_sel == 0) s_wantKb = 1;
	s_rowH = 26;
	for (int i = 0; i < 5; i++) {
		float y = 40 + i * 30.0f;
		int r = optionRow(y, lab[i], v[i], sw[i], s_sel == i);
		if (r == -1 || r == 1) { s_sel = i; row = i; change = r; if (i == 0) s_wantKb = 1; }
		else if (r == 2) { s_sel = i; if (i == 0) s_wantKb = 1; }
	}
	s_rowH = 24;
	// Mini-Vorschau
	drawBanner(8, 194, 200, 38, s_save.bannerPattern, s_save.bannerColor);
	drawAvatar(28, 213, 14, s_save.avatar, s_save.avatarColor);
	textBold(50, 205, 0.5f, C_TXT, UA_LEFT, s_save.name);
	if (s_sel == 0) ud_text(262, 200, 0.38f, C_MUTED, UA_CENTER, "A: Name aendern");
	if (change && row > 0) {
		audio_play(SFX_CLICK, 0.6f);
		switch (row) {
		case 1: s_save.avatar = wrapi(s_save.avatar + change, NUM_AVATARS); break;
		case 2: s_save.avatarColor = wrapi(s_save.avatarColor + change, NUM_ACCENTS); break;
		case 3: s_save.bannerPattern = wrapi(s_save.bannerPattern + change, NUM_BANNERS); break;
		case 4: s_save.bannerColor = wrapi(s_save.bannerColor + change, NUM_BANNER_COLORS); break;
		}
	}
	int back = button(216, 210, 96, 24, "Fertig", 0, C_ACC);
	if (s_in.down & (K_B | K_START)) back = 1;
	if (back) { audio_play(SFX_CLICK, 0.6f); ui_save(); go(APP_TITLE, 2); }
}

static void doHelp(void) {
	bottomBg();
	header("STEUERUNG", "B  Zurueck");
	struct { const char* key; ucol col; const char* text; } rows[] = {
		{ "Pad", UC(70, 90, 150, 255), "Fahren / in der Luft: Nase zeigt zum Stick" },
		{ "A", UC(43, 170, 90, 255), "Springen, nochmal = Doppelsprung / Flip" },
		{ "B", UC(220, 60, 60, 255), "Boost (laedt am Boden automatisch)" },
		{ "L R", UC(110, 110, 140, 255), "tippen: 180-Grad-Wende, halten: Air Roll" },
		{ "Start", UC(110, 110, 140, 255), "Pause" },
	};
	for (int i = 0; i < 5; i++) {
		float y = 40 + i * 22;
		keyGlyph(26, y + 9, rows[i].key, rows[i].col);
		ud_text(48, y + 1, 0.42f, C_TXT, UA_LEFT, rows[i].text);
	}
	ud_rect(8, 152, 304, 1, UC(70, 92, 150, 120));
	textBold(10, 156, 0.45f, C_GOLD, UA_LEFT, "SPEZIALSCHUESSE");
	struct { unsigned c; const char* t; } sp[] = {
		{ 0xC77DFF, "Purple: springen, Unterboden am Ball" },
		{ 0xFFC93C, "Gold: springen, Heck am Ball" },
		{ 0xFF6A4A, "Kritisch: Flip trifft sofort mit Front" },
		{ 0x7FF4FF, "Pinch: Ball in Wand/Boden einklemmen" },
	};
	for (int i = 0; i < 4; i++) {
		float y = 176 + i * 15;
		ud_circle(16, y + 7, 4.5f, UHEX(sp[i].c, 255));
		ud_text(26, y, 0.38f, C_TXT, UA_LEFT, sp[i].t);
	}
	if (s_in.down & (K_B | K_A | K_START)) { audio_play(SFX_CLICK, 0.6f); go(APP_TITLE, 3); }
}

static void doPause(void) {
	drawMatchBottom(&s_game);
	ud_rect(0, 0, 320, 240, UC(4, 6, 16, 200));
	rrect(40, 22, 240, 200, 12, UC(14, 20, 44, 250));
	rframe(40, 22, 240, 200, 12, 1, UC(70, 92, 150, 200));
	rrect(40, 22, 240, 200, 12, UC(14, 20, 44, 250));
	textBold(160, 32, 0.9f, C_TXT, UA_CENTER, "PAUSE");
	slantGrad(110, 64, 100, 3, 2, C_ACC, C_ACC2);
	static const char* items[3] = { "Weiterspielen", "Neu starten", "Aufgeben" };
	static const unsigned cols[3] = { 0x2BD67B, 0x29E6FF, 0xE53935 };
	s_sel = navUpDown(3);
	int act = (s_in.down & K_A) ? s_sel : -1;
	if (s_in.down & (K_START | K_B)) act = 0;
	for (int i = 0; i < 3; i++)
		if (button(62, 78 + i * 46, 196, 38, items[i], s_sel == i, UHEX(cols[i], 255))) act = i;
	if (act >= 0) audio_play(SFX_CLICK, 0.7f);
	if (act == 0) go(APP_MATCH, 0);
	else if (act == 1) matchStart();
	else if (act == 2) { s_save.losses++; ui_save(); demoInit(); go(APP_TITLE, 0); }
}

static void doResult(void) {
	bottomBg();
	const Game* g = &s_game;
	header(s_resultWin ? "SIEG!" : "NIEDERLAGE", NULL);
	// Ergebnis
	slantGrad(8, 40, 100, 40, 10, UHEX(0x1E4FD8, 255), C_BLUE);
	slantGrad(212, 40, 100, 40, -10, C_ORANGE, UHEX(0xD8601E, 255));
	rrect(118, 38, 84, 44, 8, UC(8, 12, 28, 245));
	textf(58, 44, 1.0f, C_TXT, UA_CENTER, "%d", g->score[0]);
	textf(262, 44, 1.0f, C_TXT, UA_CENTER, "%d", g->score[1]);
	ud_text(160, 46, 0.5f, C_MUTED, UA_CENTER, "ENDSTAND");
	// Spielerliste
	ud_text(14, 88, 0.36f, C_MUTED, UA_LEFT, "SPIELER");
	ud_text(214, 88, 0.36f, C_MUTED, UA_CENTER, "TORE");
	ud_text(270, 88, 0.36f, C_MUTED, UA_CENTER, "SCHUESSE");
	for (int i = 0; i < g->ncars && i < 6; i++) {
		const Car* c = &g->cars[i];
		float y = 102 + i * 15;
		rrect(8, y, 304, 13, 4, c->human ? UC(40, 62, 120, 230) : UC(18, 25, 54, 200));
		ud_rect(8, y, 4, 13, c->team == 0 ? C_BLUE : C_ORANGE);
		ud_text(18, y - 1, 0.38f, C_TXT, UA_LEFT, c->human ? s_save.name : (c->team == g->cars[0].team ? "Mitspieler (Bot)" : "Gegner (Bot)"));
		if (i == s_mvp) { icStar(160, y + 6.5f, 6, C_GOLD); ud_text(170, y - 1, 0.34f, C_GOLD, UA_LEFT, "MVP"); }
		textf(214, y - 1, 0.38f, C_TXT, UA_CENTER, "%d", c->goals);
		textf(270, y - 1, 0.38f, C_TXT, UA_CENTER, "%d", c->shots);
	}
	if (s_in.down & (K_LEFT | K_UP)) s_sel = 0;
	if (s_in.down & (K_RIGHT | K_DOWN)) s_sel = 1;
	int act = (s_in.down & K_A) ? s_sel : -1;
	if (tile(8, 196, 150, 38, "REVANCHE", NULL, icPlay2, s_sel == 0, C_GREEN)) act = 0;
	if (button(162, 196, 150, 38, "Hauptmenue", s_sel == 1, C_ACC)) act = 1;
	if (act >= 0) audio_play(SFX_CLICK, 0.7f);
	if (act == 0) matchStart();
	else if (act == 1) { demoInit(); go(APP_TITLE, 0); }
}

void ui_draw_bottom(void) {
	switch (s_app) {
	case APP_TITLE: doTitle(); break;
	case APP_SETUP: doSetup(); break;
	case APP_GARAGE: doGarage(); break;
	case APP_HELP: doHelp(); break;
	case APP_MATCH: drawMatchBottom(&s_game); break;
	case APP_PAUSE: doPause(); break;
	case APP_RESULT: doResult(); break;
	case APP_PROFILE: doProfile(); break;
	}
	if (s_fade > 0) ud_rect(0, 0, 320, 240, UC(5, 7, 16, (int)(255 * s_fade)));
	memset(&s_in, 0, sizeof(s_in)); // Eingaben nur einmal auswerten
}

int ui_want_quit(void) { return s_quit; }
int ui_want_keyboard(void) { int k = s_wantKb; s_wantKb = 0; return k; }
const char* ui_player_name(void) { return s_save.name; }
void ui_set_player_name(const char* name) { if (name && name[0]) { snprintf(s_save.name, sizeof s_save.name, "%s", name); ui_save(); } }

// Fuer PC-Screenshots: bestimmten Bildschirm mit Beispielzustand anzeigen
void ui_debug_screen(int screen, float t) {
	s_time = t; s_fade = 0; s_flash = 0;
	s_prevApp = screen;
	s_app = screen;
	if (screen == APP_MATCH || screen == APP_PAUSE || screen == APP_RESULT) {
		if (s_game.ncars == 0) {
			matchStart();
			s_app = screen; s_prevApp = screen;
		}
	}
}

// Nur fuer PC-Tests: Spiel weiterlaufen lassen
void ui_debug_step_match(int frames) {
	for (int i = 0; i < frames; i++) {
		game_update(&s_game, 1.0f / 60);
		scene_camera_update(&s_cam, &s_game, 1.0f / 60);
	}
}
void ui_debug_set_result(int win) {
	s_resultWin = win; s_mvp = 0;
	s_game.score[0] = win ? 5 : 2; s_game.score[1] = win ? 3 : 4;
	s_game.cars[0].goals = 3; s_game.cars[0].shots = 7;
}
void ui_debug_force_goal(int team, int shot) {
	s_game.state = ST_GOAL; s_game.stateTimer = 2.4f; s_game.lastGoalTeam = team; s_game.goalShot = shot;
	s_game.ball.lastTouch = 0;
}
