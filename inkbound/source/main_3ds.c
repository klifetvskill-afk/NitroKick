/*
 * main_3ds.c - INKBOUND entry point for Nintendo 3DS / New 2DS XL.
 * Main Game Loop: input -> update -> render top (twice when stereoscopic 3D
 * is active) -> render bottom. Fixed 60 Hz, v-synced through citro3d.
 */
#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <sys/stat.h>
#include "game.h"
#include "gfx_3ds.h"
#include "audio.h"
#include "save.h"

#define SAVE_DIR "sdmc:/3ds/Inkbound"

int plat_read_file(const char* name, void* buf, int maxLen) {
	char path[128]; snprintf(path, sizeof(path), SAVE_DIR "/%s", name);
	FILE* f = fopen(path, "rb");
	if (!f) return -1;
	int n = (int)fread(buf, 1, maxLen, f);
	fclose(f);
	return n;
}

int plat_write_file(const char* name, const void* buf, int len) {
	mkdir("sdmc:/3ds", 0777);
	mkdir(SAVE_DIR, 0777);
	char path[128]; snprintf(path, sizeof(path), SAVE_DIR "/%s", name);
	FILE* f = fopen(path, "wb");
	if (!f) return -1;
	int n = (int)fwrite(buf, 1, len, f);
	fclose(f);
	return n;
}

static uint32_t translate_keys(u32 k) {
	uint32_t b = 0;
	if (k & KEY_A) b |= BTN_A;
	if (k & KEY_B) b |= BTN_B;
	if (k & KEY_X) b |= BTN_X;
	if (k & KEY_Y) b |= BTN_Y;
	if (k & KEY_L) b |= BTN_L;
	if (k & KEY_R) b |= BTN_R;
	if (k & KEY_ZL) b |= BTN_ZL;
	if (k & KEY_ZR) b |= BTN_ZR;
	if (k & KEY_START) b |= BTN_START;
	if (k & KEY_SELECT) b |= BTN_SELECT;
	/* D-pad and circle pad both move */
	if (k & (KEY_DUP | KEY_CPAD_UP)) b |= BTN_UP;
	if (k & (KEY_DDOWN | KEY_CPAD_DOWN)) b |= BTN_DOWN;
	if (k & (KEY_DLEFT | KEY_CPAD_LEFT)) b |= BTN_LEFT;
	if (k & (KEY_DRIGHT | KEY_CPAD_RIGHT)) b |= BTN_RIGHT;
	if (k & KEY_TOUCH) b |= BTN_TOUCH;
	return b;
}

int main(void) {
	osSetSpeedupEnable(true); /* 804 MHz + L2 cache on New 3DS / New 2DS XL */
	gfxInitDefault();
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 4);
	C2D_Init(40000); /* ~240k vertices: spline vector art + stereo 3D */
	C2D_Prepare();
	/* 2x2 super-sampling: render into double size targets, the display transfer
	 * engine averages every 2x2 block -> smooth, anti-aliased ink lines */
	const u32 aaFlags = GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) |
		GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) |
		GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_XY);
	C3D_RenderTarget* topL = C3D_RenderTargetCreate(480, 800, GPU_RB_RGBA8, -1);
	C3D_RenderTarget* topR = C3D_RenderTargetCreate(480, 800, GPU_RB_RGBA8, -1);
	C3D_RenderTarget* bot = C3D_RenderTargetCreate(480, 640, GPU_RB_RGBA8, -1);
	C3D_RenderTargetSetOutput(topL, GFX_TOP, GFX_LEFT, aaFlags);
	C3D_RenderTargetSetOutput(topR, GFX_TOP, GFX_RIGHT, aaFlags);
	C3D_RenderTargetSetOutput(bot, GFX_BOTTOM, GFX_LEFT, aaFlags);
	gfx3ds_init();
	audio_init();
	game_init();

	u64 lastTime = osGetTime();
	float fps = 60; int frames = 0;
	int quitHold = 0;
	char fpsText[32] = "";

	while (aptMainLoop()) {
		hidScanInput();
		u32 held = hidKeysHeld();
		touchPosition tp; hidTouchRead(&tp);
		input_update(translate_keys(held), (held & KEY_TOUCH) != 0, tp.px, tp.py);
		/* hold START + SELECT for one second to quit to the Homebrew Launcher */
		if ((held & KEY_START) && (held & KEY_SELECT)) { if (++quitHold > 60) break; } else quitHold = 0;

		game_update();
		if (G.quitRequest) break;

		float slider = osGet3DSliderState();
		int stereo = g_save.stereo3d && slider > 0.01f;
		gfxSet3D(stereo);

		gfx3ds_frame_begin();
		C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
		C2D_TargetClear(topL, C2D_Color32(0x1d, 0x16, 0x11, 0xFF));
		C2D_SceneBegin(topL); C2D_ViewReset(); C2D_ViewScale(2, 2);
		gfx3ds_set_eye(stereo ? -slider * 1.5f : 0);
		game_draw_top(-1);
		if (stereo) {
			C2D_TargetClear(topR, C2D_Color32(0x1d, 0x16, 0x11, 0xFF));
			C2D_SceneBegin(topR); C2D_ViewReset(); C2D_ViewScale(2, 2);
			gfx3ds_set_eye(slider * 1.5f);
			game_draw_top(1);
		}
		gfx3ds_set_eye(0);
		C2D_TargetClear(bot, C2D_Color32(0xf2, 0xe4, 0xc6, 0xFF));
		C2D_SceneBegin(bot); C2D_ViewReset(); C2D_ViewScale(2, 2);
		game_draw_bottom();
		if (g_save.showFps) {
			gfx_rect(250, 226, 68, 12, C2D_Color32(0, 0, 0, 160));
			gfx_text(254, 227, 9, C2D_Color32(255, 255, 255, 255), ALIGN_LEFT, fpsText);
		}
		C3D_FrameEnd(0);

		frames++;
		u64 now = osGetTime();
		if (now - lastTime >= 1000) {
			fps = frames * 1000.0f / (now - lastTime);
			frames = 0; lastTime = now;
			snprintf(fpsText, sizeof(fpsText), "%.1f FPS", fps);
		}
	}
	save_write();
	audio_exit();
	gfx3ds_exit();
	C2D_Fini();
	C3D_Fini();
	gfxExit();
	return 0;
}
