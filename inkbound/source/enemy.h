/*
 * enemy.h - Enemy System for the run & gun levels (regular enemies and the
 * three mini-bosses). Enemies sleep until the camera reaches them.
 */
#ifndef INK_ENEMY_H
#define INK_ENEMY_H
#include "physics.h"

typedef enum {
	EN_ACORN, EN_MUSHROOM, EN_WASP, EN_RAT, EN_LAMPGHOST, EN_CHIMNEY, EN_WAXDRONE, EN_CANDLE, EN_VENT,
	EN_MB_STUMP, EN_MB_CAT, EN_MB_GOLEM,
	EN_COUNT
} EnemyType;

typedef struct {
	int active, awake, type, state, timer, t;
	Body body;
	float hp, maxHp, flash;
	float hx, hy;      /* home position */
	int facing;
	float p[6];
} Enemy;

#define MAX_ENEMIES 48
extern Enemy g_en[MAX_ENEMIES];

void enemy_clear(void);
int enemy_spawn(EnemyType t, float x, float y);
void enemy_update(void);
void enemy_draw(void);
void enemy_damage(int idx, float dmg, float x, float y);
const char* enemy_name(EnemyType t);
int enemy_is_miniboss(EnemyType t);

#endif
