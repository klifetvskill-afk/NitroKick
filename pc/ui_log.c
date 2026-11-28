// PC: protokolliert 2D-Zeichenbefehle als Text (wird von pc/render_ui.py gezeichnet)
#include "../source/ui_draw.h"
#include <stdio.h>
#include <string.h>
FILE* g_uilog = NULL;
#define C(c) (unsigned)(c)
void ud_rect(float x, float y, float w, float h, ucol c) { if (g_uilog) fprintf(g_uilog, "R %.2f %.2f %.2f %.2f %u\n", x, y, w, h, C(c)); }
void ud_grad(float x, float y, float w, float h, ucol a, ucol b, ucol cc, ucol d) { if (g_uilog) fprintf(g_uilog, "G %.2f %.2f %.2f %.2f %u %u %u %u\n", x, y, w, h, C(a), C(b), C(cc), C(d)); }
void ud_circle(float x, float y, float r, ucol c) { if (g_uilog) fprintf(g_uilog, "C %.2f %.2f %.2f %u\n", x, y, r, C(c)); }
void ud_tri(float x0, float y0, float x1, float y1, float x2, float y2, ucol c) { if (g_uilog) fprintf(g_uilog, "T %.2f %.2f %.2f %.2f %.2f %.2f %u\n", x0, y0, x1, y1, x2, y2, C(c)); }
void ud_line(float x0, float y0, float x1, float y1, float w, ucol c) { if (g_uilog) fprintf(g_uilog, "L %.2f %.2f %.2f %.2f %.2f %u\n", x0, y0, x1, y1, w, C(c)); }
void ud_text(float x, float y, float size, ucol c, int align, const char* s) { if (g_uilog && s && s[0]) fprintf(g_uilog, "X %.2f %.2f %.3f %u %d %s\n", x, y, size, C(c), align, s); }
float ud_text_w(float size, const char* s) { return s ? strlen(s) * size * 14.0f : 0; }
