/*
 * game.h - shared game context, scene state machine and cross-module API.
 */
#ifndef INK_GAME_H
#define INK_GAME_H
#include "util.h"
#include "ink.h"
#include "gfx.h"
#include "input.h"
#include "physics.h"
#include "collision.h"

#define FPS 60
#define FLOOR_Y 206.0f   /* floor height in boss arenas */

typedef enum {
	SC_TITLE, SC_MAP, SC_SHOP, SC_BOSS, SC_LEVEL, SC_RESULTS, SC_GAMEOVER, SC_CREDITS
} Scene;

typedef enum { DIFF_EASY, DIFF_NORMAL, DIFF_EXPERT } Difficulty;

enum { NUM_BOSSES = 5, NUM_LEVELS = 3, NUM_WEAPONS = 4, COINS_PER_LEVEL = 5 };

/* charms (one can be equipped) and super arts */
enum { CHARM_HEART, CHARM_VANISH, CHARM_SPRING, CHARM_INKWELL, CHARM_ROSE, CHARM_SWIFT, NUM_CHARMS };
enum { SUPER_TSUNAMI, SUPER_INVIS, SUPER_SPLASH, NUM_SUPERS };
extern const char* g_charmNames[NUM_CHARMS];
extern const char* g_charmDesc[NUM_CHARMS];
extern const char* g_superNames[NUM_SUPERS];
extern const char* g_superDesc[NUM_SUPERS];
int charm_on(int c);

/* per-attempt statistics (used for the grade) */
typedef struct {
	int frames;
	int hitsTaken;
	int parries;
	int supers;
	int coins;
	float damageDealt;
	float bossProgress;  /* 0..1 how far the fight went (shown on game over) */
} FightStats;

typedef struct {
	Scene scene;
	int frame;           /* global frame counter */
	int sceneTimer;
	Difficulty diff;
	int bossId;          /* active boss (0..4) or -1 */
	int levelId;         /* active level (0..2) or -1 */
	float camX, camY;    /* world camera (top-left) */
	float shake;         /* screen shake magnitude */
	int hitstop;         /* freeze frames (impact) */
	int paused, pauseSel;
	int optionsOpen;
	FightStats stats;
	int lastGrade;
	int resultIsLevel;
	int firstClear;
	int rewardCoins;
	float stereo;        /* 3D slider * enabled */
	int quitRequest;
	char toast[48]; int toastTimer;
	float flash;         /* white screen flash */
	float iris;          /* scene transition iris (1 = open) */
	float beat;          /* 0..1 position inside the current musical beat */
} Game;

extern Game G;

/* scene control (game.c) */
void game_init(void);
void game_update(void);
void game_draw_top(float eye);
void game_draw_bottom(void);
void game_change_scene(Scene s);
void game_start_boss(int boss, Difficulty d);
void game_start_level(int level);
void game_fight_won(void);
void game_player_died(void);
void game_retry(int fromCheckpoint);
void game_toast(const char* msg);
float diff_mul(float easy, float normal, float expert);
void cam_shake(float amount);
void hitstop(int frames);
/* rhythmic 'rubber hose' bounce: everything idles in time with the music */
static inline float beat_bounce(void) { return sinf(G.beat * TAU_F); }
static inline float beat_hop(void) { return fabsf(sinf(G.beat * PI_F)); }

/* grade helpers (ui.c) */
const char* grade_name(int g);
int grade_compute(const FightStats* s, int hpLeft, int hpMax, float parTime, Difficulty d, int* breakdown);

#endif
