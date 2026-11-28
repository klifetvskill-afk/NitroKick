// NeonDash 3D-Welt: Strecke, Stadt, Wagen, Laeufer
#pragma once
#include "run.h"
#include "mesh.h"

#define NUM_CHARS 4
typedef struct {
	const char* name;
	const char* desc;
	int cost;
} CharInfo;
extern const CharInfo g_chars[NUM_CHARS];

typedef struct {
	float y;      // geglaettete Kamerahoehe
	float x;
	float shake;
} Cam;

void world_init(void);
void world_cam_reset(Cam* c, const Run* r);
void world_cam_update(Cam* c, const Run* r, float dt);
void world_draw(const Run* r, const Cam* c);
// Menue: Figur steht auf der Strecke, Kamera kreist
void world_draw_menu(const Run* r, int character, float t);
// Nur Figur (Shop-Vorschau / Icon)
void world_draw_showcase(int character, float t, int pose);
unsigned world_sky_color(const Run* r);
