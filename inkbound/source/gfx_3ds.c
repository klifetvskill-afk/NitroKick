/* gfx_3ds.c - gfx.h implemented with citro2d (hardware accelerated on PICA200) */
#include <3ds.h>
#include <citro2d.h>
#include <string.h>
#include <math.h>
#include "gfx.h"
#include "gfx_3ds.h"

static C2D_TextBuf s_textBuf;
static float s_eye = 0, s_shift = 0;

void gfx3ds_init(void) { s_textBuf = C2D_TextBufNew(4096); }
void gfx3ds_exit(void) { C2D_TextBufDelete(s_textBuf); }
void gfx3ds_frame_begin(void) { C2D_TextBufClear(s_textBuf); }
void gfx3ds_set_eye(float eyeOffset) { s_eye = eyeOffset; s_shift = 0; }
void gfx_set_depth(float d) { s_shift = d * s_eye; }

void gfx_tri(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t c) {
	C2D_DrawTriangle(x0 + s_shift, y0, c, x1 + s_shift, y1, c, x2 + s_shift, y2, c, 0);
}
void gfx_tri3(float x0, float y0, uint32_t c0, float x1, float y1, uint32_t c1, float x2, float y2, uint32_t c2) {
	C2D_DrawTriangle(x0 + s_shift, y0, c0, x1 + s_shift, y1, c1, x2 + s_shift, y2, c2, 0);
}
void gfx_rect(float x, float y, float w, float h, uint32_t c) { C2D_DrawRectSolid(x + s_shift, y, 0, w, h, c); }
void gfx_rect_grad(float x, float y, float w, float h, uint32_t top, uint32_t bottom) {
	C2D_DrawRectangle(x + s_shift, y, 0, w, h, top, top, bottom, bottom);
}
/* Circles as triangle fans: citro2d's native circles switch the fragment mode,
 * and every switch flushes a separate draw call into the GPU command buffer.
 * With thousands of mixed shapes per frame that overflows the buffer. Fans keep
 * everything in one batch. */
static float s_cx[25], s_cy[25];
static int s_tab;
void gfx_circle(float x, float y, float r, uint32_t c) {
	if (r <= 0.2f) return;
	if (!s_tab) { for (int i = 0; i <= 24; i++) { s_cx[i] = cosf(6.2831853f * i / 24); s_cy[i] = sinf(6.2831853f * i / 24); } s_tab = 1; }
	int step = r > 7 ? 1 : (r > 3 ? 2 : 4);   /* 24, 12 or 6 segments */
	x += s_shift;
	float px = x + r, py = y;
	for (int i = step; i <= 24; i += step) {
		float nx = x + s_cx[i] * r, ny = y + s_cy[i] * r;
		C2D_DrawTriangle(x, y, c, px, py, c, nx, ny, c, 0);
		px = nx; py = ny;
	}
}
void gfx_line(float x0, float y0, float x1, float y1, float t, uint32_t c) { C2D_DrawLine(x0 + s_shift, y0, c, x1 + s_shift, y1, c, t, 0); }

void gfx_text(float x, float y, float h, uint32_t c, int align, const char* s) {
	C2D_Text t;
	C2D_TextParse(&t, s_textBuf, s);
	C2D_TextOptimize(&t);
	float sc = h / 26.0f;
	u32 flags = C2D_WithColor | (align == ALIGN_CENTER ? C2D_AlignCenter : (align == ALIGN_RIGHT ? C2D_AlignRight : C2D_AlignLeft));
	C2D_DrawText(&t, flags, x + s_shift, y - h * 0.12f, 0, sc, sc, c);
}

float gfx_text_width(float h, const char* s) {
	C2D_Text t; float w, hh;
	C2D_TextParse(&t, s_textBuf, s);
	C2D_TextGetDimensions(&t, h / 26.0f, h / 26.0f, &w, &hh);
	return w;
}
