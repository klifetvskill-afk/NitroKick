// NeonDash Spiellogik (plattformunabhaengig)
#pragma once
#include "mathx.h"

#define LANE_W      2.6f
#define WAGON_LEN   13.0f
#define WAGON_H     3.1f
#define WAGON_W     2.3f
#define RAMP_LEN    6.0f
#define MAX_OBS     96
#define MAX_PICK    256
#define MAX_PARTS   96
#define JET_Y       7.5f

enum { OB_LOW, OB_HIGH, OB_WALL, OB_WAGON, OB_RAMP, OB_COUNT };
enum { PU_COIN, PU_MAGNET, PU_JET, PU_SPRING, PU_X2, PU_SHIELD, PU_COUNT };
enum { RS_READY, RS_RUN, RS_CRASH, RS_OVER };
enum { EV_COIN = 1, EV_POWER = 2, EV_JUMP = 4, EV_SLIDE = 8, EV_LANE = 16, EV_STUMBLE = 32, EV_CRASH = 64, EV_LAND = 128, EV_SHIELD = 256, EV_ZONE = 512 };

#define NUM_ZONES 4
typedef struct {
	const char* name;
	unsigned sky, skyTop, fog, ground, rail, wall, bldA, bldB, window, light;
	float night;
} Zone;
extern const Zone g_zones[NUM_ZONES];

typedef struct {
	int type, lane, active;
	float s, len;  // Anfang (naechstes Ende zum Spieler) und Laenge
	float speed;   // >0: faehrt dem Spieler entgegen
	int color;
} Obstacle;

typedef struct {
	int kind, active;
	float s, x, y;
	float t;       // Animation / Einsammeln
	int taken;
} Pickup;

typedef struct { int active; V3 pos, vel; float life, maxLife, size; unsigned color; } Particle;

typedef struct {
	int lane, prevLane;     // Zielspur (-1, 0, 1)
	float x, y, vy;
	float s;                // zurueckgelegte Strecke
	float speed;
	float slide;            // Restzeit Rutschen
	float stumble;          // Restzeit nach Stolpern (zweites Mal = Ende)
	float invuln;
	float anim;             // Laufzyklus
	float tilt;             // Seitenneigung beim Spurwechsel
	float lean;             // Stolper-Wackeln
	int grounded, fastDrop;
	float floorY;
} Runner;

typedef struct {
	int upgrade[4];         // Stufen fuer Magnet, Jetpack, Sprungfedern, x2 (0..5)
	int character;
} RunSetup;

typedef struct {
	int state;
	float t, stateT;
	Runner p;
	Obstacle obs[MAX_OBS];
	Pickup picks[MAX_PICK];
	Particle parts[MAX_PARTS];
	float genS;             // bis hierhin generiert
	float laneEnd[3];       // Ende des letzten Hindernisses pro Spur
	int safeLane;           // garantiert laufbare Spur des letzten Blocks
	float laneSafeS[3];     // letzter Block, in dem die Spur sicher war
	float puTime[PU_COUNT]; // Restzeit der Power-ups
	float puMax[PU_COUNT];
	int shield;
	int coins, multiplier;
	float score;
	unsigned rng;
	unsigned events;
	int zone, lastZone;
	float nextPower;
	int crashType;
	int revives;
	RunSetup setup;
	float lastCoinT; int coinChain;
} Run;

void run_init(Run* r, const RunSetup* setup, unsigned seed);
void run_start(Run* r);
// Eingaben: dir = -1/+1 Spurwechsel, jump, slide (je Flanke)
void run_input(Run* r, int dir, int jump, int slide);
void run_update(Run* r, float dt);
void run_revive(Run* r);
float run_randf(unsigned* s);
float run_powerDuration(const RunSetup* s, int kind);
float run_zoneBlend(const Run* r, int* za, int* zb); // Zonenuebergang
float run_floor_at(const Run* r, float s, float x, float y);
static inline float lane_x(int lane) { return lane * LANE_W; }
