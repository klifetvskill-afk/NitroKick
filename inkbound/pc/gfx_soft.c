/*
 * gfx_soft.c - software implementation of gfx.h for PC tests & screenshots.
 * Text is not rasterised here: text draw calls are written to a sidecar file
 * and rendered with a TrueType font by pc/shots.py.
 */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../source/gfx.h"
#include "../source/util.h"

#define SS 2 /* 2x2 super-sampling, like the 3DS build */
typedef struct { int w, h; float* px; } Surf;
static float s_top[TOP_W * TOP_H * 3 * SS * SS], s_bot[BOT_W * BOT_H * 3 * SS * SS];
static Surf s_s[2] = { { TOP_W * SS, TOP_H * SS, s_top }, { BOT_W * SS, BOT_H * SS, s_bot } };
static Surf* S = &s_s[0];
static float s_shift = 0, s_eye = 0;
typedef struct { float x, y, h; uint32_t c; int align; char s[96]; } TextOp;
static TextOp s_text[2][400]; static int s_textN[2];
static int s_cur = 0;
long g_softVerts;
int g_softNoRaster;

void soft_target(int screen) { s_cur = screen; S = &s_s[screen]; }
void soft_clear(uint32_t c) {
	for (int i = 0; i < S->w * S->h; i++) { S->px[i * 3] = (c & 255) / 255.0f; S->px[i * 3 + 1] = ((c >> 8) & 255) / 255.0f; S->px[i * 3 + 2] = ((c >> 16) & 255) / 255.0f; }
	s_textN[s_cur] = 0;
}
void soft_set_eye(float e) { s_eye = e; }
void gfx_set_depth(float d) { s_shift = d * s_eye; }

static inline void blend(int x, int y, float r, float g, float b, float a) {
	if (x < 0 || y < 0 || x >= S->w || y >= S->h || a <= 0) return;
	float* p = &S->px[(y * S->w + x) * 3];
	p[0] += (r - p[0]) * a; p[1] += (g - p[1]) * a; p[2] += (b - p[2]) * a;
}
#define CR(c) (((c) & 255) / 255.0f)
#define CG(c) ((((c) >> 8) & 255) / 255.0f)
#define CB(c) ((((c) >> 16) & 255) / 255.0f)
#define CA(c) ((((c) >> 24) & 255) / 255.0f)

void gfx_tri3(float x0, float y0, uint32_t c0, float x1, float y1, uint32_t c1, float x2, float y2, uint32_t c2) {
	if (g_softNoRaster) return;
	x0 = (x0 + s_shift) * SS; x1 = (x1 + s_shift) * SS; x2 = (x2 + s_shift) * SS; y0 *= SS; y1 *= SS; y2 *= SS;
	float area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
	if (fabsf(area) < 1e-6f) return;
	int minx = (int)floorf(fminf(x0, fminf(x1, x2))), maxx = (int)ceilf(fmaxf(x0, fmaxf(x1, x2)));
	int miny = (int)floorf(fminf(y0, fminf(y1, y2))), maxy = (int)ceilf(fmaxf(y0, fmaxf(y1, y2)));
	if (minx < 0) minx = 0;
	if (miny < 0) miny = 0;
	if (maxx >= S->w) maxx = S->w - 1;
	if (maxy >= S->h) maxy = S->h - 1;
	for (int y = miny; y <= maxy; y++) for (int x = minx; x <= maxx; x++) {
		float px = x + 0.5f, py = y + 0.5f;
		float w0 = ((x1 - px) * (y2 - py) - (x2 - px) * (y1 - py)) / area;
		float w1 = ((x2 - px) * (y0 - py) - (x0 - px) * (y2 - py)) / area;
		float w2 = 1 - w0 - w1;
		if (w0 < 0 || w1 < 0 || w2 < 0) continue;
		blend(x, y, CR(c0) * w0 + CR(c1) * w1 + CR(c2) * w2, CG(c0) * w0 + CG(c1) * w1 + CG(c2) * w2,
			CB(c0) * w0 + CB(c1) * w1 + CB(c2) * w2, CA(c0) * w0 + CA(c1) * w1 + CA(c2) * w2);
	}
}
void gfx_tri(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t c) { g_softVerts += 3; gfx_tri3(x0, y0, c, x1, y1, c, x2, y2, c); }
void gfx_rect(float x, float y, float w, float h, uint32_t c) { gfx_tri(x, y, x + w, y, x + w, y + h, c); gfx_tri(x, y, x + w, y + h, x, y + h, c); }
void gfx_rect_grad(float x, float y, float w, float h, uint32_t t, uint32_t b) { gfx_tri3(x, y, t, x + w, y, t, x + w, y + h, b); gfx_tri3(x, y, t, x + w, y + h, b, x, y + h, b); }
void gfx_circle(float cx, float cy, float r, uint32_t c) {
	{ int n = (int)(r * 1.3f) + 6; if (n > 22) n = 22; g_softVerts += n * 3; }
	if (g_softNoRaster) return;
	cx = (cx + s_shift) * SS; cy *= SS; r *= SS;
	for (int y = (int)(cy - r - 1); y <= (int)(cy + r + 1); y++) for (int x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) {
		float d = sqrtf((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy));
		float a = clampf(r - d + 0.5f, 0, 1);
		if (a > 0) blend(x, y, CR(c), CG(c), CB(c), CA(c) * a);
	}
}
void gfx_line(float x0, float y0, float x1, float y1, float t, uint32_t c) {
	float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
	if (l < 0.01f) return;
	float nx = -dy / l * t * 0.5f, ny = dx / l * t * 0.5f;
	gfx_tri(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, c);
	gfx_tri(x0 + nx, y0 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, c);
}
void gfx_text(float x, float y, float h, uint32_t c, int align, const char* s) {
	g_softVerts += strlen(s) * 6;
	if (s_textN[s_cur] >= 400) return;
	TextOp* o = &s_text[s_cur][s_textN[s_cur]++];
	o->x = x + s_shift; o->y = y; o->h = h; o->c = c; o->align = align;
	strncpy(o->s, s, sizeof(o->s) - 1); o->s[sizeof(o->s) - 1] = 0;
}
float gfx_text_width(float h, const char* s) { return strlen(s) * h * 0.55f; }

void soft_save(const char* path) {
	FILE* f = fopen(path, "wb");
	if (!f) return;
	int W = S->w / SS, H = S->h / SS;
	fprintf(f, "P6\n%d %d\n255\n", W, H);
	for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) for (int c = 0; c < 3; c++) {
		float acc = 0;
		for (int sy = 0; sy < SS; sy++) for (int sx = 0; sx < SS; sx++) acc += S->px[((y * SS + sy) * S->w + x * SS + sx) * 3 + c];
		int v = (int)(clampf(acc / (SS * SS), 0, 1) * 255 + 0.5f); fputc(v, f);
	}
	fclose(f);
	char tp[512]; snprintf(tp, sizeof(tp), "%s.txt", path);
	f = fopen(tp, "w");
	if (!f) return;
	for (int i = 0; i < s_textN[s_cur]; i++) { TextOp* o = &s_text[s_cur][i]; fprintf(f, "%.1f\t%.1f\t%.1f\t%u\t%d\t%s\n", o->x, o->y, o->h, o->c, o->align, o->s); }
	fclose(f);
}
