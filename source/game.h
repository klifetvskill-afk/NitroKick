// NitroKick - Spiellogik (Physik, KI, Regeln). Plattformunabhaengig.
#pragma once
#include "mathx.h"

#define MAX_CARS 6
#define MAX_SEGS 64
#define MAX_PADS 8
#define MAX_PARTICLES 220

#define CAR_HL 1.2f   // halbe Laenge der Hitbox
#define CAR_HH 0.45f  // halbe Hoehe der Hitbox
#define BALL_R 1.5f
#define ARENA_Z 7.0f  // halbe Tiefe der Arena (nur Optik)
#define ARENA_RB 3.5f // Radius der unteren Arena-Ecken
#define GOAL_RR 1.0f  // Rundung hinten im Tor

enum { NUM_MAPS = 5 };
enum { NUM_GOALFX = 5 };
enum { NUM_BODIES = 5, NUM_PAINTS = 6, NUM_ACCENTS = 12, NUM_WHEELS = 4, NUM_TOPPERS = 5, NUM_TRAILS = 8 };

typedef struct {
	const char* name;
	const char* desc;
	float W, H, GH, GD, R;   // halbe Laenge, Hoehe, Torhoehe, Tortiefe, Eckradius
	float gravity;           // Schwerkraft fuer Autos
	float ballGravity;
	float grip;              // 1 = normal, < 1 = rutschig
	unsigned sky, skyLow;    // 0xRRGGBB
	unsigned floorA, floorB, wall, wallAccent, rim, line;
	int theme;               // 0 Stadion, 1 Neon, 2 Wueste, 3 Eis, 4 Orbit
} MapDef;

extern const MapDef g_maps[NUM_MAPS];
// Tor sitzt mittig in der Seitenwand
static inline float goal_y0(const MapDef* m) { return (m->H - m->GH) * 0.5f; }
static inline float goal_y1(const MapDef* m) { return (m->H + m->GH) * 0.5f; }

typedef struct {
	unsigned char body, paint, accent, wheel, topper, trail;
} CarStyle;

typedef struct {
	float sx, sy;      // Stick -1..1
	int jumpPressed;   // Flanke
	int boost;         // gehalten
	int rollPressed;   // (nicht mehr benutzt)
	int lHeld, rHeld;  // L/R: antippen = 180-Grad-Wende, halten = Air Roll
} Input;

typedef struct {
	V2 pos, vel;
	float ang, angVel;
	int face;          // +1 / -1 : bestimmt, wo "oben" ist
	int team;          // 0 = Blau (verteidigt links), 1 = Orange
	int human;
	int grounded;
	V2 groundN;
	float boost;
	float jumpTimer;
	int jumps;
	int flipReset;     // Flip durch Radkontakt mit dem Ball zurueckbekommen
	int contactZone;   // 1 = Unterseite, 2 = Heck, 3 = Front (fuer Purple/Gold Shots)
	float contactTimer;
	float rollAngle;   // Air-Roll-Winkel (zusaetzlich zur Seite 'face')
	float lrTime;
	int lrDir;
	int goalFx;        // Torjubel-Stil
	float airTime;
	float noGround;
	float dodgeTimer;
	int driveSign;
	V2 latchStick;
	float turnAnim;    // 1 -> 0 waehrend Wendeanimation
	float rollAnim;
	float wheelRot;
	float touchTimer;
	V2 touchN;
	int touching;
	int boosting;
	float boostFx;
	CarStyle style;
	Input in;
	// Bot
	float skill;       // 0..1
	int botRole;
	float botThink;
	V2 botTarget;
	float botJumpHold;
	int botWantDodge;
	float botAerial;
	float botDodgeUp;  // Hoehenanteil des geplanten Flips
	int botMode;       // 0 Angriff, 1 Unterstuetzung, 2 Torwart
	// Statistik
	int goals, shots, saves;
} Car;

enum { SHOT_NONE, SHOT_PURPLE, SHOT_GOLD, SHOT_CRIT, SHOT_PINCH };
typedef struct { V2 pos, vel; float rot; int lastTouch; int lastTouchTeam; int hidden; int shot; } Ball; // shot: Leuchteffekt
typedef struct { float x; int big; float timer; } Pad;
typedef struct { V2 a, b, d, n; float len, tA, tB; } Seg; // tA/tB: erweiterter Bereich an konvexen Ecken

typedef struct {
	V3 pos, vel;
	float life, maxLife, size;
	unsigned color;
	int active;
} Particle;

enum { ST_COUNTDOWN, ST_PLAY, ST_GOAL, ST_END };
enum {
	EV_HIT = 1, EV_GOAL = 2, EV_JUMP = 4, EV_BEEP = 8, EV_GO = 16,
	EV_PAD = 32, EV_DODGE = 64, EV_END = 128, EV_WALL = 256, EV_BIGHIT = 512, EV_SPECIAL = 1024
};

typedef struct {
	int mapIndex;
	int teamSize;     // 1..3
	int difficulty;   // 0..2
	int minutes;      // Spielzeit
	CarStyle playerStyle;
	int playerTeam;   // 0 = Blau, 1 = Orange
	int playerGoalFx; // Torjubel des Spielers
} MatchSetup;

typedef struct {
	MapDef map;
	MatchSetup setup;
	Seg segs[MAX_SEGS]; int nsegs;
	Car cars[MAX_CARS]; int ncars;
	Ball ball;
	Pad pads[MAX_PADS]; int npads;
	Particle parts[MAX_PARTICLES];
	int score[2];
	float timeLeft;
	int overtime;
	int state;
	float stateTimer;
	int lastGoalTeam;
	int lastCount;
	unsigned events;
	V2 eventPos;
	float hitStrength;
	int callout;          // zuletzt ausgeloester Spezialschuss (SHOT_*)
	int goalShot;         // Spezialschuss, mit dem das letzte Tor fiel
	float calloutTimer;
	float shake;
	unsigned rng;
	float gameTime;
	V2 pred[40];       // Ballvorhersage (alle 0.05 s) fuer die Bots
	int npred;
} Game;

void game_init(Game* g, const MatchSetup* s);
void game_kickoff(Game* g);
void game_update(Game* g, float dt); // dt typischerweise 1/60
void game_build_arena(const MapDef* m, Seg* segs, int* nsegs);
CarStyle game_random_style(unsigned* rng);
unsigned game_rand(unsigned* s);
float game_randf(unsigned* s);
V2 car_forward(const Car* c);
V2 car_up(const Car* c);
