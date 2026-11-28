// 2D-Zeichenfunktionen fuer Menues und HUD.
// 3DS: citro2d (main.c), PC: Befehlsprotokoll fuer Screenshot-Tests (pc/ui_log.c)
#pragma once
#include <stdint.h>

typedef uint32_t ucol; // Format wie citro2d: 0xAABBGGRR

static inline ucol UC(int r, int g, int b, int a) {
	return (ucol)(r & 255) | ((ucol)(g & 255) << 8) | ((ucol)(b & 255) << 16) | ((ucol)(a & 255) << 24);
}
static inline ucol UHEX(unsigned c, int a) { return UC((c >> 16) & 255, (c >> 8) & 255, c & 255, a); }
static inline ucol UALPHA(ucol c, int a) { return (c & 0x00FFFFFFu) | ((ucol)(a & 255) << 24); }

enum { UA_LEFT = 0, UA_CENTER = 1, UA_RIGHT = 2 };

void ud_rect(float x, float y, float w, float h, ucol c);
void ud_grad(float x, float y, float w, float h, ucol tl, ucol tr, ucol bl, ucol br);
void ud_circle(float x, float y, float r, ucol c);
void ud_tri(float x0, float y0, float x1, float y1, float x2, float y2, ucol c);
void ud_line(float x0, float y0, float x1, float y1, float w, ucol c);
void ud_text(float x, float y, float size, ucol c, int align, const char* s);
float ud_text_w(float size, const char* s);
