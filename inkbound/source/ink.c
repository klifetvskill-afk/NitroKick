/* ink.c - hand-drawn style vector renderer (see ink.h) */
#include "ink.h"
#include "gfx.h"

typedef struct { float a, b, c, d, e, f; } Mat;
#define STACK_MAX 24
static Mat s_m = { 1, 0, 0, 1, 0, 0 };
static Mat s_stack[STACK_MAX];
static int s_sp = 0;
static uint32_t s_shape = 0, s_boilFrame = 0;
static float s_boil = 0.7f;
static int s_shading = 1;
void ink_set_shading(int on) { s_shading = on; }

void ink_frame_begin(uint32_t frame) { s_shape = 0; s_boilFrame = frame / 5; s_sp = 0; ink_reset(); s_boil = 0.7f; }
void ink_set_boil(float px) { s_boil = px; }
void ink_reset(void) { s_m.a = 1; s_m.b = 0; s_m.c = 0; s_m.d = 1; s_m.e = 0; s_m.f = 0; }
void ink_push(void) { if (s_sp < STACK_MAX) s_stack[s_sp++] = s_m; }
void ink_pop(void) { if (s_sp > 0) s_m = s_stack[--s_sp]; }
void ink_translate(float x, float y) { s_m.e += s_m.a * x + s_m.c * y; s_m.f += s_m.b * x + s_m.d * y; }
void ink_rotate(float r) {
	float cs = cosf(r), sn = sinf(r);
	Mat m = s_m;
	s_m.a = m.a * cs + m.c * sn; s_m.b = m.b * cs + m.d * sn;
	s_m.c = -m.a * sn + m.c * cs; s_m.d = -m.b * sn + m.d * cs;
}
void ink_scale(float sx, float sy) { s_m.a *= sx; s_m.b *= sx; s_m.c *= sy; s_m.d *= sy; }
void ink_apply(float x, float y, float* ox, float* oy) { *ox = s_m.a * x + s_m.c * y + s_m.e; *oy = s_m.b * x + s_m.d * y + s_m.f; }
static float mat_scale(void) { return sqrtf(fabsf(s_m.a * s_m.d - s_m.b * s_m.c)); }

static inline float jit(uint32_t seed) { return (hashf(seed) - 0.5f) * 2.0f * s_boil; }

#define MAXV 40
static float s_alpha = 1.0f;     /* global opacity (smear copies, ghosts) */
void ink_set_alpha(float a) { s_alpha = clampf(a, 0, 1); }
static inline uint32_t A(uint32_t c) { return s_alpha >= 0.999f ? c : col_alpha(c, ((c >> 24) & 255) / 255.0f * s_alpha); }
static inline uint32_t keep_a(uint32_t c, uint32_t from) { return (c & 0x00FFFFFFu) | (from & 0xFF000000u); }

/* Fills a convex fan. Style rules (1930s rubber hose look):
 *  - ink outline drawn first by expanding the silhouette, thicker on big shapes
 *  - soft painted shading: vertex colours lit from the top-left (airbrush look)
 *  - a white glint on round shapes */
static void fan(const float* sx, const float* sy, int n, uint32_t fill, float outline) {
	float cx = 0, cy = 0, minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
	for (int i = 0; i < n; i++) {
		cx += sx[i]; cy += sy[i];
		minx = fminf(minx, sx[i]); maxx = fmaxf(maxx, sx[i]);
		miny = fminf(miny, sy[i]); maxy = fmaxf(maxy, sy[i]);
	}
	cx /= n; cy /= n;
	float size = (maxx - minx) + (maxy - miny);
	fill = A(fill);
	if (outline > 0) {
		float w = outline * (size > 70 ? 1.35f : (size > 30 ? 1.15f : 1.0f));
		/* true outline: offset every edge outwards (miter joins, clamped) */
		float ox[MAXV], oy[MAXV];
		float area = 0;
		for (int i = 0; i < n; i++) { int j = (i + 1) % n; area += sx[i] * sy[j] - sx[j] * sy[i]; }
		float sgn = area > 0 ? 1.0f : -1.0f;
		for (int i = 0; i < n; i++) {
			int pi = (i + n - 1) % n, ni = (i + 1) % n;
			float e0x = sx[i] - sx[pi], e0y = sy[i] - sy[pi], e1x = sx[ni] - sx[i], e1y = sy[ni] - sy[i];
			float l0 = sqrtf(e0x * e0x + e0y * e0y) + 1e-4f, l1 = sqrtf(e1x * e1x + e1y * e1y) + 1e-4f;
			float n0x = e0y / l0 * sgn, n0y = -e0x / l0 * sgn, n1x = e1y / l1 * sgn, n1y = -e1x / l1 * sgn;
			float mx = n0x + n1x, my = n0y + n1y, ml = sqrtf(mx * mx + my * my);
			if (ml < 1e-3f) { mx = n1x; my = n1y; ml = 1; }
			mx /= ml; my /= ml;
			float cosh = mx * n1x + my * n1y;
			float len = w / (cosh > 0.35f ? cosh : 0.35f);
			ox[i] = sx[i] + mx * len; oy[i] = sy[i] + my * len;
		}
		uint32_t oc = col_alpha(C_INK, ((fill >> 24) & 255) / 255.0f);
		for (int i = 1; i < n - 1; i++) gfx_tri(ox[0], oy[0], ox[i], oy[i], ox[i + 1], oy[i + 1], oc);
	}
	if (!s_shading || outline <= 0 || size < 8) {
		for (int i = 1; i < n - 1; i++) gfx_tri(sx[0], sy[0], sx[i], sy[i], sx[i + 1], sy[i + 1], fill);
		return;
	}
	uint32_t hi = keep_a(col_mix(fill, C_CREAM, 0.42f), fill);
	uint32_t sh = keep_a(col_mix(fill, HEXC(0x3a2016), 0.42f), fill);
	uint32_t vc[MAXV];
	for (int i = 0; i < n; i++) {
		float dx = (sx[i] - cx) / (maxx - minx + 0.01f), dy = (sy[i] - cy) / (maxy - miny + 0.01f);
		float l = sqrtf(dx * dx + dy * dy) + 0.0001f;
		float d = (dx * -0.55f + dy * -0.83f) / l;   /* light from the top-left */
		vc[i] = d > 0 ? col_mix(fill, hi, d * 0.55f) : col_mix(fill, sh, -d * 0.8f);
	}
	uint32_t cc = col_mix(fill, hi, 0.12f);
	for (int i = 0; i < n; i++) { int j = (i + 1) % n; gfx_tri3(cx, cy, cc, sx[i], sy[i], vc[i], sx[j], sy[j], vc[j]); }
	/* glint on round shapes */
	if (n >= 8 && size > 22 && ((fill >> 24) & 255) > 200) {
		float gx = cx - (maxx - minx) * 0.24f, gy = cy - (maxy - miny) * 0.26f;
		float gw = (maxx - minx) * 0.11f, gh = (maxy - miny) * 0.07f;
		gfx_circle(gx, gy, (gw + gh) * 0.5f, col_alpha(C_WHITE, 0.55f * s_alpha));
		gfx_circle(gx + gw * 1.4f, gy + gh * 0.6f, (gw + gh) * 0.18f, col_alpha(C_WHITE, 0.45f * s_alpha));
	}
}

void ink_ellipse(float x, float y, float rx, float ry, uint32_t fill, float outline) {
	float sc = mat_scale();
	float rr = (rx > ry ? rx : ry) * sc;
	int n = (int)(rr * 0.55f) + 8; if (n > 28) n = 28;
	uint32_t seed = (s_shape++) * 131u + s_boilFrame * 7919u;
	float sx[MAXV], sy[MAXV];
	for (int i = 0; i < n; i++) {
		float a = TAU_F * i / n;
		float px = x + cosf(a) * rx, py = y + sinf(a) * ry;
		ink_apply(px, py, &sx[i], &sy[i]);
		sx[i] += jit(seed + i * 7); sy[i] += jit(seed + i * 7 + 3);
	}
	fan(sx, sy, n, fill, outline);
}
void ink_circle(float x, float y, float r, uint32_t fill, float outline) { ink_ellipse(x, y, r, r, fill, outline); }

void ink_poly(const float* xy, int n, uint32_t fill, float outline) {
	if (n > MAXV) n = MAXV;
	uint32_t seed = (s_shape++) * 131u + s_boilFrame * 7919u;
	float sx[MAXV], sy[MAXV];
	for (int i = 0; i < n; i++) {
		ink_apply(xy[i * 2], xy[i * 2 + 1], &sx[i], &sy[i]);
		sx[i] += jit(seed + i * 7); sy[i] += jit(seed + i * 7 + 3);
	}
	fan(sx, sy, n, fill, outline);
}
void ink_rect(float x, float y, float w, float h, uint32_t fill, float outline) {
	float p[8] = { x, y, x + w, y, x + w, y + h, x, y + h };
	ink_poly(p, 4, fill, outline);
}
void ink_tri(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t fill, float outline) {
	float p[6] = { x0, y0, x1, y1, x2, y2 };
	ink_poly(p, 3, fill, outline);
}

/* screen space capsule segment helper */
static void seg(float ax, float ay, float bx, float by, float wa, float wb, uint32_t c) {
	float dx = bx - ax, dy = by - ay, l = sqrtf(dx * dx + dy * dy);
	if (l < 0.01f) { gfx_circle(ax, ay, wa, c); return; }
	float nx = -dy / l, ny = dx / l;
	gfx_tri(ax + nx * wa, ay + ny * wa, bx + nx * wb, by + ny * wb, bx - nx * wb, by - ny * wb, c);
	gfx_tri(ax + nx * wa, ay + ny * wa, bx - nx * wb, by - ny * wb, ax - nx * wa, ay - ny * wa, c);
	gfx_circle(ax, ay, wa, c);
	gfx_circle(bx, by, wb, c);
}

void ink_limb(float x0, float y0, float x1, float y1, float w0, float w1, uint32_t fill, float outline) {
	float sc = mat_scale();
	float ax, ay, bx, by;
	uint32_t seed = (s_shape++) * 131u + s_boilFrame * 7919u;
	ink_apply(x0, y0, &ax, &ay); ink_apply(x1, y1, &bx, &by);
	ax += jit(seed); ay += jit(seed + 1); bx += jit(seed + 2); by += jit(seed + 3);
	float wa = w0 * 0.5f * sc, wb = w1 * 0.5f * sc;
	fill = A(fill);
	if (outline > 0) seg(ax, ay, bx, by, wa + outline, wb + outline, col_alpha(C_INK, ((fill >> 24) & 255) / 255.0f));
	seg(ax, ay, bx, by, wa, wb, fill);
	if (s_shading && outline > 0 && (wa + wb) > 3) { float dx = bx - ax, dy = by - ay, l = sqrtf(dx * dx + dy * dy) + 0.01f, nx = -dy / l, ny = dx / l; if (nx + ny > 0) { nx = -nx; ny = -ny; }
		gfx_line(ax + nx * wa * 0.45f, ay + ny * wa * 0.45f, bx + nx * wb * 0.45f, by + ny * wb * 0.45f, (wa + wb) * 0.25f, col_alpha(C_WHITE, 0.22f * s_alpha)); }
}

void ink_hose(float x0, float y0, float cx, float cy, float x1, float y1, float w, uint32_t fill, float outline) {
	enum { N = 7 };
	float px[N + 1], py[N + 1];
	float sc = mat_scale();
	uint32_t seed = (s_shape++) * 131u + s_boilFrame * 7919u;
	for (int i = 0; i <= N; i++) {
		float t = (float)i / N, u = 1 - t;
		float lx = u * u * x0 + 2 * u * t * cx + t * t * x1;
		float ly = u * u * y0 + 2 * u * t * cy + t * t * y1;
		ink_apply(lx, ly, &px[i], &py[i]);
		px[i] += jit(seed + i * 5) * 0.6f; py[i] += jit(seed + i * 5 + 2) * 0.6f;
	}
	float hw = w * 0.5f * sc;
	fill = A(fill);
	if (outline > 0) {
		uint32_t oc = col_alpha(C_INK, ((fill >> 24) & 255) / 255.0f);
		for (int i = 0; i < N; i++) seg(px[i], py[i], px[i + 1], py[i + 1], hw + outline, hw + outline, oc);
	}
	for (int i = 0; i < N; i++) seg(px[i], py[i], px[i + 1], py[i + 1], hw, hw, fill);
}

void ink_line(float x0, float y0, float x1, float y1, float thick, uint32_t c) {
	float ax, ay, bx, by;
	uint32_t seed = (s_shape++) * 131u + s_boilFrame * 7919u;
	ink_apply(x0, y0, &ax, &ay); ink_apply(x1, y1, &bx, &by);
	gfx_line(ax + jit(seed), ay + jit(seed + 1), bx + jit(seed + 2), by + jit(seed + 3), thick * mat_scale(), A(c));
}

/* Pie-cut eye: white oval with lid line, black pupil with a wedge cut out and
 * a tiny highlight. lid 0 = open, 1 = closed */
void ink_eye(float x, float y, float rx, float ry, float lookX, float lookY, float lid) {
	if (lid >= 0.95f) { ink_stroke(x - rx * 1.1f, y + ry * 0.1f, x, y + ry * 0.45f, x + rx * 1.1f, y + ry * 0.1f, 1.8f); return; }
	float ryl = ry * (1 - lid);
	float cy = y + ry * lid * 0.5f;
	ink_ellipse(x, cy, rx, ryl, C_WHITE, 1.2f);
	float px = x + lookX * rx * 0.38f, py = cy + lookY * ryl * 0.32f;
	float pr = rx * 0.56f, prY = ryl * 0.64f;
	ink_ellipse(px, py, pr, prY, C_INK, 0);
	ink_tri(px, py, px + pr * 0.95f, py - prY * 0.65f, px + pr * 0.3f, py - prY * 1.05f, C_WHITE, 0);
	ink_dot(px - pr * 0.35f, py + prY * 0.35f, pr * 0.16f, col_alpha(C_WHITE, 0.8f));
	if (lid > 0.05f) ink_stroke(x - rx * 1.05f, cy - ryl * 0.9f, x, cy - ryl * 1.15f, x + rx * 1.05f, cy - ryl * 0.9f, 1.4f);
}

/* Cartoon glove: puffy palm, four sausage fingers, rolled cuff with stitching */
void ink_glove(float x, float y, float r, float ang) {
	ink_push(); ink_translate(x, y); ink_rotate(ang);
	/* cuff */
	ink_ellipse(-r * 0.95f, 0, r * 0.42f, r * 0.75f, C_WHITE, 1.1f);
	ink_stroke(-r * 0.95f, -r * 0.55f, -r * 0.8f, 0, -r * 0.95f, r * 0.55f, 0.6f);
	/* fingers fanned forward */
	for (int k = 0; k < 3; k++) {
		float fy = (k - 1) * r * 0.42f;
		ink_ellipse(r * 0.55f, fy, r * 0.55f, r * 0.24f, C_WHITE, 1.0f);
	}
	ink_ellipse(0, 0, r * 0.82f, r * 0.72f, C_WHITE, 1.2f);
	ink_ellipse(r * 0.05f, -r * 0.72f, r * 0.42f, r * 0.22f, C_WHITE, 1.0f); /* thumb */
	/* three stitch lines on the back */
	for (int k = -1; k <= 1; k++) ink_line(-r * 0.25f, k * r * 0.25f, r * 0.2f, k * r * 0.3f, 0.6f, col_alpha(C_INK, 0.7f));
	ink_pop();
}

/* tapered brush stroke along a quadratic curve: thin - thick - thin */
void ink_stroke(float x0, float y0, float cx, float cy, float x1, float y1, float w) {
	enum { N = 8 };
	float px[N + 1], py[N + 1];
	float sc = mat_scale();
	for (int i = 0; i <= N; i++) {
		float t = (float)i / N, u = 1 - t;
		ink_apply(u * u * x0 + 2 * u * t * cx + t * t * x1, u * u * y0 + 2 * u * t * cy + t * t * y1, &px[i], &py[i]);
	}
	uint32_t c = A(C_INK);
	for (int i = 0; i < N; i++) {
		float t0 = (float)i / N, t1 = (float)(i + 1) / N;
		float w0 = w * sc * (0.25f + 0.75f * sinf(t0 * PI_F)), w1 = w * sc * (0.25f + 0.75f * sinf(t1 * PI_F));
		float dx = px[i + 1] - px[i], dy = py[i + 1] - py[i], l = sqrtf(dx * dx + dy * dy) + 1e-4f;
		float nx = -dy / l, ny = dx / l;
		gfx_tri(px[i] + nx * w0 * 0.5f, py[i] + ny * w0 * 0.5f, px[i + 1] + nx * w1 * 0.5f, py[i + 1] + ny * w1 * 0.5f, px[i + 1] - nx * w1 * 0.5f, py[i + 1] - ny * w1 * 0.5f, c);
		gfx_tri(px[i] + nx * w0 * 0.5f, py[i] + ny * w0 * 0.5f, px[i + 1] - nx * w1 * 0.5f, py[i + 1] - ny * w1 * 0.5f, px[i] - nx * w0 * 0.5f, py[i] - ny * w0 * 0.5f, c);
	}
}

/* a row of square cartoon teeth inside a mouth from (x0,y) to (x1,y) */
void ink_teeth(float x0, float x1, float y, float h, int n) {
	float w = (x1 - x0) / n;
	for (int k = 0; k < n; k++) ink_rect(x0 + k * w + 0.3f, y, w - 0.6f, h, C_CREAM, 0.6f);
}

void ink_shine(float x, float y, float r) {
	ink_ellipse(x, y, r, r * 0.6f, col_alpha(C_WHITE, 0.7f), 0);
}

void ink_star(float x, float y, float r, float rot, uint32_t fill, float outline) {
	/* drawn as 5 triangles + centre so it stays a fan of convex pieces */
	ink_push(); ink_translate(x, y); ink_rotate(rot);
	for (int i = 0; i < 5; i++) {
		float a = TAU_F * i / 5 - PI_F / 2, a1 = a - 0.62f, a2 = a + 0.62f;
		ink_tri(cosf(a) * r, sinf(a) * r, cosf(a1) * r * 0.42f, sinf(a1) * r * 0.42f, cosf(a2) * r * 0.42f, sinf(a2) * r * 0.42f, fill, outline);
	}
	ink_circle(0, 0, r * 0.45f, fill, 0);
	ink_pop();
}

void ink_gear(float x, float y, float r, int teeth, float rot, uint32_t fill) {
	ink_push(); ink_translate(x, y); ink_rotate(rot);
	for (int i = 0; i < teeth; i++) {
		float a = TAU_F * i / teeth;
		ink_push(); ink_rotate(a);
		ink_rect(r * 0.8f, -r * 0.16f, r * 0.38f, r * 0.32f, fill, 1.2f);
		ink_pop();
	}
	ink_circle(0, 0, r, fill, 1.5f);
	ink_circle(0, 0, r * 0.35f, col_mix(fill, C_INK, 0.5f), 1.0f);
	ink_pop();
}

void ink_shadow(float x, float y, float w) {
	ink_ellipse(x, y, w, w * 0.18f, col_alpha(C_INK, 0.28f), 0);
}

void ink_dot(float x, float y, float r, uint32_t c) {
	float sx, sy; ink_apply(x, y, &sx, &sy);
	gfx_circle(sx, sy, r * mat_scale(), A(c));
}
void ink_ring(float x, float y, float r, float thick, uint32_t c) {
	float sx, sy, sc = mat_scale(); ink_apply(x, y, &sx, &sy);
	r *= sc;
	int n = (int)(r * 0.5f) + 10; if (n > 32) n = 32;
	float px = sx + r, py = sy;
	for (int i = 1; i <= n; i++) {
		float a = TAU_F * i / n, nx = sx + cosf(a) * r, ny = sy + sinf(a) * r;
		gfx_line(px, py, nx, ny, thick * sc, c);
		px = nx; py = ny;
	}
}

void ink_vignette(int w, int h, float s) {
	uint32_t d = col_alpha(C_INK, s), t = col_alpha(C_INK, 0);
	float bw = w * 0.16f, bh = h * 0.2f;
	gfx_rect_grad(0, 0, (float)w, bh, d, t);
	gfx_rect_grad(0, h - bh, (float)w, bh, t, d);
	gfx_tri3(0, 0, d, bw, 0, t, bw, (float)h, t);
	gfx_tri3(0, 0, d, bw, (float)h, t, 0, (float)h, d);
	gfx_tri3((float)w, 0, d, (float)w, (float)h, d, w - bw, (float)h, t);
	gfx_tri3((float)w, 0, d, w - bw, (float)h, t, w - bw, 0, t);
}

void ink_film_overlay(int w, int h, float grain, uint32_t frame) {
	if (grain <= 0) return;
	uint32_t f = frame / 2; /* grain changes at 30 Hz, like real film */
	int n = (int)(70 * grain);
	for (int i = 0; i < n; i++) {
		uint32_t hsh = hash32(f * 977u + i * 131u);
		float x = (hsh & 0xFFFF) % w, y = ((hsh >> 16) & 0xFFFF) % h;
		float sz = 1 + ((hsh >> 9) & 1);
		gfx_rect(x, y, sz, sz, (hsh & 0x100) ? col_alpha(C_INK, 0.35f) : col_alpha(C_CREAM, 0.30f));
	}
	/* occasional scratch */
	uint32_t s = hash32(f * 31u + 7);
	if ((s & 15) < 3) {
		float x = (s >> 8) % w;
		gfx_line(x, 0, x + ((s >> 4) & 7) - 3.5f, (float)h, 0.8f, col_alpha(C_CREAM, 0.25f));
	}
	if ((s & 63) == 5) { /* dust blob */
		float x = (s >> 10) % w, y = (s >> 20) % h;
		gfx_circle(x, y, 1.5f + ((s >> 3) & 3), col_alpha(C_INK, 0.4f));
	}
	/* warm, slightly faded colour grade of old film stock */
	gfx_rect(0, 0, (float)w, (float)h, col_alpha(HEXC(0xd89a4a), 0.05f * grain));
	/* projector flicker */
	float fl = hashf(f * 13u + 1);
	gfx_rect(0, 0, (float)w, (float)h, col_alpha(C_PAPER, fl * 0.06f * grain));
	ink_vignette(w, h, 0.45f * grain);
}

void ink_title_card(float x, float y, float w, float h) {
	ink_rect(x, y, w, h, C_CREAM, 2.5f);
	ink_rect(x + 4, y + 4, w - 8, h - 8, col_alpha(C_PAPER, 0), 0);
	gfx_line(x + 5, y + 5, x + w - 5, y + 5, 1, C_INK);
	gfx_line(x + 5, y + h - 5, x + w - 5, y + h - 5, 1, C_INK);
	gfx_line(x + 5, y + 5, x + 5, y + h - 5, 1, C_INK);
	gfx_line(x + w - 5, y + 5, x + w - 5, y + h - 5, 1, C_INK);
}

void ink_text(float x, float y, float size, uint32_t c, int align, const char* s) {
	gfx_text(x + 1.2f, y + 1.2f, size, col_alpha(C_INK, ((c >> 24) & 255) / 255.0f * 0.8f), align, s);
	gfx_text(x, y, size, c, align, s);
}

/* old-cartoon iris: everything outside the circle is black */
void ink_iris(float cx, float cy, float r, int w, int h) {
	if (r > w + h) return;
	int n = 40;
	float R = (float)(w + h) * 1.5f;
	for (int i = 0; i < n; i++) {
		float a0 = TAU_F * i / n, a1 = TAU_F * (i + 1) / n;
		float x0 = cx + cosf(a0) * r, y0 = cy + sinf(a0) * r, x1 = cx + cosf(a1) * r, y1 = cy + sinf(a1) * r;
		float X0 = cx + cosf(a0) * R, Y0 = cy + sinf(a0) * R, X1 = cx + cosf(a1) * R, Y1 = cy + sinf(a1) * R;
		gfx_tri(x0, y0, X0, Y0, X1, Y1, C_INK);
		gfx_tri(x0, y0, X1, Y1, x1, y1, C_INK);
	}
}

float ink_anim_time(float t) { return floorf(t * 0.4f) * 2.5f; }

/* watercolour texture: soft overlapping blotches + darker pooled edges */
void ink_watercolor(uint32_t seed, int w, int h, uint32_t tint) {
	for (int i = 0; i < 18; i++) {
		uint32_t hh = hash32(seed * 7919u + i * 104729u);
		float x = (hh & 0xFFFF) % (w + 60) - 30, y = ((hh >> 16) & 0xFFFF) % (h + 40) - 20;
		float r = 18 + (hh >> 8) % 46;
		int dark = (hh >> 3) & 1;
		uint32_t c = dark ? col_mix(tint, C_INK, 0.35f) : col_mix(tint, C_CREAM, 0.5f);
		gfx_circle(x, y, r, col_alpha(c, 0.07f));
		gfx_circle(x + r * 0.3f, y - r * 0.2f, r * 0.6f, col_alpha(c, 0.06f));
	}
}
/* atmospheric depth: far layers fade into the sky colour */
void ink_haze(uint32_t sky, float a, int w, int h) { gfx_rect_grad(0, 0, (float)w, (float)h, col_alpha(sky, a * 0.6f), col_alpha(sky, a)); }
