// UMBRA - Schatten von Veyra: 3D-Action-Adventure fuer den (New) Nintendo 3DS / 2DS
#include <3ds.h>
#include <citro3d.h>
#include <citro2d.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "game.h"
#include "render.h"
#include "story.h"
#include "audio.h"
#include "tex.h"
#include "gfx.h"

void gfx3ds_init(void);
void gfx3ds_exit(void);
void gfx3ds_frame(void);

#define DISPLAY_TRANSFER_FLAGS \
	(GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
	 GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
	 GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

#define SAVE_DIR "sdmc:/3ds/Umbra"
#define SAVE_PATH SAVE_DIR "/save.bin"
#define CFG_PATH SAVE_DIR "/config.bin"

// ---------------------------------------------------------------- Speichern
static int s_hasSave = 0, s_sound = 1;
static void saveWrite(void) {
	mkdir("sdmc:/3ds", 0777);
	mkdir(SAVE_DIR, 0777);
	FILE* f = fopen(SAVE_PATH, "wb");
	if (!f) return;
	fwrite(&g.sv, sizeof(g.sv), 1, f);
	fclose(f);
	s_hasSave = 1;
}
static int saveRead(SaveData* out) {
	FILE* f = fopen(SAVE_PATH, "rb");
	if (!f) return 0;
	size_t n = fread(out, 1, sizeof(*out), f);
	fclose(f);
	return n == sizeof(*out) && out->magic == SAVE_MAGIC;
}
static void cfgWrite(void) {
	mkdir("sdmc:/3ds", 0777); mkdir(SAVE_DIR, 0777);
	FILE* f = fopen(CFG_PATH, "wb"); if (!f) return;
	fputc(s_sound, f); fclose(f);
}
static void cfgRead(void) { FILE* f = fopen(CFG_PATH, "rb"); if (!f) return; int c = fgetc(f); if (c == 0 || c == 1) s_sound = c; fclose(f); }

// ---------------------------------------------------------------- 2D-Helfer
static C2D_TextBuf s_tbuf;
static touchPosition s_touch;
static int s_touchDown;

#define RGBA(r, g, b, a) C2D_Color32(r, g, b, a)
#define WHITE RGBA(235, 230, 220, 255)
#define GOLD RGBA(230, 190, 100, 255)
#define DIM RGBA(150, 140, 160, 255)
#define RED RGBA(170, 30, 30, 255)
#define PANEL RGBA(14, 10, 20, 210)
#define ACCENT RGBA(120, 70, 170, 255)

static void text(float x, float y, float size, u32 color, u32 align, const char* fmt, ...) {
	char buf[256];
	va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
	C2D_Text t;
	C2D_TextParse(&t, s_tbuf, buf);
	C2D_TextOptimize(&t);
	C2D_DrawText(&t, C2D_WithColor | align, x, y, 0.5f, size, size, color);
}
static void textW(float x, float y, float size, u32 color, float width, const char* s) {
	C2D_Text t;
	C2D_TextParse(&t, s_tbuf, s);
	C2D_TextOptimize(&t);
	C2D_DrawText(&t, C2D_WithColor | C2D_WordWrap, x, y, 0.5f, size, size, color, width);
}
static void textShadow(float x, float y, float size, u32 color, u32 align, const char* s) {
	text(x + 1.5f, y + 1.5f, size, RGBA(0, 0, 0, 200), align, "%s", s);
	text(x, y, size, color, align, "%s", s);
}
static void rect(float x, float y, float w, float h, u32 c) { C2D_DrawRectSolid(x, y, 0.5f, w, h, c); }
static void frame(float x, float y, float w, float h, u32 c) { rect(x, y, w, 1, c); rect(x, y + h - 1, w, 1, c); rect(x, y, 1, h, c); rect(x + w - 1, y, 1, h, c); }
static int touched(float x, float y, float w, float h) {
	return s_touchDown && s_touch.px >= x && s_touch.px < x + w && s_touch.py >= y && s_touch.py < y + h;
}
static int button(float x, float y, float w, float h, const char* label, int sel) {
	rect(x, y, w, h, sel ? RGBA(70, 40, 100, 255) : RGBA(28, 22, 38, 255));
	frame(x, y, w, h, sel ? GOLD : RGBA(70, 60, 90, 255));
	text(x + w / 2, y + h / 2 - 9, 0.52f, sel ? WHITE : DIM, C2D_AlignCenter, "%s", label);
	return touched(x, y, w, h);
}
static void header(const char* t) {
	rect(0, 0, 320, 28, RGBA(18, 12, 26, 255));
	rect(0, 28, 320, 1, ACCENT);
	text(160, 5, 0.62f, WHITE, C2D_AlignCenter, "%s", t);
}
static void bar(float x, float y, float w, float h, float f, float fLag, u32 col, u32 lag) {
	rect(x - 1, y - 1, w + 2, h + 2, RGBA(0, 0, 0, 180));
	rect(x, y, w * clampf(fLag, 0, 1), h, lag);
	rect(x, y, w * clampf(f, 0, 1), h, col);
	rect(x, y, w * clampf(f, 0, 1), 1, RGBA(255, 255, 255, 60));
}

// ---------------------------------------------------------------- Zustand
enum { APP_TITLE, APP_INTRO, APP_PLAY, APP_PAUSE, APP_HELP, APP_EQUIP };
static int s_app = APP_TITLE, s_sel = 0, s_quit = 0, s_page = 0;
static float s_time = 0, s_hpLag = 1, s_bossLag = 1, s_saveT = 0, s_pageT = 0;
static int s_restTab = 0;

static const char* itemDesc(int ch) {
	switch (ch) {
	case 'b': return "Bogen der Dämmerung\nHalte Y zum Zielen, lass los zum Schießen. Mit L zielst du automatisch. Steinerne Augen erwachen durch Pfeile.";
	case 'o': return "Bomben\nY wirft eine Bombe. Rissige Wände brechen, und manche Barriere hält der Explosion nicht stand.";
	case 'h': return "Enterhaken\nY schießt den Haken. An goldenen Pfosten ziehst du dich über Abgründe und Lava.";
	case 'K': return "Großer Schlüssel\nEr öffnet die versiegelte Tür zum Wächter dieses Ortes.";
	case 'f': return "Tränenflasche\nEine weitere Flasche Heiltränen (X). Lichtschreine füllen sie wieder auf.";
	case 'v': return "Herz der Eiche\nDeine Vitalität steigt.";
	case 'S': return "Siegel des Lichts\nEin Bruchstück der verlorenen Sonne. Sammle alle drei, um den Spiegelturm zu öffnen.";
	default: return "";
	}
}

// ---------------------------------------------------------------- Eingabe
static Input readInput(void) {
	Input in;
	memset(&in, 0, sizeof(in));
	u32 d = hidKeysDown(), h = hidKeysHeld();
	const u32 map[10][2] = { { KEY_A, IN_A }, { KEY_B, IN_B }, { KEY_X, IN_X }, { KEY_Y, IN_Y }, { KEY_L, IN_L }, { KEY_R, IN_R },
	                         { KEY_ZL, IN_ZL }, { KEY_ZR, IN_ZR }, { KEY_START, IN_START }, { KEY_SELECT, IN_SELECT } };
	for (int i = 0; i < 10; i++) { if (d & map[i][0]) in.down |= map[i][1]; if (h & map[i][0]) in.held |= map[i][1]; }
	circlePosition cp; hidCircleRead(&cp);
	in.mx = clampf(cp.dx / 150.0f, -1, 1); in.my = clampf(cp.dy / 150.0f, -1, 1);
	if (fabsf(in.mx) < 0.12f) in.mx = 0;
	if (fabsf(in.my) < 0.12f) in.my = 0;
	// Steuerkreuz als Ersatz fuer das Schiebepad
	// Steuerkreuz: links/rechts = Gegenstand wechseln (wie ZL), oben = Lumi (in main)
	if (d & (KEY_DLEFT | KEY_DRIGHT)) in.down |= IN_ZL;
	circlePosition cs; irrstCstickRead(&cs);
	in.cx = clampf(cs.dx / 140.0f, -1, 1); in.cy = clampf(cs.dy / 140.0f, -1, 1);
	if (fabsf(in.cx) < 0.15f) in.cx = 0;
	if (fabsf(in.cy) < 0.15f) in.cy = 0;
	return in;
}

// ---------------------------------------------------------------- HUD oben
static void drawHud(void) {
	Player* p = &g.pl;
	float maxHp = game_max_hp(), maxSta = game_max_sta();
	float hpF = p->hp / maxHp;
	if (s_hpLag < hpF) s_hpLag = hpF; else s_hpLag = fmaxf(hpF, s_hpLag - 0.008f);
	float hw = 110 + g.sv.vit * 5, sw = 90 + g.sv.end * 4;
	bar(10, 10, hw, 7, hpF, s_hpLag, RGBA(170, 28, 32, 255), RGBA(230, 200, 120, 255));
	bar(10, 21, sw, 5, fmaxf(0, p->sta) / maxSta, 0, RGBA(70, 150, 80, 255), 0);
	// Flaschen
	C2D_DrawCircleSolid(20, 42, 0.5f, 8, RGBA(0, 0, 0, 150));
	C2D_DrawCircleSolid(20, 43, 0.5f, 5.5f, g.sv.flasks ? RGBA(90, 210, 170, 255) : RGBA(60, 60, 70, 255));
	rect(18, 32, 4, 5, RGBA(150, 120, 90, 255));
	text(31, 34, 0.5f, WHITE, 0, "%d", g.sv.flasks);
	// Gegenstand
	if (g.sv.items) {
		int it = g.sv.curItem;
		rect(56, 32, 74, 20, RGBA(0, 0, 0, 140));
		frame(56, 32, 74, 20, RGBA(90, 80, 110, 255));
		text(60, 34, 0.42f, GOLD, 0, "Y");
		if (it == IT_BOW) text(72, 34, 0.42f, WHITE, 0, "Bogen %d", g.sv.arrows);
		else if (it == IT_BOMB) text(72, 34, 0.42f, WHITE, 0, "Bombe %d", g.sv.bombs);
		else text(72, 34, 0.42f, WHITE, 0, "Haken");
	}
	if (g.sv.map != MAP_OVER) {
		text(140, 34, 0.42f, DIM, 0, "Schlüssel %d%s", g.sv.keys[g.sv.map], (g.sv.bigKey >> g.sv.map) & 1 ? "  + Großer" : "");
	}
	// Glut
	rect(316, 216, 78, 18, RGBA(0, 0, 0, 140));
	C2D_DrawCircleSolid(326, 225, 0.5f, 5, RGBA(70, 255, 170, 255));
	text(388, 217, 0.5f, WHITE, C2D_AlignRight, "%u", g.sv.glut);
	// Anvisieren
	if (p->lock >= 0 && g.act[p->lock].alive) {
		Actor* a = &g.act[p->lock];
		float sx, sy;
		if (render_project(v3add(a->p, v3(0, actor_height(a) * 0.55f + (a->type == A_QUEEN ? 1.0f : 0), 0)), &sx, &sy)) {
			float r = 7 + sinf(s_time * 6);
			C2D_DrawCircleSolid(sx, sy, 0.5f, r, RGBA(255, 255, 255, 60));
			C2D_DrawCircleSolid(sx, sy, 0.5f, 2.5f, RGBA(255, 240, 220, 230));
		}
		if (a->type < A_STAG) {
			rect(sx - 20, sy - 20, 40, 3, RGBA(0, 0, 0, 160));
			rect(sx - 20, sy - 20, 40 * a->hp / a->maxhp, 3, RGBA(180, 40, 40, 255));
		}
	}
	// Boss
	if (g.bossIdx >= 0 && g.act[g.bossIdx].alive && g.act[g.bossIdx].aware) {
		Actor* b = &g.act[g.bossIdx];
		float f = b->hp / b->maxhp;
		if (s_bossLag < f) s_bossLag = f; else s_bossLag = fmaxf(f, s_bossLag - 0.004f);
		text(40, 196, 0.5f, WHITE, 0, "%s", enemy_name(b->type));
		bar(40, 212, 320, 6, f, s_bossLag, RGBA(160, 24, 30, 255), RGBA(230, 200, 120, 255));
	} else s_bossLag = 1;
	// Interaktion
	if (g.interact >= 0 && p->st == PS_MOVE && g.ui == UI_NONE) {
		static const char* verbs[] = { "", "Öffnen", "Aufschließen", "Siegel brechen", "Ausruhen", "Sprechen", "Nehmen" };
		rect(150, 160, 100, 20, RGBA(0, 0, 0, 160));
		text(200, 162, 0.5f, WHITE, C2D_AlignCenter, "A  %s", verbs[g.interactKind]);
	}
	if (g.msgT > 0) {
		float a = clampf(g.msgT, 0, 1);
		rect(0, 140, 400, 22, RGBA(0, 0, 0, (u8)(130 * a)));
		text(200, 143, 0.5f, RGBA(235, 230, 220, (u8)(255 * a)), C2D_AlignCenter, "%s", g.msg);
	}
	if (g.bigT > 0) {
		float a = clampf(g.bigT, 0, 1) * clampf((3.2f - g.bigT) * 2, 0, 1);
		rect(0, 70, 400, 46, RGBA(0, 0, 0, (u8)(110 * a)));
		rect(80, 112, 240, 1, RGBA(200, 170, 110, (u8)(200 * a)));
		text(200, 78, 1.0f, RGBA(240, 225, 200, (u8)(255 * a)), C2D_AlignCenter, "%s", g.big);
	}
	if (p->st == PS_BOW && p->lock < 0) {
		rect(199, 112, 2, 16, RGBA(255, 255, 255, 180)); rect(192, 119, 16, 2, RGBA(255, 255, 255, 180));
	}
}

static void lumiIcon(float x, float y, float r) {
	C2D_DrawCircleSolid(x, y, 0.5f, r * 1.8f, RGBA(120, 210, 255, 60));
	C2D_DrawCircleSolid(x, y, 0.5f, r, RGBA(170, 230, 255, 200));
	C2D_DrawCircleSolid(x, y, 0.5f, r * 0.5f, RGBA(255, 255, 255, 255));
}
static void drawDialogTop(void) {
	int sp = g.dlgI < g.dlgN ? g.dlgSp[g.dlgI] : 0;
	int lumi = sp == SPK_LUMI;
	rect(10, 150, 380, 82, RGBA(8, 6, 14, 230));
	frame(10, 150, 380, 82, lumi ? RGBA(120, 200, 255, 255) : RGBA(120, 100, 150, 255));
	if (lumi) { lumiIcon(26, 162, 5 + sinf(s_time * 8)); text(38, 154, 0.5f, RGBA(150, 220, 255, 255), 0, "Lumi"); }
	else text(20, 154, 0.5f, GOLD, 0, "%s", story_npc_name(sp));
	if (g.dlgI < g.dlgN) textW(20, 172, 0.5f, WHITE, 360, g.dlg[g.dlgI]);
	if ((int)(s_time * 3) & 1) text(380, 214, 0.45f, DIM, C2D_AlignRight, "A");
}
static void drawLumiSay(void) {
	if (g.lumi.sayT <= 0 || g.ui != UI_NONE) return;
	float a = clampf(g.lumi.sayT, 0, 1) * clampf((4.5f - g.lumi.sayT) * 4, 0, 1);
	rect(40, 168, 320, 44, RGBA(8, 10, 20, (u8)(200 * a)));
	frame(40, 168, 320, 44, RGBA(120, 200, 255, (u8)(220 * a)));
	lumiIcon(54, 180, 4.5f);
	C2D_Text t;
	C2D_TextParse(&t, s_tbuf, g.lumi.say);
	C2D_TextOptimize(&t);
	C2D_DrawText(&t, C2D_WithColor | C2D_WordWrap, 66, 172, 0.5f, 0.42f, 0.42f, RGBA(225, 240, 255, (u8)(255 * a)), 288.0f);
}

// ---------------------------------------------------------------- Unterer Bildschirm
static void drawMap(float x0, float y0, float w, float h) {
	float s = fminf(w / g_lv.w, h / g_lv.h);
	float ox = x0 + (w - g_lv.w * s) / 2, oy = y0 + (h - g_lv.h * s) / 2;
	// Zeilenweise gleichfarbige Laeufe zusammenfassen (wenige Rechtecke = schnell)
	for (int z = 0; z < g_lv.h; z++) {
		u32 runCol = 0; int runX = -1;
		for (int x = 0; x <= g_lv.w; x++) {
			u32 col = 0;
			if (x < g_lv.w) {
				int bit = z * LMAX + x;
				if (g.sv.visited[g.sv.map][bit >> 3] & (1 << (bit & 7))) {
					Cell* c = lvl_cell(x, z);
					switch (c->type) {
					case C_WALL: case C_TREE: case C_ROCK: col = 0; break;
					case C_PIT: col = RGBA(10, 8, 14, 255); break;
					case C_WATER: col = RGBA(40, 70, 100, 255); break;
					case C_LAVA: col = RGBA(180, 70, 20, 255); break;
					case C_DOOR: col = RGBA(160, 110, 60, 255); break;
					case C_BOSSDOOR: col = RGBA(170, 40, 40, 255); break;
					case C_GATE: case C_SEALGATE: col = RGBA(120, 120, 140, 255); break;
					case C_WARP: col = RGBA(120, 100, 220, 255); break;
					default: { int l = 70 + c->lvl * 16; col = RGBA(l, l - 6, l + 10, 255); } break;
					}
				}
			}
			if (col != runCol || x == g_lv.w) {
				if (runCol && runX >= 0) rect(ox + runX * s, oy + z * s, (x - runX) * s + 0.5f, s + 0.5f, runCol);
				runCol = col; runX = x;
			}
		}
	}
	for (int i = 0; i < g.nob; i++) {
		Obj* o = &g.ob[i];
		if (!o->alive) continue;
		int bit = o->cz * LMAX + o->cx;
		if (!(g.sv.visited[g.sv.map][bit >> 3] & (1 << (bit & 7)))) continue;
		if (o->type == O_SHRINE) C2D_DrawCircleSolid(ox + (o->cx + 0.5f) * s, oy + (o->cz + 0.5f) * s, 0.5f, s * 0.9f, RGBA(255, 180, 80, 255));
		if (o->type == O_CHEST && o->state == 0) rect(ox + o->cx * s, oy + o->cz * s, s, s, RGBA(220, 190, 80, 255));
		if (o->type == O_DROP) C2D_DrawCircleSolid(ox + (o->cx + 0.5f) * s, oy + (o->cz + 0.5f) * s, 0.5f, s, RGBA(70, 255, 170, 255));
	}
	// Spieler als Pfeil
	float px = ox + g.pl.p.x / CS * s, pz = oy + g.pl.p.z / CS * s;
	float yw = g.pl.yaw;
	float fx = sinf(yw), fz = cosf(yw);
	C2D_DrawTriangle(px + fx * 6, pz + fz * 6, WHITE, px - fz * 3.5f - fx * 3, pz + fx * 3.5f - fz * 3, WHITE, px + fz * 3.5f - fx * 3, pz - fx * 3.5f - fz * 3, WHITE, 0.5f);
}

static void bottomPlay(u32 kDown) {
	header(g_lv.def->name);
	drawMap(6, 32, 308, 150);
	text(10, 186, 0.45f, DIM, 0, "%s", story_hint(&g.sv));
	text(10, 202, 0.42f, DIM, 0, "Stufe %d  -  Siegel %d/3", g.sv.level, (g.sv.seals & 1) + ((g.sv.seals >> 1) & 1) + ((g.sv.seals >> 2) & 1));
	// Gegenstaende antippen
	float x = 180;
	for (int it = 0; it < IT_COUNT; it++) {
		if (!game_has(it)) continue;
		int sel = g.sv.curItem == it;
		if (button(x, 198, 44, 36, it == IT_BOW ? "Bogen" : it == IT_BOMB ? "Bombe" : "Haken", sel)) { g.sv.curItem = it; audio_play(SFX_CLICK, 0.5f); }
		x += 46;
	}
	if (button(272, 4, 44, 20, "Menü", 0)) { s_app = APP_PAUSE; s_sel = 0; audio_play(SFX_CLICK, 0.5f); }
	// Lumi fragen
	{
		int glow = g.lumi.hint && ((int)(s_time * 3) & 1);
		if (button(6, 4, 60, 20, "", glow) && g.ui == UI_NONE && !g.cut) { game_lumi_talk(); audio_play(SFX_LUMI_TALK, 0.6f); }
		lumiIcon(18, 14, 4 + (g.lumi.hint ? sinf(s_time * 8) : 0));
		text(28, 6, 0.42f, RGBA(170, 225, 255, 255), 0, "Lumi");
	}
	(void)kDown;
}

// Skilltree: drei Spalten (Klinge, Schild, Licht) mit je fuenf Stufen
static int s_skSel = 0;
static void skillTree(u32 kDown) {
	u32 branchCol[3] = { RGBA(230, 120, 90, 255), RGBA(120, 170, 230, 255), RGBA(240, 210, 110, 255) };
	text(10, 60, 0.48f, WHITE, 0, "Fähigkeitspunkte: %d", g.sv.skillPts);
	text(310, 61, 0.36f, DIM, C2D_AlignRight, "+1 je Stufe, +2 je Siegel");
	int br = s_skSel / 5, tier = s_skSel % 5;
	if (kDown & KEY_DLEFT) br = (br + 2) % 3;
	if (kDown & KEY_DRIGHT) br = (br + 1) % 3;
	if (kDown & KEY_DUP) tier = (tier + 4) % 5;
	if (kDown & KEY_DDOWN) tier = (tier + 1) % 5;
	s_skSel = br * 5 + tier;
	for (int b = 0; b < 3; b++) {
		float cx = 56 + b * 104;
		text(cx, 76, 0.45f, branchCol[b], C2D_AlignCenter, "%s", g_skillBranch[b]);
		for (int t = 0; t < 5; t++) {
			int sk = b * 5 + t, st = game_skill_state(sk);
			float cy = 102 + t * 20;
			if (t < 4) rect(cx - 1.5f, cy + 7, 3, 6, st == 2 ? branchCol[b] : RGBA(60, 54, 72, 255));
			float r = t == 4 ? 9 : 7.5f;
			if (sk == s_skSel) C2D_DrawCircleSolid(cx, cy, 0.5f, r + 3, RGBA(255, 255, 255, 200));
			C2D_DrawCircleSolid(cx, cy, 0.5f, r, st == 2 ? branchCol[b] : (st == 1 ? RGBA(40, 34, 52, 255) : RGBA(26, 22, 32, 255)));
			if (st == 1) C2D_DrawCircleSolid(cx, cy, 0.5f, r - 2.5f, RGBA(branchCol[b] & 255, (branchCol[b] >> 8) & 255, (branchCol[b] >> 16) & 255, 110));
			if (st == 0) C2D_DrawCircleSolid(cx, cy, 0.5f, 2, RGBA(80, 74, 92, 255));
			// Kosten neben dem Knoten
			if (st != 2) text(cx + 13, cy - 7, 0.36f, st == 1 ? WHITE : DIM, 0, "%d", g_skills[sk].cost);
			if (touched(cx - 16, cy - 10, 44, 20)) s_skSel = sk;
		}
	}
	const SkillDef* d = &g_skills[s_skSel];
	int st = game_skill_state(s_skSel);
	rect(4, 196, 312, 42, RGBA(20, 16, 28, 255));
	frame(4, 196, 312, 42, branchCol[s_skSel / 5]);
	text(10, 198, 0.46f, WHITE, 0, "%s", d->name);
	C2D_Text t; C2D_TextParse(&t, s_tbuf, d->desc); C2D_TextOptimize(&t);
	C2D_DrawText(&t, C2D_WithColor | C2D_WordWrap, 10, 214, 0.5f, 0.36f, 0.36f, DIM, 220.0f);
	int learn = 0;
	if (st == 2) text(276, 206, 0.42f, GOLD, C2D_AlignCenter, "Gelernt");
	else if (st == 0) text(276, 206, 0.38f, DIM, C2D_AlignCenter, "Erst die Stufe davor");
	else {
		char lbl[24]; snprintf(lbl, sizeof lbl, "Lernen (%d)", d->cost);
		if (button(236, 202, 76, 30, lbl, g.sv.skillPts >= d->cost)) learn = 1;
		if (kDown & KEY_A) learn = 1;
	}
	if (learn) {
		int r = game_learn_skill(s_skSel);
		if (r == 1) saveWrite(); else audio_play(SFX_CLICK, 0.4f);
	}
}

static void bottomRest(u32 kDown) {
	header("Lichtschrein");
	if (button(4, 32, 76, 24, "Stärken", s_restTab == 0)) s_restTab = 0;
	if (button(82, 32, 76, 24, "Fähigk.", s_restTab == 2)) s_restTab = 2;
	if (button(160, 32, 76, 24, "Reisen", s_restTab == 1)) s_restTab = 1;
	if (button(238, 32, 78, 24, "Weiter", 0) || (kDown & KEY_B)) { game_close_ui(); saveWrite(); audio_play(SFX_CLICK, 0.5f); return; }
	if (kDown & KEY_L) s_restTab = s_restTab == 0 ? 1 : (s_restTab == 2 ? 0 : 2);
	if (kDown & KEY_R) s_restTab = s_restTab == 0 ? 2 : (s_restTab == 2 ? 1 : 0);
	if (s_restTab == 2) { skillTree(kDown); return; }
	if (s_restTab == 0) {
		int cost = game_level_cost();
		text(14, 66, 0.5f, WHITE, 0, "Stufe %d     Glut %u     Punkte %d", g.sv.level, g.sv.glut, g.sv.skillPts);
		text(14, 84, 0.45f, (unsigned)cost <= g.sv.glut ? GOLD : DIM, 0, "Nächste Stufe kostet %d Glut", cost);
		const char* names[3] = { "Vitalität", "Ausdauer", "Stärke" };
		const char* desc[3] = { "mehr Lebenskraft", "mehr Ausdauer", "mehr Schaden" };
		int vals[3] = { g.sv.vit, g.sv.end, g.sv.str };
		if (kDown & KEY_DDOWN) s_sel = (s_sel + 1) % 3;
		if (kDown & KEY_DUP) s_sel = (s_sel + 2) % 3;
		for (int i = 0; i < 3; i++) {
			float y = 106 + i * 40;
			int sel = s_sel == i;
			rect(10, y, 300, 34, sel ? RGBA(50, 34, 70, 255) : RGBA(26, 20, 36, 255));
			text(18, y + 3, 0.55f, WHITE, 0, "%s  %d", names[i], vals[i]);
			text(18, y + 19, 0.4f, DIM, 0, "%s", desc[i]);
			if (button(236, y + 5, 68, 24, "+1", sel)) { s_sel = i; game_level_up(i); }
			if (touched(10, y, 220, 34)) s_sel = i;
		}
		if (kDown & KEY_A) game_level_up(s_sel);
	} else {
		int n = 0;
		static const char* mapNames[MAP_COUNT] = { "Veyra", "Hain", "Gruft", "Feste", "Turm" };
		for (int m = 0; m < MAP_COUNT; m++)
			for (int i = 0; i < 8; i++) {
				if (!game_shrine_lit(m, i)) continue;
				float x = 10 + (n % 2) * 152, y = 66 + (n / 2) * 30;
				char lbl[32]; snprintf(lbl, sizeof lbl, "%s %d", mapNames[m], i + 1);
				if (button(x, y, 146, 26, lbl, m == g.sv.map && i == g.sv.shrineIdx)) {
					game_close_ui(); game_warp_to_shrine(m, i); audio_play(SFX_MAGIC, 0.7f); saveWrite();
				}
				n++;
			}
		if (n <= 1) text(160, 200, 0.42f, DIM, C2D_AlignCenter, "Entzünde weitere Lichtschreine, um zu reisen.");
	}
}

// Ausruestungsliste (Laden oder Pause): Schwerter oder Schilde, kaufen bzw. ausruesten
static int s_shopTab = 0, s_gearSel = 0;
static void gearList(u32 kDown, int shield, int shopMode, float y0) {
	int n = shield ? NUM_SHIELDS : NUM_SWORDS;
	if (kDown & KEY_DDOWN) s_gearSel = (s_gearSel + 1) % n;
	if (kDown & KEY_DUP) s_gearSel = (s_gearSel + n - 1) % n;
	int act = -1;
	for (int i = 0; i < n; i++) {
		const char* name = shield ? g_shields[i].name : g_swords[i].name;
		const char* desc = shield ? g_shields[i].desc : g_swords[i].desc;
		int price = shield ? g_shields[i].price : g_swords[i].price, seals = shield ? g_shields[i].seals : g_swords[i].seals;
		int owned = ((shield ? g.sv.shields : g.sv.swords) >> i) & 1, equipped = (shield ? g.sv.curShield : g.sv.curSword) == i;
		int locked = !owned && game_seal_count() < seals;
		if (!shopMode && !owned) continue;
		float y = y0 + i * 38;
		int sel = s_gearSel == i;
		rect(8, y, 304, 35, sel ? RGBA(48, 34, 66, 255) : RGBA(24, 18, 32, 255));
		if (sel) frame(8, y, 304, 35, GOLD);
		// kleines Symbol: Klinge oder Schild
		u32 ic = shield ? (i == 2 ? RGBA(200, 220, 255, 255) : (i == 3 ? RGBA(110, 110, 125, 255) : (i == 1 ? RGBA(160, 160, 175, 255) : RGBA(170, 120, 70, 255))))
		                : (i == 2 ? RGBA(140, 210, 255, 255) : (i == 3 ? RGBA(255, 140, 60, 255) : (i == 1 ? RGBA(150, 190, 120, 255) : RGBA(220, 220, 230, 255))));
		if (shield) { C2D_DrawCircleSolid(24, y + 17, 0.5f, 10, ic); C2D_DrawCircleSolid(24, y + 17, 0.5f, 4, RGBA(40, 30, 40, 255)); }
		else { rect(22, y + 5, 4, 20, ic); rect(16, y + 23, 16, 3, RGBA(200, 160, 70, 255)); rect(22, y + 26, 4, 5, RGBA(90, 60, 30, 255)); }
		text(40, y + 2, 0.5f, locked ? DIM : WHITE, 0, "%s", locked ? "???" : name);
		C2D_Text t; C2D_TextParse(&t, s_tbuf, locked ? (seals > 1 ? "Erst nach zwei Siegeln erhältlich." : "Erst nach dem ersten Siegel erhältlich.") : desc); C2D_TextOptimize(&t);
		C2D_DrawText(&t, C2D_WithColor | C2D_WordWrap, 40, y + 17, 0.5f, 0.36f, 0.36f, DIM, 180.0f);
		char lbl[24];
		if (equipped) snprintf(lbl, sizeof lbl, "Getragen");
		else if (owned) snprintf(lbl, sizeof lbl, "Anlegen");
		else snprintf(lbl, sizeof lbl, "%d Glut", price);
		int canAfford = owned || (!locked && g.sv.glut >= (unsigned)price);
		if (!equipped && !locked && button(226, y + 5, 80, 25, lbl, canAfford && sel)) { s_gearSel = i; act = i; }
		if (equipped) text(266, y + 10, 0.42f, GOLD, C2D_AlignCenter, "%s", lbl);
		if (touched(8, y, 210, 35)) s_gearSel = i;
	}
	if ((kDown & KEY_A) && shopMode) act = s_gearSel;
	if ((kDown & KEY_A) && !shopMode && (((shield ? g.sv.shields : g.sv.swords) >> s_gearSel) & 1)) act = s_gearSel;
	if (act >= 0) {
		int r = shield ? game_buy_shield(act) : game_buy_sword(act);
		if (r == 0) audio_play(SFX_CLICK, 0.4f);
		else if (r > 0) saveWrite();
	}
}

static void bottomShop(u32 kDown) {
	header("Orrin, Händler");
	text(312, 6, 0.45f, GOLD, C2D_AlignRight, "%u", g.sv.glut);
	const char* tabs[3] = { "Vorräte", "Schwerter", "Schilde" };
	for (int i = 0; i < 3; i++) if (button(8 + i * 102, 32, 98, 22, tabs[i], s_shopTab == i)) { s_shopTab = i; s_gearSel = 0; audio_play(SFX_CLICK, 0.4f); }
	if (kDown & KEY_L) { s_shopTab = (s_shopTab + 2) % 3; s_gearSel = 0; }
	if (kDown & KEY_R) { s_shopTab = (s_shopTab + 1) % 3; s_gearSel = 0; }
	if (s_shopTab == 0) {
		struct { const char* name; int cost; int ok; } it[3] = {
			{ "10 Pfeile", 80, game_has(IT_BOW) },
			{ "5 Bomben", 140, game_has(IT_BOMB) },
			{ "Tränenflasche", 1500, !(g.sv.talk[15] & 1) },
		};
		for (int i = 0; i < 3; i++) {
			float y = 62 + i * 40;
			rect(10, y, 300, 34, RGBA(26, 20, 36, 255));
			text(18, y + 8, 0.55f, it[i].ok ? WHITE : DIM, 0, "%s", it[i].ok ? it[i].name : (i == 2 ? "ausverkauft" : "???"));
			char lbl[16]; snprintf(lbl, sizeof lbl, "%d", it[i].cost);
			if (it[i].ok && button(220, y + 4, 84, 26, lbl, (unsigned)it[i].cost <= g.sv.glut)) {
				if (g.sv.glut >= (unsigned)it[i].cost) {
					g.sv.glut -= it[i].cost;
					if (i == 0) g.sv.arrows += 10;
					if (i == 1) g.sv.bombs += 5;
					if (i == 2) { g.sv.talk[15] |= 1; g.sv.flasksMax++; g.sv.flasks++; }
					audio_play(SFX_GLUT, 0.8f);
				} else audio_play(SFX_CLICK, 0.4f);
			}
		}
	} else gearList(kDown, s_shopTab == 2, 1, 60);
	if (button(110, 212, 100, 24, "Fertig", 0) || (kDown & KEY_B)) { g.ui = UI_NONE; saveWrite(); audio_play(SFX_CLICK, 0.5f); }
}

static void bottomEquip(u32 kDown) {
	header("Ausrüstung");
	const char* tabs[2] = { "Schwerter", "Schilde" };
	for (int i = 0; i < 2; i++) if (button(8 + i * 154, 32, 150, 22, tabs[i], s_shopTab == i + 1)) { s_shopTab = i + 1; s_gearSel = 0; audio_play(SFX_CLICK, 0.4f); }
	if (s_shopTab < 1) s_shopTab = 1;
	if (kDown & (KEY_L | KEY_R)) { s_shopTab = s_shopTab == 1 ? 2 : 1; s_gearSel = 0; }
	gearList(kDown, s_shopTab == 2, 0, 60);
	if (button(110, 212, 100, 24, "Zurück", 0) || (kDown & (KEY_B | KEY_START))) { s_app = APP_PAUSE; s_sel = 1; audio_play(SFX_CLICK, 0.5f); }
}

static const char* const s_help[] = {
	"Schiebepad: laufen     C-Stick: Kamera",
	"A antippen: Rolle (unverwundbar)",
	"A halten: rennen     A bei Objekten: Aktion",
	"B: Schwert (Kombo)   B halten: Wirbelschlag",
	"ZR: schwerer Schlag",
	"R halten: Schild     R im Moment des Treffers: Parade",
	"Nach einer Parade: B für einen Konter",
	"L: Feind anvisieren (C-Stick: Ziel wechseln)",
	"X: Tränenflasche     Y: Gegenstand   ZL/<>: wechseln",
	"Steuerkreuz oben: Lumi um Rat fragen",
	"Lichtschrein: Heilen, Stufe erhöhen, Reisen",
	"Tod: Glut bleibt liegen - hol sie dir zurück!",
};

static void bottomPause(u32 kDown) {
	header("Pause");
	if (kDown & KEY_DDOWN) s_sel = (s_sel + 1) % 5;
	if (kDown & KEY_DUP) s_sel = (s_sel + 4) % 5;
	int act = -1;
	if (button(60, 36, 200, 32, "Weiter", s_sel == 0)) act = 0;
	if (button(60, 74, 200, 32, "Ausrüstung", s_sel == 1)) act = 4;
	if (button(60, 112, 200, 32, "Steuerung", s_sel == 2)) act = 1;
	if (button(60, 150, 200, 32, s_sound ? "Ton: An" : "Ton: Aus", s_sel == 3)) act = 2;
	if (button(60, 188, 200, 32, "Speichern & Titel", s_sel == 4)) act = 3;
	if (kDown & KEY_A) { static const int map[5] = { 0, 4, 1, 2, 3 }; act = map[s_sel]; }
	if (kDown & (KEY_B | KEY_START)) act = 0;
	if (act < 0) return;
	audio_play(SFX_CLICK, 0.5f);
	if (act == 4) { s_app = APP_EQUIP; s_shopTab = 1; s_gearSel = g.sv.curSword; return; }
	if (act == 0) s_app = APP_PLAY;
	if (act == 1) { s_app = APP_HELP; }
	if (act == 2) { s_sound = !s_sound; audio_set_enabled(s_sound); cfgWrite(); }
	if (act == 3) { saveWrite(); s_app = APP_TITLE; s_sel = 0; audio_music(MUS_TITLE); }
}

static void bottomHelp(u32 kDown) {
	header("Steuerung");
	for (int i = 0; i < 12; i++) text(8, 32 + i * 15.5f, 0.42f, i < 10 ? WHITE : GOLD, 0, "%s", s_help[i]);
	if (kDown & (KEY_A | KEY_B | KEY_START) || touched(0, 0, 320, 240)) { s_app = g.sv.magic ? APP_PAUSE : APP_TITLE; audio_play(SFX_CLICK, 0.5f); }
}

static void startNew(void) {
	game_new();
	audio_play(SFX_REST, 0.7f);
	s_app = APP_INTRO; s_page = 0; s_pageT = 0;
	saveWrite();
}

static void bottomTitle(u32 kDown) {
	header("UMBRA");
	int n = s_hasSave ? 4 : 3;
	if (kDown & KEY_DDOWN) { s_sel = (s_sel + 1) % n; audio_play(SFX_CLICK, 0.4f); }
	if (kDown & KEY_DUP) { s_sel = (s_sel + n - 1) % n; audio_play(SFX_CLICK, 0.4f); }
	int act = -1, y = 44, idx = 0;
	if (s_hasSave) { if (button(60, y, 200, 36, "Fortsetzen", s_sel == idx)) act = idx; y += 44; idx++; }
	if (button(60, y, 200, 36, "Neues Spiel", s_sel == idx)) act = idx;
	y += 44; idx++;
	if (button(60, y, 200, 36, "Steuerung", s_sel == idx)) act = idx;
	y += 44; idx++;
	if (button(60, y, 200, 36, s_sound ? "Ton: An" : "Ton: Aus", s_sel == idx)) act = idx;
	if (kDown & KEY_A) act = s_sel;
	if (act < 0) return;
	audio_play(SFX_CLICK, 0.5f);
	if (!s_hasSave) act++;
	switch (act) {
	case 0: {
		SaveData sv;
		if (saveRead(&sv)) { g.sv = sv; game_continue(); s_app = APP_PLAY; }
	} break;
	case 1: startNew(); break;
	case 2: memset(&g.sv, 0, sizeof(g.sv)); s_app = APP_HELP; break;
	case 3: s_sound = !s_sound; audio_set_enabled(s_sound); cfgWrite(); break;
	}
}

// Titelbild: Oberwelt mit langsam kreisender Kamera
static void titleScene(float dt) {
	g.time += dt;
	float a = s_time * 0.05f;
	V3 c = v3(31.5f * CS, 0, 24 * CS);
	g.cam.target = v3(c.x, 6, c.z - 20);
	g.cam.eye = v3(c.x + sinf(a) * 18, 9, c.z + cosf(a) * 18 + 12);
	g.cam.fov = 58;
	g.cam.shake = 0;
}

// ---------------------------------------------------------------- Ladebildschirm
static C3D_RenderTarget *s_topT, *s_botT;
static const char* s_loadLabel = "Lade ...";
static float s_loadBase = 0, s_loadSpan = 1;
static u64 s_loadLast;
static void loadingScreen(const char* label, float prog) {
	C2D_TextBufClear(s_tbuf);
	C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
	C3D_RenderTargetClear(s_topT, C3D_CLEAR_ALL, 0x060408FF, 0);
	C2D_TargetClear(s_botT, C2D_Color32(6, 4, 8, 255));
	C2D_Prepare();
	C2D_SceneBegin(s_topT);
	// verfinsterte Sonne
	float t = osGetTime() / 1000.0f;
	for (int i = 6; i >= 1; i--) C2D_DrawCircleSolid(200, 92, 0.5f, 30 + i * 4 + sinf(t * 2 + i) * 1.5f, RGBA(255, 150 + i * 10, 80, 18 + 6 * (6 - i)));
	C2D_DrawCircleSolid(200, 92, 0.5f, 30, RGBA(4, 2, 8, 255));
	text(200, 140, 0.9f, RGBA(230, 220, 240, 255), C2D_AlignCenter, "UMBRA");
	text(200, 176, 0.48f, RGBA(190, 170, 140, 255), C2D_AlignCenter, "%s", label);
	rect(100, 204, 200, 6, RGBA(40, 30, 50, 255));
	rect(100, 204, 200 * clampf(prog, 0, 1), 6, RGBA(230, 180, 100, 255));
	C2D_SceneBegin(s_botT);
	text(160, 110, 0.45f, RGBA(120, 110, 130, 255), C2D_AlignCenter, "Bitte warten ...");
	C3D_FrameEnd(0);
	s_loadLast = osGetTime();
}
static void lvlProgress(float f) {
	if (!s_topT || osGetTime() - s_loadLast < 60) return;
	loadingScreen(s_loadLabel, s_loadBase + f * s_loadSpan);
}

// ---------------------------------------------------------------- main
int main(int argc, char** argv) {
	osSetSpeedupEnable(true);
	gfxInitDefault();
	irrstInit();
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 4);
	C2D_Init(C2D_DEFAULT_MAX_OBJECTS * 2);
	C2D_Prepare();
	C3D_RenderTarget* top = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
	C3D_RenderTargetSetOutput(top, GFX_TOP, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);
	C3D_RenderTarget* bottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
	s_tbuf = C2D_TextBufNew(8192);

	s_topT = top; s_botT = bottom;
	g_lvlProgress = lvlProgress;
	loadingScreen("Die Dämmerung erwacht ...", 0.02f);
	gfx3ds_init();
	{
		static unsigned atlas[TEX_SIZE * TEX_SIZE];
		tex_generate(atlas);
		gfx_tex_init(atlas);
		static unsigned ext[64 * 64];
		tex_generate_extra(1, ext); gfx_tex_extra(1, ext);
		tex_generate_extra(2, ext); gfx_tex_extra(2, ext);
	}
	loadingScreen("Figuren werden geformt ...", 0.15f);
	models_init();
	cfgRead();
	loadingScreen("Klänge werden gestimmt ...", 0.3f);
	audio_init();
	audio_set_enabled(s_sound);
	{ SaveData tmp; s_hasSave = saveRead(&tmp); }
	memset(&g, 0, sizeof(g));
	s_loadLabel = "Veyra wird erleuchtet ..."; s_loadBase = 0.45f; s_loadSpan = 0.55f;
	game_enter_map(MAP_OVER, 0, SP_START);
	s_loadLabel = "Lade ..."; s_loadBase = 0; s_loadSpan = 1;
	g.bigT = 0;
	memset(&g.sv, 0, sizeof(g.sv));
	audio_music(MUS_TITLE);

	u64 last = osGetTime();
	while (aptMainLoop() && !s_quit) {
		audio_update();
		hidScanInput();
		irrstScanInput();
		u32 kDown = hidKeysDown();
		s_touchDown = (kDown & KEY_TOUCH) != 0;
		if (s_touchDown) hidTouchRead(&s_touch);
		u64 now = osGetTime();
		float dt = (now - last) / 1000.0f;
		last = now;
		if (dt > 0.05f) dt = 0.05f;
		s_time += dt;

		Input in = readInput();
		int prevMap = g.sv.map;
		switch (s_app) {
		case APP_TITLE: case APP_HELP:
			if (!g.sv.magic) titleScene(dt);
			break;
		case APP_INTRO:
			s_pageT += dt;
			g.time += dt;
			cam_update(dt, &(Input){ 0 });
			if ((kDown & (KEY_A | KEY_TOUCH)) && s_pageT > 0.4f) { s_page++; s_pageT = 0; audio_play(SFX_CLICK, 0.4f); }
			if ((kDown & KEY_START) || s_page >= g_introN) { s_app = APP_PLAY; g.ui = UI_NONE; }
			break;
		case APP_PLAY:
			if ((kDown & KEY_START) && g.cut && g.cutStage == 0) { g.cutT = 4.6f; break; }
			if ((kDown & KEY_START) && g.ui == UI_NONE && !g.cut) { s_app = APP_PAUSE; s_sel = 0; audio_play(SFX_CLICK, 0.5f); break; }
			if ((kDown & KEY_DUP) && g.ui == UI_NONE && !g.cut && g.pl.st == PS_MOVE) { game_lumi_talk(); in.down = 0; }
			if (g.ui == UI_DIALOG && (kDown & (KEY_A | KEY_B))) {
				int sp = g.dlgSpeaker;
				game_dialog_next();
				if (g.ui == UI_DIALOG && g.dlgSp[g.dlgI] == SPK_LUMI) audio_play(SFX_LUMI_TALK, 0.5f);
				if (g.ui == UI_NONE && sp == 1) g.ui = UI_SHOP;
				in.down = 0;
			}
			if (g.ui == UI_ITEMGET && (kDown & (KEY_A | KEY_B))) { g.ui = UI_NONE; saveWrite(); in.down = 0; audio_play(SFX_CLICK, 0.4f); }
			if (g.ui == UI_DEAD && g.pl.st != PS_DEAD) g.ui = UI_NONE;
			if (g.ui == UI_ENDING) {
				s_pageT += dt;
				if ((kDown & (KEY_A | KEY_TOUCH)) && s_pageT > 1.0f) { s_page++; s_pageT = 0; }
				if (s_page >= g_endingN) { g.ui = UI_NONE; saveWrite(); s_app = APP_TITLE; s_sel = 0; s_hasSave = 1; audio_music(MUS_TITLE); memset(&g.sv, 0, sizeof(g.sv)); }
			}
			if (g.ui == UI_SHOP || g.ui == UI_REST) { Input none = in; none.down = 0; none.held = 0; none.mx = none.my = 0; game_update(dt, &none); }
			else game_update(dt, &in);
			if (g.sv.map != prevMap) saveWrite();
			if (g.ui == UI_ENDING && s_page == 0 && s_pageT == 0) { audio_music(MUS_TITLE); }
			s_saveT += dt;
			g.sv.playTime += 0;
			if (s_saveT > 90 && g.pl.st != PS_DEAD) { s_saveT = 0; saveWrite(); }
			break;
		case APP_PAUSE:
			break;
		}
		static int lastUi = UI_NONE;
		if (g.ui == UI_DEAD && lastUi != UI_DEAD) saveWrite();
		if (g.ui == UI_ENDING && lastUi != UI_ENDING) { s_page = 0; s_pageT = 0; }
		lastUi = g.ui;

		// ---- Zeichnen
		C2D_TextBufClear(s_tbuf);
		C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
		gfx3ds_frame();
		unsigned fog = g_lv.th ? g_lv.th->fog : 0;
		C3D_RenderTargetClear(top, C3D_CLEAR_ALL, (fog << 8) | 0xFF, 0);
		C3D_FrameDrawOn(top);
		render_world();
		C2D_Prepare();
		C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
		C2D_SceneBegin(top);
		if (s_app == APP_TITLE || (s_app == APP_HELP && !g.sv.magic)) {
			rect(0, 0, 400, 240, RGBA(0, 0, 0, 70));
			float wob = sinf(s_time * 0.8f) * 2;
			textShadow(200, 60 + wob, 1.9f, RGBA(230, 220, 240, 255), C2D_AlignCenter, "UMBRA");
			text(200, 112 + wob, 0.6f, RGBA(200, 170, 120, 255), C2D_AlignCenter, "Schatten von Veyra");
			text(200, 214, 0.42f, DIM, C2D_AlignCenter, "Ein Action-Adventure in der ewigen Dämmerung");
		} else if (s_app == APP_INTRO) {
			rect(0, 0, 400, 240, RGBA(0, 0, 0, 200));
			if (s_page < g_introN) {
				float a = clampf(s_pageT * 2, 0, 1);
				textW(40, 90, 0.62f, RGBA(230, 220, 210, (u8)(255 * a)), 320, g_intro[s_page]);
			}
			text(390, 220, 0.4f, DIM, C2D_AlignRight, "A: weiter   START: überspringen");
		} else {
			if (g.ui != UI_ENDING && !g.cut) drawHud();
			if (g.cut && g.cutStage == 0) { rect(0, 0, 400, 26, RGBA(0, 0, 0, 255)); rect(0, 214, 400, 26, RGBA(0, 0, 0, 255)); text(392, 220, 0.4f, DIM, C2D_AlignRight, "START: weiter"); }
			if (g.ui == UI_DIALOG) drawDialogTop();
			drawLumiSay();
			if (g.ui == UI_ITEMGET) {
				const char* d = itemDesc(g.itemGet);
				if (*d) {
					rect(30, 60, 340, 110, RGBA(8, 6, 14, 230));
					frame(30, 60, 340, 110, GOLD);
					textW(44, 70, 0.55f, WHITE, 312, d);
				} else g.ui = UI_NONE;
			}
			if (g.pl.st == PS_DEAD) {
				float a = clampf(g.deadT - 0.5f, 0, 1);
				rect(0, 90, 400, 60, RGBA(0, 0, 0, (u8)(170 * a)));
				text(200, 100, 1.3f, RGBA(170, 20, 20, (u8)(255 * a)), C2D_AlignCenter, "GEFALLEN");
			}
			if (g.ui == UI_ENDING) {
				rect(0, 0, 400, 240, RGBA(0, 0, 0, (u8)(clampf(s_pageT + s_page, 0, 1) * 210)));
				if (s_page < g_endingN) {
					float a = clampf(s_pageT, 0, 1);
					textW(40, 90, 0.6f, RGBA(235, 225, 210, (u8)(255 * a)), 320, g_ending[s_page]);
				}
			}
			if (s_app == APP_PAUSE || s_app == APP_EQUIP) { rect(0, 0, 400, 240, RGBA(0, 0, 0, 120)); textShadow(200, 100, 1.2f, WHITE, C2D_AlignCenter, s_app == APP_EQUIP ? "AUSRÜSTUNG" : "PAUSE"); }
		}
		if (g.fade > 0) rect(0, 0, 400, 240, RGBA(0, 0, 0, (u8)(255 * g.fade)));

		C2D_TargetClear(bottom, RGBA(10, 8, 14, 255));
		C2D_SceneBegin(bottom);
		switch (s_app) {
		case APP_TITLE: bottomTitle(kDown); break;
		case APP_HELP: bottomHelp(kDown); break;
		case APP_PAUSE: bottomPause(kDown); break;
		case APP_EQUIP: bottomEquip(kDown); break;
		case APP_INTRO: header("Veyra"); text(160, 110, 0.5f, DIM, C2D_AlignCenter, "Tippe oder drücke A"); break;
		case APP_PLAY:
			if (g.ui == UI_REST) bottomRest(kDown);
			else if (g.ui == UI_SHOP) bottomShop(kDown);
			else bottomPlay(kDown);
			break;
		}
		C3D_FrameEnd(0);
	}

	if (s_app == APP_PLAY || s_app == APP_PAUSE) saveWrite();
	audio_exit();
	gfx3ds_exit();
	C2D_TextBufDelete(s_tbuf);
	C2D_Fini();
	C3D_Fini();
	irrstExit();
	gfxExit();
	return 0;
}
