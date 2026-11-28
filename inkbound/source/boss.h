/*
 * boss.h - Boss AI framework.
 * Each boss is a state machine (B.state = current attack, B.timer = frames in
 * that attack) with three phases. The framework handles intro, phase
 * transitions (at 66% / 33% HP), damage, difficulty scaling, attack warnings
 * (telegraphs) and the death sequence. Boss specific behaviour lives in
 * boss_bubbles.c, boss_marionette.c, boss_clockwork.c, boss_rotten.c and
 * boss_illusionist.c.
 */
#ifndef INK_BOSS_H
#define INK_BOSS_H
#include "game.h"

typedef struct {
	int id;
	int phase;          /* 1..3 */
	int state, timer;   /* attack state machine */
	int lastAttack, count;
	int t;              /* frames since fight start */
	float x, y, vx, vy;
	float hp, maxHp;
	float flash;        /* hit flash */
	int facing;
	int intro;          /* >0 during the intro */
	int transition;     /* >0 during a phase change */
	int dying, deathT;
	float fx, fy;       /* visual centre (for transformation effects) */
	float squash;       /* anticipation squash when an attack starts */
	float p[24];
	int ip[8];
	float q[16];        /* phase 4 state */
} Boss;

typedef struct {
	const char* name;
	const char* title;
	const char* quote;
	const char* arena;
	float hp;
	float parTime;       /* seconds for full time score */
	int song;
	uint32_t color;
	void (*init)(void);
	void (*update)(void);
	void (*draw)(void);
	void (*drawBg)(void);
	void (*drawFg)(void);
	void (*portrait)(float x, float y, float s);
} BossDef;

extern Boss B;
extern const BossDef* g_bossDefs[5];
extern const BossDef BOSS_BUBBLES, BOSS_MARIONETTE, BOSS_CLOCKWORK, BOSS_ROTTEN, BOSS_ILLUSIONIST;

void boss_start(int id);
void boss_update(void);
void boss_draw(void);
void boss_draw_bg(void);
void boss_draw_fg(void);
void boss_damage(float dmg, float x, float y);
int boss_vulnerable(void);

/* helpers for boss implementations */
int boss_cd(int frames);              /* cooldown scaled by difficulty */
float boss_spd(void);                 /* projectile speed multiplier */
int boss_expert(void);
void boss_set(int state);             /* enter attack state */
int boss_pick(int n);                 /* random attack 1..n, avoiding repeats */
void boss_hurt(float x, float y, float r);
void boss_warn(float x, float y, float w, float h, int frames);
void boss_warn_draw(void);
void boss_warn_tick(void);
void boss_warn_clear(void);
void boss_tint(float amount, uint32_t c);
float boss_flash_mix(void);
void boss_explosions(float x, float y, float rx, float ry);
void arena_floor(uint32_t top, uint32_t body, int style);

#endif
