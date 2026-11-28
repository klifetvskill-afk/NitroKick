/*
 * player.h - Player Controller for "Nibs", the ink-drop hero.
 * Implemented as a finite state machine (PS_*). Supports run, jump (variable
 * height, coyote time, jump buffer), double jump (unlockable), duck, dash with
 * invulnerability, parry, 8-way aim lock, shooting while moving, EX & super.
 */
#ifndef INK_PLAYER_H
#define INK_PLAYER_H
#include "physics.h"

typedef enum {
	PS_IDLE, PS_RUN, PS_AIR, PS_DUCK, PS_DASH, PS_PARRY, PS_HURT, PS_EX, PS_SUPER, PS_DEAD, PS_WIN, PS_INTRO
} PlayerState;

#define ENERGY_CARD 100.0f
#define ENERGY_MAX 500.0f

typedef struct {
	Body body;
	PlayerState state;
	int stateTimer;
	int facing;            /* -1 left, 1 right */
	float aimX, aimY;      /* normalised shot direction */
	int locked;            /* aim lock (L) */
	int hp, maxHp;
	int invuln;            /* i-frames remaining */
	float energy;          /* 0..500, 100 per card */
	int weapon;            /* current weapon index */
	int fireTimer;
	int charge;            /* charged shot */
	int coyote, jumpBuffer;
	int jumpsLeft;         /* double jump */
	int airDash;           /* 1 = air dash available */
	int dashCooldown;
	int parryWindow;
	int shootAnim;
	float anim;            /* animation clock */
	float squash;          /* landing squash & stretch */
	float lastSafeX, lastSafeY;
	int deathTimer;
	int exWeapon;
	int shotsFired;
	int spawnFlash;
	int swapFlash;
	int superInvis;      /* Invisible Ink super */
} Player;

extern Player P;

void player_reset(float x, float y, int fullHp);
void player_update(void);
void player_draw(void);
void player_hurt(int fromX);
int player_vulnerable(void);
float player_cx(void);
float player_cy(void);
void player_add_energy(float e);
int player_weapon_owned(int w);
void player_try_parry(void);

#endif
