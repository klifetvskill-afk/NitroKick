// Abstraktes 3D-Backend (3DS: citro3d, PC: Software-Rasterizer fuer Tests)
#pragma once
#include "mesh.h"

enum { GM_OPAQUE, GM_ALPHA, GM_ADD };

void gfx_tex_init(const unsigned* rgba);   // Atlas TEX_SIZE x TEX_SIZE
void gfx_tex_extra(int id, const unsigned* rgba64); // 64x64 kachelnde Textur (1 Lava, 2 Wasser)
void gfx_uv_offset(float u, float v);     // Verschiebung fuer Welt-UV-Meshes (fliessende Lava/Wasser)
void gfx_upload(Mesh* m);
void gfx_release(Mesh* m);
// Beginnt das 3D-Zeichnen fuer den oberen Bildschirm
void gfx_begin3d(const M4* view, float fovyDeg, V3 lightDirWorld);
// Nebel: Farbe 0xRRGGBB, linear von start bis end (Meter vor der Kamera), end <= start: aus
void gfx_fog(unsigned color, float start, float end);
void gfx_mode(int mode);
int gfx_get_mode(void);
void gfx_light(float ambient, float diffuse);  // fuer beleuchtete Modelle
void gfx_light_ex(float ambient, float diffuse, float hemi, float rim);
// tint: 0xRRGGBB, lit: 0 = Vertexfarben unveraendert (gebackenes Licht)
void gfx_draw(const Mesh* m, const M4* model, unsigned tint, float alpha, int lit);
// dynamische Geometrie (Partikel, Schwertspuren), Weltkoordinaten
void gfx_draw_verts(const Vtx* v, int n, unsigned tint, float alpha);
