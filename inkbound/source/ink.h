/*
 * ink.h - Animation / art renderer with a hand-drawn 1930s cartoon look.
 *
 * Every character in INKBOUND is drawn procedurally from vector shapes
 * (no bitmap sprites -> tiny memory footprint, no loading times).
 * The "hand-drawn" feel comes from:
 *   - thick dark ink outlines under every shape,
 *   - "line boil": vertices jitter slightly and re-randomise every few frames
 *     (exactly like traditionally inked cel animation),
 *   - rubber-hose limbs (bezier curves) and pie-cut eyes,
 *   - film grain, scratches, flicker and vignette overlay.
 * A small 2D transform stack allows characters to be built in local space and
 * squashed / stretched / rotated as a whole.
 */
#ifndef INK_INK_H
#define INK_INK_H
#include <stdint.h>
#include "util.h"

/* Vintage palette */
#define C_INK      HEXC(0x1d1611)
#define C_PAPER    HEXC(0xf2e4c6)
#define C_CREAM    HEXC(0xfbf1dc)
#define C_SEPIA    HEXC(0xb89a6a)
#define C_RED      HEXC(0xbd3b2a)
#define C_MUSTARD  HEXC(0xdca543)
#define C_TEAL     HEXC(0x4b8582)
#define C_OLIVE    HEXC(0x7d8a3a)
#define C_BLUE     HEXC(0x3b5d8f)
#define C_NAVY     HEXC(0x23324f)
#define C_PINK     HEXC(0xff5c9d)   /* parryable objects are ALWAYS this pink */
#define C_WHITE    HEXC(0xfffdf6)
#define C_PURPLE   HEXC(0x6b4a7a)
#define C_BROWN    HEXC(0x7a4b2c)
#define C_GREEN    HEXC(0x5e8b3c)
#define C_ORANGE   HEXC(0xe0772f)
#define C_GREY     HEXC(0x8a8478)

void ink_frame_begin(uint32_t frame);
void ink_set_boil(float px);     /* jitter strength in pixels (default 0.7) */
void ink_set_shading(int on);   /* automatic painted shading of outlined shapes */
void ink_set_alpha(float a);     /* global opacity for smear copies / ghosts */
float ink_anim_time(float t);    /* quantise animation time to 24 drawings per second */
void ink_iris(float cx, float cy, float r, int w, int h);

/* transform stack */
void ink_push(void);
void ink_pop(void);
void ink_reset(void);
void ink_translate(float x, float y);
void ink_rotate(float a);
void ink_scale(float sx, float sy);
void ink_apply(float x, float y, float* ox, float* oy);

/* shapes in local coordinates; outline = ink line width (0 for none) */
void ink_ellipse(float x, float y, float rx, float ry, uint32_t fill, float outline);
void ink_circle(float x, float y, float r, uint32_t fill, float outline);
void ink_poly(const float* xy, int n, uint32_t fill, float outline);
void ink_rect(float x, float y, float w, float h, uint32_t fill, float outline);
void ink_tri(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t fill, float outline);
void ink_limb(float x0, float y0, float x1, float y1, float w0, float w1, uint32_t fill, float outline);
void ink_hose(float x0, float y0, float cx, float cy, float x1, float y1, float w, uint32_t fill, float outline);
void ink_line(float x0, float y0, float x1, float y1, float thick, uint32_t c);
void ink_eye(float x, float y, float rx, float ry, float lookX, float lookY, float lid);
void ink_glove(float x, float y, float r, float ang);
void ink_stroke(float x0, float y0, float cx, float cy, float x1, float y1, float w);
void ink_teeth(float x0, float x1, float y, float h, int n);
/* spline toolkit: smooth organic shapes from control points (x,y pairs) */
void ink_blob(const float* pts, int n, uint32_t fill, float line);              /* closed, may be concave */
void ink_curve(const float* pts, int n, float w, float startW, float endW);      /* tapered ink stroke */
void ink_tube(const float* pts, int n, float w, uint32_t fill, float line);      /* rubber-hose limb */
void ink_shine(float x, float y, float r);
void ink_star(float x, float y, float r, float rot, uint32_t fill, float outline);
void ink_gear(float x, float y, float r, int teeth, float rot, uint32_t fill);
void ink_shadow(float x, float y, float w);
void ink_dot(float x, float y, float r, uint32_t c);         /* cheap transformed circle, no outline */
void ink_ring(float x, float y, float r, float thick, uint32_t c);

/* screen-space effects */
void ink_film_overlay(int w, int h, float grain, uint32_t frame);
void ink_vignette(int w, int h, float strength);
void ink_watercolor(uint32_t seed, int w, int h, uint32_t tint);
void ink_haze(uint32_t sky, float a, int w, int h);
void ink_title_card(float x, float y, float w, float h);
void ink_text(float x, float y, float size, uint32_t c, int align, const char* s); /* with ink shadow */

#endif
