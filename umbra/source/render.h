#pragma once
#include "game.h"
void render_world(void);
// Weltpunkt -> Bildschirmkoordinaten des oberen Bildschirms (400x240). 0 = nicht sichtbar
int render_project(V3 p, float* sx, float* sy);
