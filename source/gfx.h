// Abstraktes 3D-Backend (3DS: citro3d, PC: Software-Rasterizer fuer Tests)
#pragma once
#include "mesh.h"

void gfx_upload(Mesh* m);
void gfx_release(Mesh* m);
// Beginnt das 3D-Zeichnen fuer den oberen Bildschirm
void gfx_begin3d(const M4* view, float fovyDeg, V3 lightDirWorld);
// Licht und Nebel der Szene (Farben 0xRRGGBB); fogMax = 0 schaltet Nebel ab
void gfx_set_env(unsigned skyAmb, unsigned gndAmb, unsigned fogColor, float fogStart, float fogDensity, float fogMax);
enum { GFX_UNLIT = 0, GFX_LIT = 1, GFX_NOFOG = 2 };
// tint: 0xRRGGBB, lit: GFX_UNLIT (leuchtend), GFX_LIT, GFX_NOFOG (leuchtend, ohne Nebel)
void gfx_draw(const Mesh* m, const M4* model, unsigned tint, float alpha, int lit);
void gfx_blend(int on); // 1: transparent, ohne Tiefenschreiben
