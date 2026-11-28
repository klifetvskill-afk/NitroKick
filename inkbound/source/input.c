/* input.c - Input Manager implementation (remappable bindings, auto-repeat) */
#include "input.h"
#include <string.h>

Input g_in;
uint32_t g_bind[ACT_COUNT];
uint32_t g_bind2[ACT_COUNT];

static const uint32_t s_btnByIndex[BTN_REMAPPABLE_COUNT] = {
	BTN_A, BTN_B, BTN_X, BTN_Y, BTN_L, BTN_R, BTN_ZL, BTN_ZR, BTN_START, BTN_SELECT
};
static const char* s_btnNames[BTN_REMAPPABLE_COUNT] = { "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "START", "SELECT" };
static const char* s_actNames[ACT_COUNT] = { "Jump / Parry", "Shoot", "EX / Super", "Switch Weapon", "Dash", "Lock", "Pause", "Options" };

void input_default_bindings(void) {
	/* same button positions as the classic run & gun pad layout:
	 * bottom face = jump, left = shoot, right = EX, top = swap, shoulders = dash / lock */
	g_bind[ACT_JUMP] = BTN_B;
	g_bind[ACT_SHOOT] = BTN_Y;
	g_bind[ACT_EX] = BTN_A;
	g_bind[ACT_SWITCH] = BTN_X;
	g_bind[ACT_DASH] = BTN_L;
	g_bind[ACT_LOCK] = BTN_R;
	g_bind[ACT_PAUSE] = BTN_START;
	g_bind[ACT_OPTIONS] = BTN_SELECT;
	memset(g_bind2, 0, sizeof(g_bind2));
	g_bind2[ACT_DASH] = BTN_ZL;
	g_bind2[ACT_LOCK] = BTN_ZR;
}

uint32_t input_button_by_index(int i) { return (i >= 0 && i < BTN_REMAPPABLE_COUNT) ? s_btnByIndex[i] : BTN_A; }
const char* input_button_name(uint32_t btn) {
	for (int i = 0; i < BTN_REMAPPABLE_COUNT; i++) if (s_btnByIndex[i] == btn) return s_btnNames[i];
	return "?";
}
const char* input_action_name(Action a) { return (a < ACT_COUNT) ? s_actNames[a] : "?"; }

void input_update(uint32_t raw, int touching, int tx, int ty) {
	uint32_t prevHeld = g_in.held;
	g_in.rawPrev = g_in.raw;
	g_in.raw = raw;
	uint32_t held = 0;
	for (int a = 0; a < ACT_COUNT; a++) if (raw & (g_bind[a] | g_bind2[a])) held |= 1u << a;
	g_in.held = held;
	g_in.pressed = held & ~prevHeld;
	g_in.released = prevHeld & ~held;
	g_in.left = (raw & BTN_LEFT) != 0;
	g_in.right = (raw & BTN_RIGHT) != 0;
	g_in.up = (raw & BTN_UP) != 0;
	g_in.down = (raw & BTN_DOWN) != 0;

	/* menu navigation with key repeat */
	int dx = g_in.right - g_in.left, dy = g_in.down - g_in.up;
	uint32_t dirNow = raw & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT);
	uint32_t dirNew = dirNow & ~g_in.rawPrev;
	g_in.dirPressedX = g_in.dirPressedY = 0;
	if (dirNew) { g_in.dirPressedX = dx; g_in.dirPressedY = dy; g_in.repeatTimer = 22; }
	else if (dirNow) {
		if (--g_in.repeatTimer <= 0) { g_in.dirPressedX = dx; g_in.dirPressedY = dy; g_in.repeatTimer = 6; }
	}

	g_in.touchPressed = touching && !g_in.touch;
	g_in.touch = touching;
	if (touching) { g_in.touchX = tx; g_in.touchY = ty; }
}
