// Abstraktes 3D-Backend (3DS: citro3d, PC: Software-Rasterizer fuer Tests)
#pragma once
#include "mesh.h"

void gfx_upload(Mesh* m);
void gfx_release(Mesh* m);
// Beginnt das 3D-Zeichnen fuer den oberen Bildschirm
void gfx_begin3d(const M4* view, float fovyDeg, V3 lightDirWorld);
// Nebel: Farbe 0xRRGGBB, linear von start bis end (Meter vor der Kamera)
void gfx_fog(unsigned color, float start, float end);
// tint: 0xRRGGBB, lit: 0 = unbeleuchtet (leuchtend)
void gfx_draw(const Mesh* m, const M4* model, unsigned tint, float alpha, int lit);
void gfx_blend(int on); // 1: transparent, ohne Tiefenschreiben
