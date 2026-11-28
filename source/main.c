// NitroKick - 3D-Autofussball fuer den (New) Nintendo 3DS / 2DS
// 3DS-spezifischer Teil: Initialisierung, Eingabe, Bildschirmtastatur, citro2d-Zeichenfunktionen
#include <3ds.h>
#include <citro3d.h>
#include <citro2d.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "game.h"
#include "scene.h"
#include "audio.h"
#include "ui.h"
#include "ui_draw.h"

void gfx3ds_init(void);
void gfx3ds_exit(void);

#define DISPLAY_TRANSFER_FLAGS \
	(GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
	 GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
	 GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

// ---------------------------------------------------------------- citro2d-Zeichenfunktionen
static C2D_TextBuf s_tbuf;

void ud_rect(float x, float y, float w, float h, ucol c) { C2D_DrawRectSolid(x, y, 0.5f, w, h, c); }
void ud_grad(float x, float y, float w, float h, ucol tl, ucol tr, ucol bl, ucol br) { C2D_DrawRectangle(x, y, 0.5f, w, h, tl, tr, bl, br); }
void ud_circle(float x, float y, float r, ucol c) { C2D_DrawCircleSolid(x, y, 0.5f, r, c); }
void ud_tri(float x0, float y0, float x1, float y1, float x2, float y2, ucol c) { C2D_DrawTriangle(x0, y0, c, x1, y1, c, x2, y2, c, 0.5f); }
void ud_line(float x0, float y0, float x1, float y1, float w, ucol c) { C2D_DrawLine(x0, y0, c, x1, y1, c, w, 0.5f); }
void ud_text(float x, float y, float size, ucol c, int align, const char* s) {
	if (!s || !s[0]) return;
	C2D_Text t;
	C2D_TextParse(&t, s_tbuf, s);
	C2D_TextOptimize(&t);
	u32 flags = C2D_WithColor | (align == UA_CENTER ? C2D_AlignCenter : (align == UA_RIGHT ? C2D_AlignRight : C2D_AlignLeft));
	C2D_DrawText(&t, flags, x, y, 0.5f, size, size, c);
}
float ud_text_w(float size, const char* s) {
	if (!s || !s[0]) return 0;
	C2D_Text t;
	C2D_TextParse(&t, s_tbuf, s);
	float w = 0, h = 0;
	C2D_TextGetDimensions(&t, size, size, &w, &h);
	return w;
}

// ---------------------------------------------------------------- Eingabe
static void readInput(UiInput* in) {
	hidScanInput();
	u32 kd = hidKeysDown(), kh = hidKeysHeld();
	memset(in, 0, sizeof(*in));
	static const struct { u32 hw; uint32_t k; } map[] = {
		{ KEY_A, K_A }, { KEY_B, K_B }, { KEY_X, K_X }, { KEY_Y, K_Y },
		{ KEY_L | KEY_ZL, K_L }, { KEY_R | KEY_ZR, K_R }, { KEY_START, K_START }, { KEY_SELECT, K_SELECT },
		{ KEY_UP, K_UP }, { KEY_DOWN, K_DOWN }, { KEY_LEFT, K_LEFT }, { KEY_RIGHT, K_RIGHT },
		{ KEY_DUP, K_DUP }, { KEY_DDOWN, K_DDOWN }, { KEY_DLEFT, K_DLEFT }, { KEY_DRIGHT, K_DRIGHT }, { KEY_TOUCH, K_TOUCH },
	};
	for (unsigned i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
		if (kd & map[i].hw) in->down |= map[i].k;
		if (kh & map[i].hw) in->held |= map[i].k;
	}
	if (kd & KEY_TOUCH) {
		touchPosition tp;
		hidTouchRead(&tp);
		in->touchDown = 1; in->tx = tp.px; in->ty = tp.py;
	}
	circlePosition cp;
	hidCircleRead(&cp);
	in->cx = cp.dx / 150.0f;
	in->cy = cp.dy / 150.0f;
}

static void openNameKeyboard(void) {
	SwkbdState kb;
	char buf[24];
	swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, 16);
	swkbdSetHintText(&kb, "Dein Spielername");
	swkbdSetInitialText(&kb, ui_player_name());
	swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
	swkbdSetButton(&kb, SWKBD_BUTTON_LEFT, "Abbrechen", false);
	swkbdSetButton(&kb, SWKBD_BUTTON_RIGHT, "OK", true);
	memset(buf, 0, sizeof buf);
	if (swkbdInputText(&kb, buf, sizeof buf) == SWKBD_BUTTON_CONFIRM && buf[0]) ui_set_player_name(buf);
}

// ---------------------------------------------------------------- main
int main(int argc, char** argv) {
	osSetSpeedupEnable(true);
	gfxInitDefault();
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 2);
	C2D_Init(C2D_DEFAULT_MAX_OBJECTS * 4);
	C2D_Prepare();

	C3D_RenderTarget* top = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
	C3D_RenderTargetSetOutput(top, GFX_TOP, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);
	C3D_RenderTarget* bottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);

	s_tbuf = C2D_TextBufNew(6000);
	gfx3ds_init();
	audio_init();
	scene_init();
	mkdir("sdmc:/3ds", 0777);
	ui_init("sdmc:/3ds/NitroKick/save.bin", "sdmc:/3ds/NitroKick");

	u64 last = osGetTime();
	while (aptMainLoop() && !ui_want_quit()) {
		if (ui_want_keyboard()) { openNameKeyboard(); last = osGetTime(); }
		UiInput in;
		readInput(&in);
		u64 now = osGetTime();
		float dt = (now - last) / 1000.0f;
		last = now;
		if (dt > 0.05f) dt = 0.05f;
		ui_update(&in, dt);

		C2D_TextBufClear(s_tbuf);
		C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
		C3D_RenderTargetClear(top, C3D_CLEAR_ALL, (ui_top_clear_color() << 8) | 0xFF, 0);
		C3D_FrameDrawOn(top);
		ui_draw_top3d();

		C2D_Prepare();
		C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
		C2D_SceneBegin(top);
		ui_draw_top2d();

		C2D_TargetClear(bottom, C2D_Color32(9, 13, 30, 255));
		C2D_SceneBegin(bottom);
		ui_draw_bottom();
		C3D_FrameEnd(0);
	}

	ui_save();
	audio_exit();
	gfx3ds_exit();
	C2D_TextBufDelete(s_tbuf);
	C2D_Fini();
	C3D_Fini();
	gfxExit();
	return 0;
}
