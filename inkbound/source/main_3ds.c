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

/* render targets: plain screen targets and 2x2 super-sampled ones (option) */
static C3D_RenderTarget *s_topL, *s_topR, *s_bot, *s_aaL, *s_aaR;
static int s_aaOn = -1;

static void set_aa(int on) {
	if (on == s_aaOn) return;
	const u32 plain = GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) |
		GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO);
	const u32 aa = (plain & ~GX_TRANSFER_SCALING(3)) | GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_XY);
	if (on) { C3D_RenderTargetSetOutput(s_aaL, GFX_TOP, GFX_LEFT, aa); C3D_RenderTargetSetOutput(s_aaR, GFX_TOP, GFX_RIGHT, aa); }
	else { C3D_RenderTargetSetOutput(s_topL, GFX_TOP, GFX_LEFT, plain); C3D_RenderTargetSetOutput(s_topR, GFX_TOP, GFX_RIGHT, plain); }
	s_aaOn = on;
}

static void begin_scene(C3D_RenderTarget* t, float scale, u32 clear) {
	C2D_TargetClear(t, clear);
	C2D_SceneBegin(t);
	C2D_ViewReset();
	if (scale != 1) C2D_ViewScale(scale, scale);
}

int main(void) {
	osSetSpeedupEnable(true); /* 804 MHz + L2 cache on New 3DS / New 2DS XL */
	gfxInitDefault();
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 4);
	C2D_Init(40000); /* ~240k vertices: spline vector art + stereo 3D */
	C2D_Prepare();
	s_topL = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
	s_topR = C2D_CreateScreenTarget(GFX_TOP, GFX_RIGHT);
	s_bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
	s_aaL = C3D_RenderTargetCreate(480, 800, GPU_RB_RGBA8, -1);
	s_aaR = C3D_RenderTargetCreate(480, 800, GPU_RB_RGBA8, -1);
	gfx3ds_init();
	audio_init();
	game_init();
	set_aa((g_save.stereo3d & 2) != 0);

	u64 lastTime = osGetTime();
	int frames = 0, quitHold = 0;
	char fpsText[32] = "";
	/* fixed time step: the game always advances 60 steps per second; if a
	 * frame takes longer to draw, several steps are run before the next one */
	const u64 STEP = SYSCLOCK_ARM11 / 60;
	u64 lastTick = svcGetSystemTick();
	s64 acc = 0;

	while (aptMainLoop()) {
		hidScanInput();
		u32 held = hidKeysHeld();
		touchPosition tp; hidTouchRead(&tp);
		uint32_t raw = translate_keys(held);
		/* hold START + SELECT for one second to quit to the Homebrew Launcher */
		if ((held & KEY_START) && (held & KEY_SELECT)) { if (++quitHold > 60) break; } else quitHold = 0;

		u64 now = svcGetSystemTick();
		acc += (s64)(now - lastTick); lastTick = now;
		int steps = (int)((acc + (s64)STEP / 2) / (s64)STEP);
		if (steps < 1) steps = 1;
		if (steps > 4) { steps = 4; acc = 0; } else acc -= (s64)steps * (s64)STEP;
		if (acc < -(s64)STEP) acc = -(s64)STEP;
		for (int i = 0; i < steps; i++) {
			input_update(raw, (held & KEY_TOUCH) != 0, tp.px, tp.py); /* presses register once */
			game_update();
		}
		if (G.quitRequest) break;

		set_aa((g_save.stereo3d & 2) != 0);
		float slider = osGet3DSliderState();
		int stereo = (g_save.stereo3d & 1) && slider > 0.01f;
		gfxSet3D(stereo);
		float sc = s_aaOn ? 2.0f : 1.0f;
		C3D_RenderTarget* L = s_aaOn ? s_aaL : s_topL;
		C3D_RenderTarget* R = s_aaOn ? s_aaR : s_topR;

		gfx3ds_frame_begin();
		C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
		begin_scene(L, sc, C2D_Color32(0x1d, 0x16, 0x11, 0xFF));
		gfx3ds_set_eye(stereo ? -slider * 1.5f : 0);
		game_draw_top(-1);
		if (stereo) {
			begin_scene(R, sc, C2D_Color32(0x1d, 0x16, 0x11, 0xFF));
			gfx3ds_set_eye(slider * 1.5f);
			game_draw_top(1);
		}
		gfx3ds_set_eye(0);
		begin_scene(s_bot, 1, C2D_Color32(0xf2, 0xe4, 0xc6, 0xFF));
		game_draw_bottom();
		if (g_save.showFps) {
			gfx_rect(236, 226, 82, 12, C2D_Color32(0, 0, 0, 160));
			gfx_text(240, 227, 9, C2D_Color32(255, 255, 255, 255), ALIGN_LEFT, fpsText);
		}
		C3D_FrameEnd(0);

		frames++;
		u64 ms = osGetTime();
		if (ms - lastTime >= 1000) {
			float fps = frames * 1000.0f / (ms - lastTime);
			frames = 0; lastTime = ms;
			snprintf(fpsText, sizeof(fpsText), "%.0f FPS%s", fps, s_aaOn ? " AA" : "");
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
