/* collision.h - Collision System: primitive overlap tests (all inline) */
#ifndef INK_COLLISION_H
#define INK_COLLISION_H
#include "util.h"

static inline int aabb_overlap(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh) {
	return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}
static inline int circle_overlap(float ax, float ay, float ar, float bx, float by, float br) {
	float r = ar + br;
	return dist2f(ax, ay, bx, by) < r * r;
}
static inline int circle_aabb(float cx, float cy, float r, float x, float y, float w, float h) {
	float nx = clampf(cx, x, x + w), ny = clampf(cy, y, y + h);
	return dist2f(cx, cy, nx, ny) < r * r;
}
#endif
