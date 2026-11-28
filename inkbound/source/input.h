/*
 * input.h - Input Manager.
 * The platform layer delivers a bitmask of physical buttons (BTN_*) and the
 * touch state. The input manager maps them onto game actions through a fully
 * remappable binding table (stored in the save file).
 */
#ifndef INK_INPUT_H
#define INK_INPUT_H
#include <stdint.h>

/* physical buttons (own enum, translated from libctru KEY_* in main_3ds.c) */
enum {
	BTN_A = 1 << 0, BTN_B = 1 << 1, BTN_X = 1 << 2, BTN_Y = 1 << 3,
	BTN_L = 1 << 4, BTN_R = 1 << 5, BTN_ZL = 1 << 6, BTN_ZR = 1 << 7,
	BTN_START = 1 << 8, BTN_SELECT = 1 << 9,
	BTN_UP = 1 << 10, BTN_DOWN = 1 << 11, BTN_LEFT = 1 << 12, BTN_RIGHT = 1 << 13,
	BTN_TOUCH = 1 << 14
};
#define BTN_REMAPPABLE_COUNT 10 /* A B X Y L R ZL ZR START SELECT */

typedef enum {
	ACT_JUMP, ACT_SHOOT, ACT_EX, ACT_SWITCH, ACT_DASH, ACT_LOCK, ACT_PAUSE, ACT_OPTIONS,
	ACT_COUNT
} Action;

typedef struct {
	uint32_t raw, rawPrev;          /* physical buttons */
	uint32_t held, pressed, released; /* actions (bit = 1<<Action) */
	int left, right, up, down;      /* direction held (dpad or circle pad) */
	int dirPressedX, dirPressedY;   /* menu navigation, with auto-repeat */
	int touch, touchPressed, touchX, touchY;
	int repeatTimer;
} Input;

extern Input g_in;
extern uint32_t g_bind[ACT_COUNT]; /* action -> physical button bit */
extern uint32_t g_bind2[ACT_COUNT]; /* fixed secondary button (ZL/ZR) */

void input_default_bindings(void);
void input_update(uint32_t rawButtons, int touching, int tx, int ty);
static inline int act_held(Action a) { return (g_in.held >> a) & 1; }
static inline int act_pressed(Action a) { return (g_in.pressed >> a) & 1; }
static inline int act_released(Action a) { return (g_in.released >> a) & 1; }
/* menu helpers (always on fixed buttons A = confirm, B = back) */
static inline int menu_ok(void) { return ((g_in.raw & ~g_in.rawPrev) & BTN_A) != 0; }
static inline int menu_back(void) { return ((g_in.raw & ~g_in.rawPrev) & BTN_B) != 0; }
static inline int raw_pressed(uint32_t b) { return ((g_in.raw & ~g_in.rawPrev) & b) != 0; }
const char* input_button_name(uint32_t btn);
uint32_t input_button_by_index(int i);
const char* input_action_name(Action a);

#endif
