/* particles.c - Particle System implementation (fixed pool, no allocations) */
#include "particles.h"
#include "game.h"

#define MAX_PART 320
typedef struct {
	float x, y, vx, vy, size, rot, vrot;
	int life, maxLife;
	uint32_t color;
	uint8_t type, active, fg;
	char txt[12];
} Particle;

static Particle s_p[MAX_PART];
static int s_next;

void part_clear(void) { memset(s_p, 0, sizeof(s_p)); s_next = 0; }

static Particle* alloc_p(void) {
	for (int k = 0; k < MAX_PART; k++) {
		int i = (s_next + k) % MAX_PART;
		if (!s_p[i].active) { s_next = (i + 1) % MAX_PART; return &s_p[i]; }
	}
	/* pool full: recycle the oldest slot */
	Particle* p = &s_p[s_next]; s_next = (s_next + 1) % MAX_PART; return p;
}

void part_spawn(ParticleType t, float x, float y, float vx, float vy, int life, float size, uint32_t color) {
	Particle* p = alloc_p();
	memset(p, 0, sizeof(*p));
	p->active = 1; p->type = (uint8_t)t; p->x = x; p->y = y; p->vx = vx; p->vy = vy;
	p->life = p->maxLife = life > 0 ? life : 1; p->size = size; p->color = color;
	p->rot = frand() * TAU_F; p->vrot = frange(-0.3f, 0.3f);
	p->fg = (t == PT_TEXT || t == PT_FLASH || t == PT_STAR || t == PT_SPARK);
}

void part_burst(ParticleType t, float x, float y, int count, float speed, float size, uint32_t color) {
	for (int i = 0; i < count; i++) {
		float a = frand() * TAU_F, s = speed * frange(0.35f, 1.0f);
		int life = 18 + irand(18);
		if (t == PT_SMOKE) life += 15;
		part_spawn(t, x, y, cosf(a) * s, sinf(a) * s - (t == PT_INK || t == PT_DEBRIS ? speed * 0.5f : 0), life, size * frange(0.7f, 1.3f), color);
	}
}

void part_text(float x, float y, const char* txt, uint32_t color) {
	part_spawn(PT_TEXT, x, y, 0, -0.6f, 50, 14, color);
	Particle* p = &s_p[(s_next + MAX_PART - 1) % MAX_PART];
	strncpy(p->txt, txt, sizeof(p->txt) - 1);
}

void part_update(void) {
	for (int i = 0; i < MAX_PART; i++) {
		Particle* p = &s_p[i];
		if (!p->active) continue;
		p->x += p->vx; p->y += p->vy; p->rot += p->vrot;
		switch (p->type) {
		case PT_INK: case PT_DEBRIS: case PT_CONFETTI: p->vy += (p->type == PT_CONFETTI ? 0.05f : 0.25f); p->vx *= 0.99f; break;
		case PT_SMOKE: p->vx *= 0.92f; p->vy = p->vy * 0.92f - 0.03f; p->size += 0.12f; break;
		case PT_DUST: p->vx *= 0.9f; p->vy *= 0.9f; p->size += 0.05f; break;
		case PT_BUBBLE: p->vy -= 0.02f; p->vx += sinf(p->life * 0.2f) * 0.03f; break;
		case PT_LEAF: p->vy = 0.5f; p->vx = sinf(p->life * 0.07f) * 0.8f; break;
		case PT_SPARK: case PT_STAR: p->vx *= 0.9f; p->vy *= 0.9f; break;
		default: break;
		}
		if (--p->life <= 0) p->active = 0;
	}
}

void part_draw(int fg) {
	for (int i = 0; i < MAX_PART; i++) {
		Particle* p = &s_p[i];
		if (!p->active || p->fg != fg) continue;
		float k = (float)p->life / p->maxLife; /* 1 -> 0 */
		switch (p->type) {
		case PT_DUST: {
			/* little outlined dust puff that grows and pops */
			float r = p->size * (0.6f + (1 - k) * 0.6f);
			if (k < 0.25f) r *= k / 0.25f;
			ink_circle(p->x, p->y, r, p->color, 0.9f);
		} break;
		case PT_SMOKE: {
			/* cartoon cloud: three overlapping outlined puffs, shrinking away at the end */
			float r = p->size * (k > 0.3f ? 1.0f : k / 0.3f);
			if (r < 0.6f) break;
			float rot = p->rot;
			ink_push(); ink_translate(p->x, p->y); ink_rotate(rot);
			ink_circle(-r * 0.55f, r * 0.15f, r * 0.75f, p->color, 1.1f);
			ink_circle(r * 0.55f, r * 0.2f, r * 0.7f, p->color, 1.1f);
			ink_circle(0, -r * 0.25f, r * 0.9f, p->color, 1.1f);
			ink_pop();
		} break;
		case PT_INK: {
			/* ink droplet stretched along its velocity with a highlight */
			float r = p->size * (0.4f + 0.6f * k);
			float sp = sqrtf(p->vx * p->vx + p->vy * p->vy);
			ink_push(); ink_translate(p->x, p->y); ink_rotate(atan2f(p->vy, p->vx));
			ink_ellipse(0, 0, r + sp * 0.5f, r, p->color, 0);
			ink_dot(r * 0.2f, -r * 0.35f, r * 0.3f, col_alpha(C_WHITE, 0.6f));
			ink_pop();
		} break;
		case PT_SPARK: ink_line(p->x, p->y, p->x - p->vx * 2.5f, p->y - p->vy * 2.5f, p->size * k + 0.5f, p->color); break;
		case PT_STAR: ink_star(p->x, p->y, p->size * (0.3f + k), p->rot, p->color, 1.0f); break;
		case PT_RING: ink_ring(p->x, p->y, p->size * (1.5f - k), 2.0f * k + 0.4f, col_alpha(p->color, k)); break;
		case PT_DEBRIS: ink_push(); ink_translate(p->x, p->y); ink_rotate(p->rot);
			ink_rect(-p->size * 0.5f, -p->size * 0.3f, p->size, p->size * 0.6f, p->color, 1.0f); ink_pop(); break;
		case PT_CONFETTI: ink_push(); ink_translate(p->x, p->y); ink_rotate(p->rot);
			ink_rect(-p->size * 0.5f, -p->size * 0.25f, p->size, p->size * 0.5f, p->color, 0); ink_pop(); break;
		case PT_BUBBLE: ink_dot(p->x, p->y, p->size + 0.8f, col_alpha(C_INK, 0.6f * k)); ink_dot(p->x, p->y, p->size, col_alpha(HEXC(0xcfe8f0), 0.8f * k));
			ink_dot(p->x - p->size * 0.35f, p->y - p->size * 0.35f, p->size * 0.3f, col_alpha(C_WHITE, k)); break;
		case PT_SPEEDLINE: ink_line(p->x, p->y, p->x - p->vx * 5, p->y, 1.2f, col_alpha(p->color, k)); break;
		case PT_LEAF: ink_push(); ink_translate(p->x, p->y); ink_rotate(p->rot);
			ink_ellipse(0, 0, p->size, p->size * 0.45f, col_alpha(p->color, k), 0.8f); ink_pop(); break;
		case PT_FLASH: {
			/* spiky impact star (pow!) */
			float r = p->size * (1.7f - k);
			ink_set_shading(0);
			ink_star(p->x, p->y, r, p->rot, col_alpha(C_CREAM, k), r > 8 ? 1.2f : 0);
			ink_dot(p->x, p->y, r * 0.35f, col_alpha(C_WHITE, k));
			ink_set_shading(1);
		} break;
		case PT_TEXT: {
			float sx, sy; ink_apply(p->x, p->y, &sx, &sy);
			float pop = k > 0.85f ? 1 + (k - 0.85f) * 3 : 1;
			ink_text(sx, sy, p->size * pop, col_alpha(p->color, k > 0.3f ? 1 : k / 0.3f), ALIGN_CENTER, p->txt);
		} break;
		}
	}
}

int part_count(void) { int n = 0; for (int i = 0; i < MAX_PART; i++) n += s_p[i].active; return n; }
