/*
 * gfx.h - minimal immediate-mode drawing interface.
 * Implemented by gfx_3ds.c (citro2d, real hardware) and pc/gfx_soft.c
 * (software rasterizer for PC screenshots / tests). The game only talks to
 * this interface, never to citro2d directly.
 */
#ifndef INK_GFX_H
#define INK_GFX_H
#include <stdint.h>

#define TOP_W 400
#define TOP_H 240
#define BOT_W 320
#define BOT_H 240

enum { ALIGN_LEFT = 0, ALIGN_CENTER = 1, ALIGN_RIGHT = 2 };

void gfx_tri(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t c);
void gfx_tri3(float x0, float y0, uint32_t c0, float x1, float y1, uint32_t c1, float x2, float y2, uint32_t c2);
void gfx_rect(float x, float y, float w, float h, uint32_t c);
void gfx_rect_grad(float x, float y, float w, float h, uint32_t top, uint32_t bottom);
void gfx_circle(float x, float y, float r, uint32_t c);              /* cheap filled circle */
void gfx_line(float x0, float y0, float x1, float y1, float thick, uint32_t c);
/* text: height in pixels (approx. cap height of the font), returns nothing */
void gfx_text(float x, float y, float height, uint32_t c, int align, const char* s);
float gfx_text_width(float height, const char* s);

/* Stereoscopic 3D: every following primitive is shifted horizontally by
 * depth * eye_separation. depth 0 = screen plane, positive = farther away. */
void gfx_set_depth(float depth);

#endif
