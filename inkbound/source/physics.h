/*
 * physics.h - Physics Engine.
 * The world is a set of axis-aligned solids (static, one-way, moving,
 * hazard, secret). Bodies use feet-centre coordinates (x = centre, y = bottom)
 * and are resolved axis by axis, which is exact and cheap for a platformer.
 */
#ifndef INK_PHYSICS_H
#define INK_PHYSICS_H

enum {
	SF_SOLID = 1,      /* blocks from all sides */
	SF_ONEWAY = 2,     /* can be jumped through from below, dropped through with down+jump */
	SF_HAZARD = 4,     /* hurts on contact (thorns, spikes) */
	SF_MOVING = 8,     /* moves along an axis (sinusoidal), carries bodies */
	SF_SECRET = 16,    /* looks like a wall, but is passable -> hidden areas */
	SF_CRUMBLE = 32,   /* falls shortly after being stood on */
	SF_DEAD = 64
};

typedef struct {
	float x, y, w, h;      /* top-left */
	float bx, by;          /* base position for movers */
	float dx, dy;          /* movement this frame */
	float rangeX, rangeY, speed, phase;
	int flags;
	int style;             /* visual style index for the level renderer */
	int timer;             /* crumble timer */
	float reveal;          /* secret walls fade when the player is inside */
} Solid;

#define MAX_SOLIDS 192
typedef struct {
	Solid s[MAX_SOLIDS];
	int n;
	float gravity;
	float width, height;   /* world bounds */
	float killY;           /* falling below this = pit */
	int frame;
} World;

typedef struct {
	float x, y, w, h;      /* feet centre, size */
	float vx, vy;
	int onGround, hitWall, hitCeil;
	int ground;            /* index of solid we stand on, -1 none */
	int dropThrough;       /* frames during which one-way platforms are ignored */
} Body;

extern World g_world;

void world_clear(float w, float h);
int world_add(float x, float y, float w, float h, int flags, int style);
int world_add_mover(float x, float y, float w, float h, int flags, int style, float rx, float ry, float speed, float phase);
void world_update(void);
void body_move(Body* b);
int world_touch_flags(float x, float y, float w, float h, int flags);
int world_point_solid(float x, float y);
float world_ground_below(float x, float y); /* y of the first solid top below (x,y), or 1e9 */

#endif
