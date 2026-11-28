/*
 * projectile.h - Projectile System.
 *   Shots    : fired by the player (four weapons, EX shots, super).
 *   Bullets  : fired by enemies and bosses (many kinds, some parryable).
 *   Hazards  : per-frame damage zones registered by bosses (punches, waves...).
 *   Hurtboxes: per-frame target zones that player shots can damage.
 */
#ifndef INK_PROJECTILE_H
#define INK_PROJECTILE_H
#include <stdint.h>

/* ---------------- player shots ---------------- */
typedef enum {
	SH_QUILL, SH_SPLAT, SH_NIB, SH_BOMB,
	SH_EX_QUILL, SH_EX_SPLAT, SH_EX_NIB, SH_EX_BOMB, SH_SUPER
} ShotType;

typedef struct {
	int active;
	ShotType type;
	float x, y, vx, vy, r, dmg;
	float ox, oy;      /* origin (boomerang) */
	int life, t;
	int pierce;        /* passes through targets */
	int hitCd;         /* multi-hit cooldown */
	int hitEvery;      /* frames between multi-hits (0 = dies on hit) */
	float charge;
} Shot;

#define MAX_SHOTS 64
extern Shot g_shots[MAX_SHOTS];
Shot* shot_spawn(ShotType t, float x, float y, float vx, float vy, float dmg);

/* ---------------- enemy bullets ---------------- */
typedef enum {
	BK_BALL, BK_BUBBLE, BK_SOAPBOMB, BK_FOAM, BK_DUCK, BK_DROP,
	BK_BUTTON, BK_NEEDLE, BK_PUPPET,
	BK_GEAR, BK_BIRD, BK_TIMEBOMB, BK_SPRING,
	BK_SEED, BK_SPORE, BK_FRUIT, BK_THORN,
	BK_CARD, BK_DOVE, BK_RABBIT, BK_STAR,
	BK_ACORN, BK_BRICK, BK_FLAME, BK_WAX, BK_NOTE, BK_SPARKBALL,
	BK_COUNT
} BulletKind;

enum {
	BF_PARRY = 1, BF_GRAVITY = 2, BF_BOUNCE = 4, BF_HOMING = 8, BF_FAKE = 16,
	BF_SHOOTABLE = 32, BF_FLOORKILL = 64, BF_ROLL = 128, BF_NOCULL = 256, BF_FROZEN = 512
};

typedef struct {
	int active, kind, flags;
	float x, y, vx, vy, ax, ay, r, rot, vrot;
	int t, life;
	float hp;
	uint32_t color;
	float p[4];
} Bullet;

#define MAX_BULLETS 140
extern Bullet g_bullets[MAX_BULLETS];
extern int g_bulletsFrozen; /* Professor Clockwork's time stop */
Bullet* bullet_spawn(int kind, float x, float y, float vx, float vy, int flags);
Bullet* bullet_aimed(int kind, float x, float y, float speed, int flags); /* aimed at the player */
void bullet_kill(Bullet* b, int effect);
void bullets_clear(int effect);

/* ---------------- hazards & hurtboxes ---------------- */
typedef struct { float x, y, w, h, r; int circle; } Hazard;
#define MAX_HAZARDS 24
extern Hazard g_hz[MAX_HAZARDS];
extern int g_hzCount;
void hz_clear(void);
void hz_rect(float x, float y, float w, float h);
void hz_circle(float x, float y, float r);

typedef enum { OWN_BOSS, OWN_ENEMY, OWN_BULLET } Owner;
typedef struct { float x, y, w, h, r; int circle; Owner own; int idx; } Hurt;
#define MAX_HURT 48
extern Hurt g_hurt[MAX_HURT];
extern int g_hurtCount;
void hurt_clear(void);
void hurt_circle(float x, float y, float r, Owner own, int idx);
void hurt_rect(float x, float y, float w, float h, Owner own, int idx);

/* callback into the game: a shot dealt damage */
extern void (*g_onDamage)(Owner own, int idx, float dmg, float x, float y);

void proj_clear(void);
void proj_update(void);
void proj_draw_shots(void);
void proj_draw_bullets(void);
void bullet_draw_one(const Bullet* b); /* also used for previews */

#endif
