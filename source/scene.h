// 3D-Szene: Arena, Autos, Ball, Effekte
#pragma once
#include "game.h"
#include "mesh.h"

typedef struct {
	V3 eye, target;
	float x, y;       // geglaettete Kameraposition
	float dist;       // geglaetteter Abstand (Zoom)
	int ballCam;
} Camera;

extern const unsigned g_paintBlue[NUM_PAINTS];
extern const unsigned g_paintOrange[NUM_PAINTS];
extern const unsigned g_accentColors[NUM_ACCENTS];
extern const unsigned g_trailColors[NUM_TRAILS];
extern const unsigned g_rimColors[NUM_WHEELS];

void scene_init(void);
void scene_set_map(int mapIndex);       // baut Arena-Meshes
int scene_current_map(void);
void scene_camera_reset(Camera* cam, const Game* g);
void scene_camera_update(Camera* cam, const Game* g, float dt);
void scene_draw_game(const Game* g, const Camera* cam);
// Garage: Auto auf Drehteller
void scene_draw_garage(const CarStyle* st, int team, float t);
// Hauptmenue: eigenes Auto im Showroom
void scene_draw_showroom(const CarStyle* st, int team, float t);
// Hintergrund fuer Menues: Kamerafahrt durch die aktuelle Arena (+ Autos)
void scene_draw_menu(const Game* demo, float t);
int scene_project(const Camera* cam, V3 p, float* sx, float* sy);
void scene_draw_icon(const CarStyle* st, int team);
