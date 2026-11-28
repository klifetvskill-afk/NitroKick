// Menues, HUD und Spielablauf (plattformunabhaengig)
#pragma once
#include <stdint.h>

enum {
	K_A = 1 << 0, K_B = 1 << 1, K_X = 1 << 2, K_Y = 1 << 3, K_L = 1 << 4, K_R = 1 << 5,
	K_START = 1 << 6, K_SELECT = 1 << 7, K_UP = 1 << 8, K_DOWN = 1 << 9, K_LEFT = 1 << 10, K_RIGHT = 1 << 11,
	K_DUP = 1 << 12, K_DDOWN = 1 << 13, K_DLEFT = 1 << 14, K_DRIGHT = 1 << 15, K_TOUCH = 1 << 16
};

typedef struct {
	uint32_t down, held;     // K_* Bits
	int touchDown;           // Touchscreen gerade beruehrt
	int tx, ty;
	float cx, cy;            // Schiebepad -1..1
} UiInput;

void ui_init(const char* savePath, const char* saveDir);
void ui_update(const UiInput* in, float dt);     // Spiellogik
void ui_draw_top3d(void);                        // 3D-Szene oben
void ui_draw_top2d(void);                        // HUD / Overlays oben (400x240)
void ui_draw_bottom(void);                       // Touchscreen (320x240), inkl. Menue-Logik
unsigned ui_top_clear_color(void);               // 0xRRGGBB
int ui_want_quit(void);
int ui_want_keyboard(void);                      // 1 = Namenstastatur oeffnen (einmalig)
const char* ui_player_name(void);
void ui_set_player_name(const char* name);
void ui_save(void);
// Fuer PC-Tests: Bildschirm direkt waehlen
void ui_debug_screen(int screen, float t);
