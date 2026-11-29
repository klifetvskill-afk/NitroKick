// Spielzustand: Spieler, Gegner, Objekte, Geschosse, Partikel, Fortschritt
#pragma once
#include "level.h"
#include "models.h"

// Eingabe (plattformunabhaengig)
enum { IN_A = 1, IN_B = 2, IN_X = 4, IN_Y = 8, IN_L = 16, IN_R = 32, IN_ZL = 64, IN_ZR = 128, IN_START = 256, IN_SELECT = 512 };
typedef struct { float mx, my, cx, cy; unsigned down, held; } Input;

enum { IT_BOW, IT_BOMB, IT_HOOK, IT_COUNT };

enum {
	A_HUSK, A_HOUND, A_ARCHER, A_KNIGHT, A_WISP, A_BONE, A_STAG, A_QUEEN, A_COLOSSUS, A_UMBRA, A_SHADE, A_NPC, A_TYPES
};

typedef struct {
	int type, alive, spawn;
	V3 p, kv;
	float vy, yaw;
	float hp, maxhp, poise, poiseMax;
	int st, atk, hitId, phase, npc, aware, done;
	float t, cool, hurtT, aux, aux2, walkPh, flash, barrier;
	V3 home, tgt;
	V3 tip, base;
	unsigned light; float lightT;
	V3 head, eruptP;
	float erupt, recoil;
} Actor;

enum { PR_ARROW, PR_EARROW, PR_ORB, PR_BOMB, PR_FIRE, PR_WAVE, PR_HOOK, PR_BEAM };
typedef struct { int type, alive, owner; V3 p, v; float t, life, dmg; } Proj;

enum { PT_SOFT, PT_SPARK, PT_RING, PT_SMOKE, PT_GLUT, PT_LEAF };
typedef struct { V3 p, v; float life, max, size, grav; unsigned col; unsigned char add, type; float rot; } Part;

enum {
	O_CHEST, O_DOOR, O_BOSSDOOR, O_GATE, O_SEALGATE, O_CRACK, O_BLOCK, O_CRYSTAL, O_EYE, O_PLATE, O_SHRINE, O_POT,
	O_HOOK, O_BRAZIER, O_WARP, O_NPC, O_REWARD, O_PORTAL, O_DROP, O_PICKUP, O_MIRROR
};
typedef struct {
	int type, alive, cx, cz, idx, group, param, state, axis;
	float t, anim;
	V3 p;
	unsigned light; // zwischengespeichertes Licht (0 = noch nicht berechnet)
} Obj;

enum {
	PS_MOVE, PS_ROLL, PS_ATK, PS_CHARGE, PS_SPIN, PS_HEAVY, PS_HURT, PS_DRINK, PS_BOW, PS_THROW, PS_HOOKSHOT, PS_HOOKFLY,
	PS_RIPOSTE, PS_FALL, PS_DEAD, PS_OPEN, PS_REST, PS_KNOCK
};
// Ausweichbewegungen (PS_ROLL): Rolle, anvisiert zur Seite rollen, nach vorn springen, Rueckwaertssalto
enum { RK_ROLL, RK_LEFT, RK_RIGHT, RK_HOP, RK_FLIP };

typedef struct {
	V3 p, safe, kv;
	float vy, yaw;
	int st, combo, buffered, onGround, lock, sprint, blocking, hitId, hookObj, riposte;
	float t, hp, sta, staDelay, iframe, hurtT, parryT, walkPh, aimYaw, aimPitch, draw, charge, flash;
	float blockT;
	V3 hookP, hookTgt, tip, base, trail[12][2];
	int rollAtk, lastWillUsed, drawn, rollKind; // rollKind: RK_*
	float regenT, sheatheT;
	int ntrail;
} Player;

typedef struct { V3 eye, target; float yaw, pitch, dist, fov; float shake; } Cam;

#define SAVE_MAGIC 0x554D4234u // "UMB4"
typedef struct {
	unsigned magic;
	unsigned char map, shrineMap, shrineIdx, vit, end, str, level;
	unsigned char flasks, flasksMax, items, arrows, bombs, curItem;
	unsigned char keys[MAP_COUNT], bigKey, seals, bossDead, story, cleared, shards;
	unsigned glut, deaths, playTime;
	unsigned done[MAP_COUNT][8];
	unsigned lit[MAP_COUNT];
	unsigned char dropMap; float dropX, dropY, dropZ; unsigned dropAmt;
	unsigned char visited[MAP_COUNT][LMAX * LMAX / 8];
	unsigned char talk[16];
	unsigned char swords, shields, curSword, curShield; // Ausruestung (Bitmasken: besessen)
	unsigned short skills; unsigned char skillPts, pad;  // Skilltree
} SaveData;

#define MAX_ACT 48
#define MAX_PROJ 48
#define MAX_PART 400
#define MAX_OBJ 160

// Ereignisse fuer die Oberflaeche
enum { UI_NONE, UI_REST, UI_DIALOG, UI_DEAD, UI_ENDING, UI_ITEMGET, UI_SHOP };

typedef struct {
	SaveData sv;
	Player pl;
	Actor act[MAX_ACT];
	int nact;
	Proj pr[MAX_PROJ];
	Part pt[MAX_PART];
	Obj ob[MAX_OBJ];
	int nob;
	Cam cam;
	float time, hitstop, fade, fadeDir, deadT;
	int pendMap, pendWarp, pendMode;   // Kartenwechsel nach Abblende
	int ui;                            // UI_*: Oberflaeche zeigt Menue/Dialog
	int interact, interactKind;        // Objekt/NPC in Reichweite (-1: keins)
	int bossIdx;
	char msg[96]; float msgT;
	char big[48]; float bigT;          // grosse Einblendung (Gebiet, Boss besiegt ...)
	const char* dlg[16]; int dlgSp[16]; int dlgN, dlgI, dlgSpeaker;
	int itemGet;                       // gezeigtes Item bei UI_ITEMGET
	int newArea;
	V3 plHead;
	struct { V3 p, v, trail[10]; float t, chimeT, sayT; int mode, hint; unsigned col; char say[96]; } lumi;
	int cut; float cutT; int cutStage;   // Zwischensequenz (1 = Erwachen)
	int seenEnemy;                       // Bitmaske: Gegnertyp schon kommentiert
} Game;

extern Game g;

// Ausruestung
#define NUM_SWORDS 4
#define NUM_SHIELDS 4
typedef struct { const char* name; const char* desc; int price, seals; float dmg, speed, reach, poise; } SwordDef;
typedef struct { const char* name; const char* desc; int price, seals; float blockCost, parry, moveMul; } ShieldDef;
extern const SwordDef g_swords[NUM_SWORDS];
extern const ShieldDef g_shields[NUM_SHIELDS];
int game_buy_sword(int i);   // 1 gekauft/ausgeruestet, 0 zu wenig Glut, -1 gesperrt
int game_buy_shield(int i);
int game_seal_count(void);

// Skilltree: 3 Zweige (Klinge, Schild, Licht) x 5 Stufen, Stufe n setzt n-1 voraus
enum {
	SK_SHARP, SK_QUICKSPIN, SK_ROLLATK, SK_RIPOSTE, SK_BEAM,
	SK_GUARD, SK_PARRY, SK_DODGE, SK_BREATH, SK_LASTWILL,
	SK_FLASK, SK_ARROWS, SK_BOMBS, SK_GLUT, SK_REGEN, SK_COUNT
};
typedef struct { const char* name; const char* desc; int cost; } SkillDef;
extern const SkillDef g_skills[SK_COUNT];
extern const char* const g_skillBranch[3];
static inline int game_skill(int sk) { return (g.sv.skills >> sk) & 1; }
int game_skill_state(int sk);   // 0 gesperrt, 1 lernbar, 2 gelernt
int game_learn_skill(int sk);   // 1 gelernt, 0 zu wenig Punkte, -1 Voraussetzung fehlt

// Sprecher in Dialogen: NPC-Nummer oder Lumi
#define SPK_LUMI 100
#define HERO_SCALE 0.93f

// Spawnarten
enum { SP_WARP, SP_SHRINE, SP_START, SP_KEEP };

void game_new(void);
void game_continue(void);
void game_enter_map(int map, int idx, int mode);
void game_update(float dt, const Input* in);
void game_rest(void);                 // am Schrein ausruhen
int game_level_cost(void);
void game_level_up(int stat);
void game_warp_to_shrine(int map, int idx);
void game_dialog_next(void);
float game_max_hp(void);
float game_max_sta(void);
int game_has(int item);
const char* game_item_name(int it);
int game_shrine_lit(int map, int idx);
void game_close_ui(void);
void game_lumi_talk(void);           // Lumi um Rat fragen
void lumi_say(const char* m);        // kurzer Kommentar von Lumi (ohne Dialogfenster)

// intern (zwischen game.c, player.c, enemy.c)
void fx_burst(V3 p, int n, unsigned col, float speed, float size, float life, int add, float grav);
void fx_part(V3 p, V3 v, unsigned col, float size, float life, int add, float grav);
Part* fx_new(int type, V3 p, V3 v, unsigned col, float size, float life, int add, float grav);
void fx_spark(V3 p, int n, unsigned col, float speed);   // Funken (gestreckt in Flugrichtung)
void fx_ring(V3 p, float r, unsigned col);               // Druckwelle am Boden
void fx_smoke(V3 p, int n, unsigned col, float size);    // Rauch / Staubwolke
void fx_flash(V3 p, float size, unsigned col);           // kurzer Lichtblitz
void fx_glut(V3 p, int n);                               // Glut fliegt zum Helden
void game_msg(const char* m);
void game_big(const char* m);
int proj_spawn(int type, V3 p, V3 v, float dmg, int owner);
void player_update(float dt, const Input* in);
int player_damage(float dmg, V3 from, int unblockable, float knock); // 0 Treffer, 1 geblockt, 2 pariert, 3 ausgewichen
void enemy_update(Actor* a, float dt);
void enemy_damage(Actor* a, float dmg, float poiseDmg, V3 from, int kind);
Actor* actor_spawn(int type, V3 p);
void cam_update(float dt, const Input* in);
int obj_done(int idx);
void obj_set_done(int idx);
void game_explosion(V3 p, float r, float dmg);
void game_hit_objects(V3 p, float r, int kind); // kind: 0 Schwert, 1 Pfeil, 2 Bombe
int game_hook_target(V3 from, float yaw, V3* out, int* objIdx, int* actIdx);
const char* enemy_name(int type);
float player_damage_out(void);
void game_do_interact(void);
int game_try_push(V3 dir, float dt);
float actor_radius(const Actor* a);
float actor_height(const Actor* a);

// gemeinsame Gegnerzustaende
enum { ES_IDLE, ES_CHASE, ES_WIND, ES_ACTIVE, ES_RECOVER, ES_STAGGER, ES_PARRIED, ES_DYING, ES_S1, ES_S2, ES_S3, ES_S4, ES_S5 };
