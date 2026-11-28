// Kleine, plattformunabhaengige Mathe-Bibliothek (Vektoren + 4x4-Matrizen)
#pragma once
#include <math.h>

#ifndef PI
#define PI 3.14159265358979f
#endif

typedef struct { float x, y; } V2;
typedef struct { float x, y, z; } V3;
typedef struct { float m[16]; } M4; // zeilenweise: m[r*4+c]

static inline V2 v2(float x, float y) { V2 r = { x, y }; return r; }
static inline V2 v2add(V2 a, V2 b) { return v2(a.x + b.x, a.y + b.y); }
static inline V2 v2sub(V2 a, V2 b) { return v2(a.x - b.x, a.y - b.y); }
static inline V2 v2scale(V2 a, float s) { return v2(a.x * s, a.y * s); }
static inline V2 v2mad(V2 a, V2 b, float s) { return v2(a.x + b.x * s, a.y + b.y * s); }
static inline float v2dot(V2 a, V2 b) { return a.x * b.x + a.y * b.y; }
static inline float v2len(V2 a) { return sqrtf(a.x * a.x + a.y * a.y); }
static inline V2 v2perp(V2 a) { return v2(-a.y, a.x); }
static inline V2 v2norm(V2 a) { float l = v2len(a); return l > 1e-6f ? v2scale(a, 1.0f / l) : v2(0, 0); }
static inline V2 v2ang(float a) { return v2(cosf(a), sinf(a)); }

static inline V3 v3(float x, float y, float z) { V3 r = { x, y, z }; return r; }
static inline V3 v3add(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V3 v3sub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V3 v3scale(V3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static inline float v3dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3 v3cross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline V3 v3norm(V3 a) { float l = sqrtf(v3dot(a, a)); return l > 1e-6f ? v3scale(a, 1.0f / l) : v3(0, 1, 0); }

static inline float v3len(V3 a) { return sqrtf(v3dot(a, a)); }
static inline V3 v3lerp(V3 a, V3 b, float t) { return v3(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t); }
static inline V3 v3mad(V3 a, V3 b, float s) { return v3(a.x + b.x * s, a.y + b.y * s, a.z + b.z * s); }
static inline float distXZ(V3 a, V3 b) { float dx = a.x - b.x, dz = a.z - b.z; return sqrtf(dx * dx + dz * dz); }
static inline float yawTo(V3 from, V3 to) { return atan2f(to.x - from.x, to.z - from.z); }
static inline float approachf(float v, float t, float d) { return v < t ? (v + d > t ? t : v + d) : (v - d < t ? t : v - d); }
static inline float smooth01(float t) { t = t < 0 ? 0 : (t > 1 ? 1 : t); return t * t * (3 - 2 * t); }
static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static inline float signf(float v) { return v < 0 ? -1.0f : 1.0f; }
static inline float wrapAngle(float a) {
	while (a > PI) a -= 2 * PI;
	while (a < -PI) a += 2 * PI;
	return a;
}
static inline float turnTo(float a, float target, float maxStep) {
	float d = wrapAngle(target - a);
	if (d > maxStep) d = maxStep;
	if (d < -maxStep) d = -maxStep;
	return wrapAngle(a + d);
}

static inline M4 m4identity(void) {
	M4 r = { { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 } };
	return r;
}
static inline M4 m4mul(const M4* a, const M4* b) {
	M4 r;
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < 4; j++) {
			float s = 0;
			for (int k = 0; k < 4; k++) s += a->m[i * 4 + k] * b->m[k * 4 + j];
			r.m[i * 4 + j] = s;
		}
	return r;
}
static inline M4 m4translate(float x, float y, float z) {
	M4 r = m4identity(); r.m[3] = x; r.m[7] = y; r.m[11] = z; return r;
}
static inline M4 m4scale(float x, float y, float z) {
	M4 r = m4identity(); r.m[0] = x; r.m[5] = y; r.m[10] = z; return r;
}
static inline M4 m4rotX(float a) {
	M4 r = m4identity(); float c = cosf(a), s = sinf(a);
	r.m[5] = c; r.m[6] = -s; r.m[9] = s; r.m[10] = c; return r;
}
static inline M4 m4rotY(float a) {
	M4 r = m4identity(); float c = cosf(a), s = sinf(a);
	r.m[0] = c; r.m[2] = s; r.m[8] = -s; r.m[10] = c; return r;
}
static inline M4 m4rotZ(float a) {
	M4 r = m4identity(); float c = cosf(a), s = sinf(a);
	r.m[0] = c; r.m[1] = -s; r.m[4] = s; r.m[5] = c; return r;
}
static inline M4 m4lookAt(V3 eye, V3 target, V3 up) {
	V3 f = v3norm(v3sub(target, eye));
	V3 s = v3norm(v3cross(f, up));
	V3 u = v3cross(s, f);
	M4 r = { {
		s.x, s.y, s.z, -v3dot(s, eye),
		u.x, u.y, u.z, -v3dot(u, eye),
		-f.x, -f.y, -f.z, v3dot(f, eye),
		0, 0, 0, 1 } };
	return r;
}
static inline V3 m4point(const M4* m, V3 p) {
	return v3(m->m[0] * p.x + m->m[1] * p.y + m->m[2] * p.z + m->m[3],
	          m->m[4] * p.x + m->m[5] * p.y + m->m[6] * p.z + m->m[7],
	          m->m[8] * p.x + m->m[9] * p.y + m->m[10] * p.z + m->m[11]);
}
// Modellmatrix: Position + Drehung um Y (Blickrichtung +Z bei yaw 0)
static inline M4 m4trsY(V3 p, float yaw, float s) {
	float c = cosf(yaw) * s, sn = sinf(yaw) * s;
	M4 r = { { c, 0, sn, p.x, 0, s, 0, p.y, -sn, 0, c, p.z, 0, 0, 0, 1 } };
	return r;
}
static inline M4 m4mul3(const M4* a, const M4* b, const M4* c) { M4 t = m4mul(a, b); return m4mul(&t, c); }
static inline V3 m4dir(const M4* m, V3 p) {
	return v3(m->m[0] * p.x + m->m[1] * p.y + m->m[2] * p.z,
	          m->m[4] * p.x + m->m[5] * p.y + m->m[6] * p.z,
	          m->m[8] * p.x + m->m[9] * p.y + m->m[10] * p.z);
}
