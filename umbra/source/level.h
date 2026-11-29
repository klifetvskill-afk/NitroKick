// Level: Zellraster (2 m), Hoehenstufen, Kollision, Strahltests, gebackene Beleuchtung, Chunk-Meshes
#pragma once
#include "mesh.h"
#include "maps.h"

#define CS 2.0f          // Zellgroesse in Metern
#define LVLH 1.5f        // Hoehe einer Ebenenstufe
#define LMAX 80
#define STEP_UP 0.6f
#define CHUNK 8
#define NCH (LMAX / CHUNK)

enum {
	C_FLOOR, C_RAMP, C_WALL, C_TREE, C_PILLAR, C_GRAVE, C_ROCK, C_PIT, C_WATER, C_LAVA,
	C_DOOR, C_BOSSDOOR, C_GATE, C_SEALGATE, C_CRACK, C_BLOCK, C_WARP
};

typedef struct {
	unsigned char type, ch, tex, group;
	signed char lvl;
	unsigned char room;
	float c[4];      // Eckhoehen (x0z0, x1z0, x1z1, x0z1); bei Waenden: Oberkante
} Cell;

typedef struct { V3 p; float r; float cr, cg, cb; } Light;

#define MAX_LIGHTS 160
typedef struct {
	int id, w, h;
	const MapDef* def;
	const Theme* th;
	Cell cells[LMAX * LMAX];
	Light lights[MAX_LIGHTS];
	int nlights;
	Mesh chunk[NCH * NCH], water[NCH * NCH], lava[NCH * NCH], detail[NCH * NCH]; // detail: nur in der Naehe
	int built;
	struct { V3 p, n; } sconce[96]; // Wandfackeln (Flammen zeichnet der Renderer)
	int nsconce;
	V3 shaft[24];                    // Lichtstrahlen
	int nshaft;
} Level;

extern Level g_lv;

void lvl_load(int mapId);          // parsen + Meshes bauen
extern void (*g_lvlProgress)(float); // Fortschritt beim Bauen (fuer den Ladebildschirm)
void lvl_unload(void);
Cell* lvl_cell(int cx, int cz);    // ausserhalb: Wand
static inline int lvl_cx(float x) { return (int)floorf(x / CS); }
static inline V3 lvl_center(int cx, int cz) { return v3((cx + 0.5f) * CS, 0, (cz + 0.5f) * CS); }
int lvl_is_solid(int type);
int lvl_is_floorlike(int type);
float lvl_ground(float x, float z);     // Bodenhoehe (Grube: -100)
float lvl_top_at(int cx, int cz, float x, float z); // Hoehe einer Zelle am Punkt (fest: 1e9)
// Kreis gegen Zellen: schiebt p heraus, footY = Fusshoehe. Rueckgabe: 1 bei Kontakt
int lvl_collide(V3* p, float r, float footY);
// Strahl a->b: 1 wenn blockiert, *t = Anteil bis zum Treffer
int lvl_raycast(V3 a, V3 b, float* t);
// Gebackenes Licht an einem Punkt (fuer Figuren-Tönung)
unsigned lvl_light_at(V3 p);
void lvl_set_type(int cx, int cz, int type); // z.B. Tuer offen -> Boden
