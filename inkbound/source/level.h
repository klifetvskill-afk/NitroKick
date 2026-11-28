/*
 * level.h - Level Manager for the three run & gun stages:
 *   0 Inkwell Woods      (forest, mini-boss Old Stumpy)
 *   1 Gaslight Alley     (night rooftops, mini-boss Alley Accordion)
 *   2 Candlewick Factory (wax factory, mini-boss Wick Golem)
 * Each level has platforms, hazards, enemies, 5 coins (some in hidden areas
 * behind fake walls), a checkpoint, a mini-boss arena and an exit.
 */
#ifndef INK_LEVEL_H
#define INK_LEVEL_H

typedef struct {
	int id;
	float length;
	float lockLeft;        /* mini-boss arena left edge */
	float trigger;         /* player x that starts the mini-boss */
	int mbIdx, mbActive, mbDone;
	int wallL, wallR;      /* arena walls (solid indices) */
	float exitX, exitY;
	float checkX, checkY; int checkHit;
	struct { float x, y; int taken; } coins[5];
	int coinsThisRun;
	int finished;
	float secretsFound;
} Level;

extern Level g_level;
extern const char* g_levelNames[3];

void level_load(int id);
void level_update(void);
void level_camera(void);
void level_draw_bg(void);
void level_draw_world(void);
void level_draw_fg(void);
void level_miniboss_defeated(void);
int level_miniboss_active(void);
float level_lock_left(void);
float level_progress(void);
void level_respawn_checkpoint(void);

#endif
