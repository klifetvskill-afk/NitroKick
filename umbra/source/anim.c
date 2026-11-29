// Animation: Zielposen je Zustand (Gang, Kampf, Reaktionen), weiches Ueberblenden, Nachschwingen von Haar/Umhang
#include "anim.h"
#include <string.h>

typedef struct {
	Pose cur;
	V3 lastP;
	float lastYaw, speed, turn, ph, hairV[2], hair[2];
	int init, lastSt;
} AnimState;
static AnimState s_pl, s_act[MAX_ACT];
static float s_lastTime = -1;

void anim_reset(void) { memset(&s_pl, 0, sizeof(s_pl)); memset(s_act, 0, sizeof(s_act)); }

// ------------------------------------------------------------ Hilfen
static float ez(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }          // weich
static float ezOut(float t) { t = clampf(t, 0, 1); return 1 - (1 - t) * (1 - t) * (1 - t); } // schnell, dann ausrollen
static void motion(AnimState* s, V3 p, float yaw, float dt) {
	if (!s->init) { s->lastP = p; s->lastYaw = yaw; s->init = 1; }
	float d = distXZ(p, s->lastP);
	float sp = dt > 0 ? d / dt : 0;
	if (sp > 30) sp = 0; // Teleport
	s->speed = lerpf(s->speed, sp, fminf(1, dt * 10));
	float dy = wrapAngle(yaw - s->lastYaw);
	s->turn = lerpf(s->turn, dt > 0 ? clampf(dy / dt, -6, 6) : 0, fminf(1, dt * 8));
	s->lastP = p; s->lastYaw = yaw;
}

// Haar-/Umhangfeder: reagiert auf Tempo, Drehung und Huepfen
static void secondary(AnimState* s, Pose* ps, float dt) {
	float ln = sinf(ps->lean); // stetig auch bei der vollen Umdrehung der Rolle
	float tx = -0.04f - s->speed * 0.045f + ln * 0.6f, tz = -s->turn * 0.05f;
	for (int i = 0; i < 2; i++) {
		float tgt = i ? tz : tx;
		float acc = (tgt - s->hair[i]) * 90 - s->hairV[i] * 9;
		s->hairV[i] += acc * dt; s->hair[i] += s->hairV[i] * dt;
	}
	ps->hairX = clampf(s->hair[0], -0.6f, 0.4f);
	ps->hairZ = clampf(s->hair[1], -0.4f, 0.4f);
	ps->cape = 0.1f + s->speed * 0.09f - ln * 0.5f + fabsf(s->hair[1]) * 0.3f;
}

// Gang-/Laufzyklus. a: 0 = Stand, 1 = Lauf (4.4 m/s), 1.5 = Sprint
// Rolle (dir 1 vorwaerts, -1 rueckwaerts): eng zusammenrollen, um die Mitte des Knaeuels drehen
// (Kopf eingezogen, ueber Schultern und Ruecken), in der Hocke landen. u: 0..1
static void rollPose(Pose* ps, float u, float dir) {
	u = clampf(u, 0, 1);
	float tuck = ez(u / 0.22f) * (1 - ez((u - 0.68f) / 0.3f));
	float land = ez((u - 0.72f) / 0.22f);
	ps->lean = dir * ez(u) * 2 * PI + 0.22f * land;
	ps->piv = 0.22f * tuck; ps->pivZ = 0.28f * tuck;
	ps->bob = -0.64f * tuck - 0.12f * land;
	ps->chestP = 0.75f * tuck; ps->headP = 0.95f * tuck;
	ps->legL = ps->legR = -1.95f * tuck - 0.5f * land; ps->kneeL = ps->kneeR = 0.1f + 2.2f * tuck + 0.75f * land;
	ps->legOutL = ps->legOutR = 0.08f;
	ps->armL[0] = ps->armR[0] = -1.1f * tuck - 0.35f * land; ps->armL[1] = ps->armR[1] = 0.2f + 0.15f * land;
	ps->elbowL = ps->elbowR = -0.3f - 1.5f * tuck;
}

// Wie weit das Becken absinken muss, damit der tiefere Fuss den Boden beruehrt (Ober-/Unterschenkel 0.43)
static float legDrop(const Pose* ps) {
	float aL = -ps->legL - ps->lean, aR = -ps->legR - ps->lean;
	float vL = cosf(aL) + cosf(aL - ps->kneeL), vR = cosf(aR) + cosf(aR - ps->kneeR);
	return 0.43f * (2 - fmaxf(vL, vR));
}

// Seitenrolle (anvisiert, dir 1 rechts, -1 links): zusammenrollen und ueber die Schulter zur Seite drehen
static void sideRollPose(Pose* ps, float u, float dir) {
	u = clampf(u, 0, 1);
	float tuck = ez(u / 0.2f) * (1 - ez((u - 0.68f) / 0.3f));
	float land = ez((u - 0.72f) / 0.22f);
	ps->roll = dir * ez(u) * 2 * PI;
	ps->lean = 0.15f * land;
	ps->piv = 0.22f * tuck; ps->pivZ = 0.28f * tuck;
	ps->chestP = 0.75f * tuck; ps->headP = 0.9f * tuck;
	ps->legL = ps->legR = -1.95f * tuck - 0.4f * land; ps->kneeL = ps->kneeR = 0.1f + 2.2f * tuck + 0.65f * land;
	ps->legOutL = ps->legOutR = 0.08f + 0.18f * land;
	ps->armL[0] = ps->armR[0] = -1.1f * tuck - 0.3f * land; ps->armL[1] = ps->armR[1] = 0.2f + 0.25f * land;
	ps->elbowL = ps->elbowR = -0.3f - 1.5f * tuck;
	ps->bob = -0.64f * tuck - legDrop(ps) * land * (1 - tuck);
}

// Sprung nach vorn (anvisiert): in die Knie, Satz in Schrittstellung mit Armschwung, Landung in der Hocke
static void hopPose(Pose* ps, float t) {
	float c0 = ez(t / 0.08f) * (1 - ez((t - 0.06f) / 0.05f));
	float s = clampf((t - 0.08f) / 0.34f, 0, 1);
	float air = ez((t - 0.05f) / 0.06f) * (1 - ez((t - 0.37f) / 0.06f));
	float ld = ez((t - 0.38f) / 0.06f);
	ps->lean = 0.25f * c0 + 0.12f * air + 0.25f * ld;
	ps->chestP = 0.1f * c0 + 0.15f * ld; ps->headP = -0.12f * air + 0.08f * ld;
	ps->legL = -0.3f * c0 - 0.95f * air - 0.45f * ld; ps->kneeL = 0.65f * c0 + 1.1f * air + 0.75f * ld;
	ps->legR = -0.3f * c0 + 0.5f * air - 0.15f * ld; ps->kneeR = 0.65f * c0 + 0.95f * air + 0.6f * ld;
	ps->armL[0] = 0.55f * c0 - 1.35f * air - 0.6f * ld; ps->armR[0] = 0.55f * c0 - 1.0f * air - 0.5f * ld;
	ps->armL[1] = ps->armR[1] = 0.15f + 0.35f * air + 0.3f * ld;
	ps->elbowL = ps->elbowR = -0.3f - 0.6f * air;
	ps->bob = 0.42f * 4 * s * (1 - s) - legDrop(ps) * fminf(1, c0 + ld);
}

// Rueckwaertssalto (anvisiert): in die Knie, Arme hoch, abspringen, in der Luft zusammenrollen,
// rueckwaerts um die Koerpermitte drehen, in der Hocke landen
static void flipPose(Pose* ps, float t) {
	float c0 = ez(t / 0.08f) * (1 - ez((t - 0.07f) / 0.05f));
	float s = clampf((t - 0.08f) / 0.38f, 0, 1);
	float air = ez((t - 0.06f) / 0.05f) * (1 - ez((t - 0.42f) / 0.05f));
	float tuck = ez((s - 0.12f) / 0.2f) * (1 - ez((s - 0.66f) / 0.24f));
	float reach = air * (1 - tuck); // gestreckt beim Absprung und vor der Landung
	float ld = ez((t - 0.43f) / 0.06f);
	ps->lean = -ez(s) * 2 * PI + 0.2f * c0 + 0.25f * ld;
	ps->piv = 0.25f * air; ps->pivZ = 0.15f * tuck;
	ps->chestP = 0.5f * tuck - 0.2f * reach + 0.12f * ld; ps->headP = 0.4f * tuck - 0.35f * reach;
	ps->legL = ps->legR = -0.45f * c0 - 1.8f * tuck - 0.15f * reach - 0.45f * ld;
	ps->kneeL = ps->kneeR = 0.75f * c0 + 2.0f * tuck + 0.25f * reach + 0.8f * ld;
	ps->armL[0] = ps->armR[0] = 0.6f * c0 - 2.6f * reach - 1.2f * tuck - 0.7f * ld;
	ps->armL[1] = ps->armR[1] = 0.2f + 0.3f * reach + 0.45f * ld;
	ps->elbowL = ps->elbowR = -0.2f - 1.4f * tuck;
	ps->bob = 0.5f * 4 * s * (1 - s) - legDrop(ps) * fminf(1, c0 + ld);
}

static void gait(Pose* ps, float ph, float a, float armSwing) {
	float s = sinf(ph), c = cosf(ph);
	float amp = fminf(0.85f, 0.55f * a);
	ps->legL += s * amp; ps->legR += -s * amp;
	ps->kneeL += 0.08f + fmaxf(0, -c) * 1.15f * fminf(1.2f, a) + 0.06f * a;
	ps->kneeR += 0.08f + fmaxf(0, c) * 1.15f * fminf(1.2f, a) + 0.06f * a;
	ps->bob += ((1 - fabsf(s)) * 0.045f - 0.035f) * fminf(1, a);
	ps->roll += s * 0.04f * a;
	ps->twist += -s * 0.16f * a;
	ps->chestT += s * 0.22f * a;
	ps->lean += 0.04f + 0.13f * fminf(1.5f, a);
	ps->chestP += 0.04f * a;
	ps->armL[0] += -s * 0.6f * a * armSwing;
	ps->armR[0] += s * 0.45f * a * armSwing;
	ps->elbowL += -0.3f * a - fmaxf(0, s) * 0.4f * a;
	ps->elbowR += -0.3f * a - fmaxf(0, -s) * 0.3f * a;
	ps->headY += s * 0.08f * a;
	ps->headP += -ps->lean * 0.5f;
}

static void idle(Pose* ps, float t, int guard) {
	pose_base(ps);
	float b = sinf(t * 1.9f);
	ps->bob = b * 0.007f - (guard ? 0.05f : 0);
	ps->chestP = -0.02f + b * 0.018f;
	ps->headP = -b * 0.01f;
	ps->headY = sinf(t * 0.37f) * 0.15f * (guard ? 0.3f : 1);
	ps->armL[0] = 0.08f; ps->armL[1] = 0.16f + b * 0.02f; ps->elbowL = -0.3f;
	ps->armR[0] = -0.3f; ps->armR[1] = 0.25f; ps->elbowR = -0.95f; ps->wpn = 0.95f;
	ps->shd = 0.25f;
	if (guard) {
		ps->kneeL = ps->kneeR = 0.32f; ps->legL = -0.25f; ps->legR = 0.12f; ps->legOutL = ps->legOutR = 0.08f;
		ps->twist = -0.25f; ps->lean = 0.08f;
		ps->armL[0] = -0.75f; ps->armL[2] = -0.25f; ps->elbowL = -1.1f; ps->shd = 0.9f;
		ps->armR[0] = -0.55f; ps->armR[2] = 0.35f; ps->elbowR = -1.0f; ps->wpn = 1.15f;
	}
}

// Schwungposen fuer Klingenangriffe. kind: 0 rechts->links, 1 von oben, 2 links->rechts, 3 Stoss
// u: 0..1 Ausholen (wind), dann 0..1 Schlag (act), dann 0..1 Ausklingen (rec)
static void swing(Pose* ps, int kind, float wind, float act, float rec) {
	// Ausgangswerte (Ausholen), Endpunkt des Schlags, Ausklang
	float W[12], S[12], R[12];
	// Reihenfolge: armR0, armR1, armR2, elbowR, wpn, twist, chestT, lean, bob, legL, legR, kneeL
	switch (kind) {
	case 0: { float w[] = { -1.1f, 0.35f, 1.55f, -1.4f, 1.25f, -0.55f, -0.35f, -0.02f, -0.04f, -0.3f, 0.25f, 0.3f };
		float s[] = { -1.35f, 0.25f, -1.25f, -0.15f, 1.55f, 0.6f, 0.4f, 0.18f, -0.08f, -0.45f, 0.3f, 0.45f };
		float r[] = { -1.0f, 0.3f, -0.9f, -0.6f, 1.25f, 0.35f, 0.2f, 0.1f, -0.05f, -0.35f, 0.25f, 0.35f };
		memcpy(W, w, sizeof W); memcpy(S, s, sizeof S); memcpy(R, r, sizeof R); } break;
	case 1: { float w[] = { -2.75f, 0.2f, 0.25f, -1.35f, 1.3f, -0.2f, -0.1f, -0.12f, -0.02f, -0.25f, 0.2f, 0.25f };
		float s[] = { -0.45f, 0.1f, -0.1f, -0.1f, 1.55f, 0.2f, 0.1f, 0.32f, -0.12f, -0.6f, 0.35f, 0.6f };
		float r[] = { -0.6f, 0.15f, 0.0f, -0.5f, 1.3f, 0.1f, 0.05f, 0.18f, -0.08f, -0.45f, 0.3f, 0.45f };
		memcpy(W, w, sizeof W); memcpy(S, s, sizeof S); memcpy(R, r, sizeof R); } break;
	case 2: { float w[] = { -1.25f, 0.15f, -1.35f, -1.9f, 1.4f, 0.65f, 0.35f, 0.0f, -0.05f, -0.3f, 0.2f, 0.3f };
		float s[] = { -1.4f, 0.3f, 1.55f, -0.1f, 1.55f, -0.75f, -0.45f, 0.2f, -0.1f, -0.55f, 0.35f, 0.5f };
		float r[] = { -1.05f, 0.3f, 1.2f, -0.55f, 1.3f, -0.45f, -0.25f, 0.12f, -0.06f, -0.45f, 0.3f, 0.4f };
		memcpy(W, w, sizeof W); memcpy(S, s, sizeof S); memcpy(R, r, sizeof R); } break;
	default: { float w[] = { -0.9f, 0.25f, 0.45f, -2.1f, 1.57f, -0.45f, -0.25f, -0.05f, -0.05f, -0.2f, 0.25f, 0.3f };
		float s[] = { -1.55f, 0.1f, 0.05f, -0.02f, 1.57f, 0.15f, 0.1f, 0.3f, -0.14f, -0.75f, 0.4f, 0.7f };
		float r[] = { -1.3f, 0.15f, 0.1f, -0.4f, 1.5f, 0.1f, 0.05f, 0.2f, -0.1f, -0.6f, 0.35f, 0.55f };
		memcpy(W, w, sizeof W); memcpy(S, s, sizeof S); memcpy(R, r, sizeof R); } break;
	}
	float v[12];
	for (int i = 0; i < 12; i++) {
		float x = ps->armR[0];
		(void)x;
		if (act <= 0) v[i] = lerpf(i == 4 ? ps->wpn : 0, W[i], ez(wind));
		else if (rec <= 0) v[i] = lerpf(W[i], S[i], ezOut(act));
		else v[i] = lerpf(S[i], R[i], ez(rec));
	}
	if (act <= 0) { // aus der Ruhehaltung ins Ausholen
		float base[12] = { ps->armR[0], ps->armR[1], ps->armR[2], ps->elbowR, ps->wpn, ps->twist, ps->chestT, ps->lean, ps->bob, ps->legL, ps->legR, ps->kneeL };
		for (int i = 0; i < 12; i++) v[i] = lerpf(base[i], W[i], ez(wind));
	}
	ps->armR[0] = v[0]; ps->armR[1] = v[1]; ps->armR[2] = v[2]; ps->elbowR = v[3]; ps->wpn = v[4];
	ps->twist = v[5]; ps->chestT = v[6]; ps->lean = v[7]; ps->bob = v[8]; ps->legL = v[9]; ps->legR = v[10]; ps->kneeL = v[11];
	ps->kneeR = 0.2f + fabsf(v[10]) * 0.5f;
	// Schildarm balanciert
	ps->armL[0] = -0.5f - v[7] * 0.8f; ps->armL[1] = 0.35f; ps->elbowL = -1.0f; ps->shd = 0.6f;
	ps->headY = -v[5] * 0.5f;
}

static float s_dt = 1 / 60.0f;
void anim_begin(void) {
	s_dt = s_lastTime < 0 ? 1 / 60.0f : clampf(g.time - s_lastTime, 0, 0.1f);
	s_lastTime = g.time;
}

// ------------------------------------------------------------ Spieler
static void playerTarget(Pose* ps, float dt) {
	Player* p = &g.pl;
	AnimState* s = &s_pl;
	float t = p->t;
	int st0 = p->st;
	int stow = !p->drawn && st0 != PS_ATK && st0 != PS_SPIN && st0 != PS_HEAVY && st0 != PS_CHARGE && st0 != PS_RIPOSTE;
	if (st0 == PS_DRINK || st0 == PS_REST || st0 == PS_OPEN || st0 == PS_BOW || st0 == PS_THROW || st0 == PS_HOOKSHOT || st0 == PS_HOOKFLY || g.ui == UI_ITEMGET) stow = 1;
	int enemyNear = p->lock >= 0 && !stow;
	idle(ps, g.time, enemyNear);
	if (stow) {
		// Haende frei: rechter Arm haengt locker wie der linke
		ps->armR[0] = 0.06f; ps->armR[1] = 0.16f; ps->elbowR = -0.32f; ps->armL[1] = 0.16f;
	}
	float a = s->speed / 4.4f;
	switch (p->st) {
	case PS_MOVE: {
		if (a > 0.05f) {
			s->ph += dt * (4.2f + s->speed * 1.55f);
			if (enemyNear && !p->sprint) { idle(ps, g.time, 1); }
			if (stow) { ps->armR[0] = 0.06f; ps->elbowR = -0.32f; }
			gait(ps, s->ph, a, enemyNear ? 0.4f : 1);
			if (p->sprint) { ps->lean += 0.12f; ps->elbowL -= 0.3f; ps->elbowR -= 0.3f; }
			ps->roll += -s->turn * 0.05f * fminf(1, a);
		} else s->ph = 0;
		if (p->blocking) {
			ps->armL[0] = -1.3f; ps->armL[2] = -0.6f; ps->armL[1] = 0.25f; ps->elbowL = -1.25f; ps->shd = 1.35f;
			ps->kneeL += 0.2f; ps->kneeR += 0.2f; ps->bob -= 0.05f; ps->lean += 0.08f; ps->headP += 0.08f;
			if (p->parryT > 0.1f) { ps->armL[2] = -0.2f; ps->armL[0] = -1.6f; ps->shd = 1.5f; }
		}
		if (g.ui == UI_DIALOG && g.dlgI < g.dlgN && g.dlgSp[g.dlgI] == SPK_LUMI) {
			// Kael nickt, waehrend Lumi fuer ihn spricht
			ps->headP += 0.12f + sinf(g.time * 7) * 0.08f * (sinf(g.time * 1.3f) > 0.3f);
		}
		if (g.ui == UI_ITEMGET) {
			ps->armL[0] = ps->armR[0] = -2.85f; ps->armL[1] = ps->armR[1] = 0.35f; ps->elbowL = ps->elbowR = -0.35f;
			ps->headP = -0.25f; ps->hideWeapon = 1; ps->lean = -0.05f; ps->shd = 0;
		}
	} break;
	case PS_ROLL:
		switch (p->rollKind) {
		case RK_LEFT: case RK_RIGHT: sideRollPose(ps, t / 0.5f, p->rollKind == RK_RIGHT ? 1 : -1); break;
		case RK_HOP: hopPose(ps, t); break;
		case RK_FLIP: flipPose(ps, t); break;
		default: rollPose(ps, t / 0.52f, 1); break;
		}
		break;
	case PS_ATK: {
		static const float W[3] = { 0.15f, 0.13f, 0.2f }, A[3] = { 0.12f, 0.12f, 0.15f }, T[3] = { 0.5f, 0.48f, 0.66f };
		int c = p->combo;
		static const int kinds[3] = { 0, 1, 2 };
		float wind = clampf(t / W[c], 0, 1), act = t > W[c] ? clampf((t - W[c]) / A[c], 0.001f, 1) : 0;
		float rec = t > W[c] + A[c] ? clampf((t - W[c] - A[c]) / (T[c] - W[c] - A[c]), 0.001f, 1) : 0;
		swing(ps, kinds[c], wind, act, rec);
	} break;
	case PS_CHARGE: {
		float u = ez(t / 0.4f), sh = t > 0.42f ? sinf(g.time * 40) * 0.03f : 0;
		ps->armR[0] = lerpf(-0.6f, -0.35f, u); ps->armR[2] = lerpf(0.8f, 1.65f, u) + sh; ps->armR[1] = 0.35f; ps->elbowR = -0.45f; ps->wpn = 1.6f;
		ps->twist = -0.9f * u; ps->chestT = -0.35f * u; ps->bob = -0.14f * u; ps->lean = 0.12f;
		ps->legL = -0.45f; ps->legR = 0.35f; ps->kneeL = 0.6f; ps->kneeR = 0.45f; ps->legOutL = ps->legOutR = 0.12f;
		ps->armL[0] = -0.8f; ps->armL[2] = 0.6f; ps->elbowL = -0.8f; ps->shd = 0.7f; ps->headY = 0.5f * u;
	} break;
	case PS_SPIN:
		ps->armR[0] = -1.5f; ps->armR[2] = 1.45f; ps->elbowR = -0.05f; ps->wpn = 1.55f; ps->armR[1] = 0.3f;
		ps->armL[0] = -1.1f; ps->armL[2] = 1.2f; ps->elbowL = -0.4f; ps->shd = 0.8f;
		ps->bob = -0.16f; ps->kneeL = ps->kneeR = 0.55f; ps->lean = 0.12f; ps->legOutL = ps->legOutR = 0.22f; ps->legL = -0.2f; ps->legR = 0.2f;
		break;
	case PS_HEAVY: {
		float wind = clampf(t / 0.42f, 0, 1), act = t > 0.42f ? clampf((t - 0.42f) / 0.14f, 0.001f, 1) : 0;
		float rec = t > 0.56f ? clampf((t - 0.56f) / 0.39f, 0.001f, 1) : 0;
		swing(ps, 1, wind, act, rec);
		ps->bob -= 0.06f * wind; ps->kneeR += 0.3f;
		if (act > 0 && rec <= 0) { ps->bob -= 0.08f; ps->lean += 0.1f; }
	} break;
	case PS_HURT: {
		float u = 1 - ez(t / 0.42f);
		ps->lean = -0.4f * u; ps->headP = -0.4f * u; ps->chestP = -0.2f * u; ps->armL[0] = -0.7f * u; ps->armR[0] = -0.5f * u;
		ps->armL[1] = ps->armR[1] = 0.5f * u; ps->kneeL += 0.3f * u; ps->kneeR += 0.3f * u;
	} break;
	case PS_KNOCK: {
		float fall = ez(t / 0.35f), rise = ez((t - 0.6f) / 0.4f), u = fall * (1 - rise);
		ps->lean = -1.45f * u; ps->bob = -0.72f * u; ps->legL = -1.3f * u; ps->legR = -0.9f * u; ps->kneeL = 1.2f * u; ps->kneeR = 0.7f * u;
		ps->armL[0] = -1.5f * u; ps->armR[0] = -1.9f * u; ps->headP = 0.5f * u;
	} break;
	case PS_DRINK: {
		float up = ez(t / 0.35f) * (1 - ez((t - 0.8f) / 0.2f));
		ps->armR[0] = -0.2f; ps->wpn = 0.2f;
		ps->armL[0] = -1.5f * up; ps->armL[2] = -0.65f * up; ps->elbowL = -0.3f - 1.9f * up; ps->headP = -0.35f * ez((t - 0.25f) / 0.2f) * (1 - ez((t - 0.8f) / 0.2f));
		ps->shd = 0.1f;
	} break;
	case PS_BOW: {
		float d = clampf(p->draw / 0.45f, 0, 1);
		ps->hideWeapon = 1; ps->bowL = 1;
		ps->twist = 0.55f; ps->chestT = 0.35f; ps->headY = -0.7f; ps->headP = -p->aimPitch * 0.5f;
		ps->armL[0] = -1.5f - p->aimPitch; ps->armL[2] = -0.55f; ps->elbowL = -0.05f; ps->shd = PI / 2;
		ps->armR[0] = -1.5f - p->aimPitch; ps->armR[2] = -0.9f + 0.6f * d; ps->armR[1] = 0.3f + 0.6f * d; ps->elbowR = -0.4f - 1.9f * d;
		ps->legL = -0.2f; ps->legR = 0.2f; ps->legOutL = ps->legOutR = 0.15f; ps->kneeL = ps->kneeR = 0.15f;
	} break;
	case PS_THROW: {
		float w = ez(t / 0.22f), th = ezOut((t - 0.22f) / 0.12f);
		ps->hideWeapon = 1;
		ps->armR[0] = t < 0.22f ? lerpf(-0.3f, -2.8f, w) : lerpf(-2.8f, -0.8f, th); ps->elbowR = t < 0.22f ? -1.6f * w : lerpf(-1.6f, -0.1f, th);
		ps->twist = t < 0.22f ? -0.5f * w : lerpf(-0.5f, 0.5f, th); ps->lean = t < 0.22f ? -0.1f : 0.25f;
		ps->legL = -0.35f; ps->kneeL = 0.35f; ps->legR = 0.25f;
	} break;
	case PS_HOOKSHOT:
		ps->armR[0] = -1.55f; ps->elbowR = -0.05f; ps->hideWeapon = 1; ps->armL[0] = -0.5f; ps->elbowL = -1.2f;
		ps->twist = 0.2f; ps->legL = -0.3f; ps->kneeL = 0.3f; ps->lean = 0.08f;
		break;
	case PS_HOOKFLY:
		ps->armR[0] = -2.1f; ps->elbowR = -0.2f; ps->hideWeapon = 1; ps->armL[0] = -0.4f;
		ps->legL = 0.4f; ps->legR = 0.15f; ps->kneeL = 0.9f; ps->kneeR = 0.5f; ps->lean = -0.15f;
		break;
	case PS_RIPOSTE: {
		float wind = clampf(t / 0.45f, 0, 1), act = t > 0.45f ? clampf((t - 0.45f) / 0.1f, 0.001f, 1) : 0;
		float rec = t > 0.7f ? clampf((t - 0.7f) / 0.4f, 0.001f, 1) : 0;
		swing(ps, 3, wind, act, rec);
	} break;
	case PS_FALL:
		ps->armL[0] = ps->armR[0] = -2.6f + sinf(g.time * 20) * 0.3f; ps->elbowL = ps->elbowR = -0.4f;
		ps->legL = -0.4f; ps->legR = 0.3f; ps->kneeL = 0.8f; ps->kneeR = 0.4f; ps->headP = -0.4f;
		break;
	case PS_OPEN: {
		float r = ez(t / 0.35f) * (1 - ez((t - 0.6f) / 0.3f));
		ps->armL[0] = ps->armR[0] = -1.3f * r; ps->elbowL = ps->elbowR = -0.5f; ps->lean = 0.35f * r; ps->bob = -0.12f * r;
		ps->kneeL = ps->kneeR = 0.35f * r; ps->hideWeapon = t > 0.15f; ps->headP = 0.2f * r;
		if (g.ui == UI_ITEMGET || t > 0.9f) {
			float h = ez((t - 0.9f) / 0.2f);
			ps->armL[0] = ps->armR[0] = -2.85f * h; ps->armL[1] = ps->armR[1] = 0.35f; ps->elbowL = ps->elbowR = -0.35f;
			ps->headP = -0.25f * h; ps->hideWeapon = 1; ps->lean = 0;
		}
	} break;
	case PS_REST:
		ps->bob = -0.44f; ps->legL = -1.45f; ps->kneeL = 1.5f; ps->legR = 0.25f; ps->kneeR = 1.75f;
		ps->lean = 0.12f; ps->headP = 0.35f; ps->chestP = 0.1f;
		ps->armR[0] = -0.7f; ps->elbowR = -0.9f; ps->wpn = 1.4f; ps->armL[0] = -0.6f; ps->elbowL = -1.0f;
		break;
	case PS_DEAD: {
		float k = ez(t / 0.45f), f = ez((t - 0.35f) / 0.6f);
		ps->kneeL = ps->kneeR = 1.4f * k * (1 - f * 0.6f); ps->bob = -0.35f * k - 0.5f * f; ps->lean = 0.4f * k - 1.9f * f;
		ps->legL = ps->legR = -0.9f * k * (1 - f); ps->armL[0] = -0.4f - 2.0f * f; ps->armR[0] = -0.4f - 2.2f * f; ps->headP = -0.3f * f;
		ps->armL[1] = ps->armR[1] = 0.5f * f;
	} break;
	}
	ps->stowed = stow;
	if (stow) { ps->hideWeapon = 0; if (p->st != PS_BOW) ps->bowL = 0; }
	// Blick zum Ziel oder Gespraechspartner
	if (p->lock >= 0 && p->st == PS_MOVE && g.act[p->lock].alive) {
		float d = wrapAngle(yawTo(p->p, g.act[p->lock].p) - p->yaw);
		ps->headY += clampf(d, -0.9f, 0.9f) * 0.8f;
	} else if (g.interact >= 0 && g.interactKind == 5 && p->st == PS_MOVE) {
		float d = wrapAngle(yawTo(p->p, g.act[g.interact].p) - p->yaw);
		ps->headY += clampf(d, -0.9f, 0.9f) * 0.7f;
	}
}

void anim_player(Pose* out) {
	float dt = s_dt;
	AnimState* s = &s_pl;
	int fresh = !s->init;
	motion(s, g.pl.p, g.pl.yaw, dt);
	Pose tgt;
	playerTarget(&tgt, dt);
	if (fresh) s->cur = tgt;
	int st = g.pl.st;
	float rate = (st == PS_ATK || st == PS_SPIN || st == PS_HEAVY || st == PS_RIPOSTE || st == PS_ROLL) ? 40 : (st == PS_HURT || st == PS_KNOCK ? 30 : 14);
	// nach Rolle/Salto steht der Koerper bei 360 Grad: auf den gleichen Winkel nahe 0 setzen, sonst dreht er zurueck
	if (st != PS_ROLL) { s->cur.lean = wrapAngle(s->cur.lean); s->cur.roll = wrapAngle(s->cur.roll); }
	pose_blend(&s->cur, &tgt, 1 - expf(-dt * rate));
	if (st == PS_ROLL) {
		// Drehung, Flughoehe und Drehpunkt ohne Verzoegerung (volle Umdrehung, Bodenkontakt)
		s->cur.lean = tgt.lean; s->cur.roll = tgt.roll; s->cur.bob = tgt.bob; s->cur.piv = tgt.piv; s->cur.pivZ = tgt.pivZ;
	}
	s->lastSt = st;
	secondary(s, &s->cur, dt);
	*out = s->cur;
}

// ------------------------------------------------------------ Gegner
static void enemyTarget(Actor* a, AnimState* s, Pose* ps, float dt) {
	float t = a->t;
	int wind = a->st == ES_WIND, act = a->st == ES_ACTIVE, recv = a->st == ES_RECOVER;
	float sp = s->speed / 4.4f;
	idle(ps, g.time + a->home.x, a->aware);
	if (sp > 0.05f) { s->ph += dt * (4.0f + s->speed * 1.5f); gait(ps, s->ph, sp, 1); }
	switch (a->type) {
	case A_HUSK: case A_BONE: case A_SHADE: {
		if (a->type == A_HUSK) { ps->lean += 0.28f; ps->chestP += 0.18f; ps->headP += -0.25f; ps->armL[0] += 0.2f; ps->elbowL = -0.2f; ps->headR = sinf(g.time * 0.8f + a->home.z) * 0.15f; }
		float W = a->type == A_SHADE ? 0.38f : (a->atk == 2 ? 0.3f : 0.58f);
		int kind = a->atk == 2 ? 2 : (a->atk == 1 ? 1 : 0);
		if (wind) swing(ps, kind, clampf(t / W, 0, 1), 0, 0);
		if (act) swing(ps, kind, 1, clampf(t / 0.18f, 0.001f, 1), 0);
		if (recv) swing(ps, kind, 1, 1, clampf(t / 0.7f, 0.001f, 1));
	} break;
	case A_ARCHER:
		if (wind && a->atk == 0) {
			float d = clampf(t / 0.8f, 0, 1);
			ps->twist = 0.5f; ps->headY = -0.6f;
			ps->armR[0] = -1.5f; ps->elbowR = -0.05f; ps->wpn = 0; ps->wpnRoll = PI / 2;
			ps->armL[0] = -1.5f; ps->armL[2] = -0.9f + 0.6f * d; ps->armL[1] = 0.3f + 0.5f * d; ps->elbowL = -0.4f - 1.8f * d;
		} else if ((wind || act) && a->atk == 1) swing(ps, 1, wind ? clampf(t / 0.45f, 0, 1) : 1, act ? clampf(t / 0.15f, 0.001f, 1) : 0, 0);
		else { ps->wpn = 0.2f; ps->wpnRoll = PI / 2; }
		break;
	case A_KNIGHT: {
		ps->armL[0] = -1.0f; ps->armL[2] = -0.55f; ps->elbowL = -1.25f; ps->shd = 1.35f;
		ps->armR[0] = -0.5f; ps->elbowR = -0.6f; ps->wpn = 0.9f;
		static const float WD[3] = { 0.85f, 0.7f, 0.65f }, AC[3] = { 0.18f, 0.24f, 0.45f };
		int k = a->atk == 0 ? 1 : (a->atk == 1 ? 0 : 3);
		if (wind) swing(ps, k, clampf(t / WD[a->atk], 0, 1), 0, 0);
		if (act) swing(ps, k, 1, clampf(t / AC[a->atk], 0.001f, 1), 0);
		if (recv) swing(ps, k, 1, 1, clampf(t / 0.95f, 0.001f, 1));
		if (wind || act || recv) { ps->armL[0] = -0.6f; ps->elbowL = -1.0f; ps->armL[2] = 0.1f; ps->shd = 0.8f; }
	} break;
	case A_QUEEN:
		ps->armL[0] = -0.3f; ps->armL[1] = 0.3f; ps->elbowL = -0.6f;
		ps->armR[0] = -0.6f; ps->elbowR = -1.0f; ps->wpn = -0.3f;
		ps->bob = sinf(g.time * 1.7f) * 0.03f;
		if (wind) { float u = ez(t / 0.8f); ps->armR[0] = -0.6f - 1.9f * u; ps->elbowR = -1.0f + 0.8f * u; ps->armL[0] = -1.8f * u; ps->armL[1] = 0.8f * u; ps->headP = -0.2f * u; }
		if (a->st == ES_S1) { float u = ez(t / 0.6f); ps->armL[0] = ps->armR[0] = -2.6f * u; ps->armL[1] = ps->armR[1] = 0.6f; ps->headP = -0.3f * u; ps->elbowL = ps->elbowR = -0.3f; }
		if (a->st == ES_S2) { float u = ez(t / 0.8f); ps->armL[0] = ps->armR[0] = -1.4f; ps->armL[1] = ps->armR[1] = 1.3f * u; ps->elbowL = ps->elbowR = -0.2f; ps->chestP = -0.2f * u; }
		if (a->st == ES_STAGGER) { ps->lean = 0.6f; ps->chestP = 0.4f; ps->headP = 0.5f; ps->armR[0] = 0.2f; ps->armL[0] = 0.3f; }
		ps->cape = 0.25f + sinf(g.time * 1.3f) * 0.08f;
		break;
	case A_COLOSSUS:
		ps->armL[0] = -0.15f; ps->armR[0] = -0.15f; ps->armL[1] = ps->armR[1] = 0.28f; ps->elbowL = ps->elbowR = -0.4f;
		ps->lean += 0.12f; ps->chestP += 0.1f;
		if (a->atk == 0 && (wind || act || recv)) {
			float u = wind ? ez(t / 1.1f) : 1, d = act || recv ? ezOut(act ? t / 0.15f : 1) : 0;
			ps->armL[0] = ps->armR[0] = lerpf(-0.2f, -2.9f, u) + 2.0f * d; ps->elbowL = ps->elbowR = -0.6f * u + 0.5f * d;
			ps->armL[1] = ps->armR[1] = 0.15f; ps->lean = -0.25f * u + 0.75f * d; ps->bob = -0.25f * d; ps->kneeL = ps->kneeR = 0.6f * d;
		}
		if (a->atk == 1 && (wind || act)) swing(ps, 0, wind ? ez(t / 0.9f) : 1, act ? clampf(t / 0.35f, 0.001f, 1) : 0, 0);
		if (a->st == ES_S1) { float u = ez(t / 0.8f); ps->armR[0] = -2.8f * u; ps->elbowR = -1.2f * u; ps->twist = -0.4f * u; }
		if (a->st == ES_STAGGER) { ps->bob = -0.7f; ps->lean = 0.6f; ps->armL[0] = ps->armR[0] = -0.7f; ps->legL = -1.2f; ps->kneeL = 1.4f; ps->legR = 0.3f; ps->kneeR = 1.6f; ps->headP = 0.4f; }
		break;
	case A_UMBRA: {
		static const float W[3] = { 0.28f, 0.2f, 0.32f };
		int kind = a->atk == 1 ? 1 : (a->atk == 2 ? 2 : 0);
		idle(ps, g.time, 1);
		if (sp > 0.05f) gait(ps, s->ph, sp, 0.4f);
		if (wind) swing(ps, kind, clampf(t / W[a->atk], 0, 1), 0, 0);
		if (act) swing(ps, kind, 1, clampf(t / 0.14f, 0.001f, 1), 0);
		if (recv) swing(ps, kind, 1, 1, clampf(t / 0.5f, 0.001f, 1));
		if (a->st == ES_S1) rollPose(ps, t / 0.45f, -1); // Rueckwaertsrolle
		if (a->st == ES_S2) { float u = ez(t / 0.6f); ps->armR[0] = lerpf(-2.6f, -1.0f, u); ps->elbowR = -0.2f; ps->wpn = PI / 2; ps->lean = 0.25f * u; }
		if (a->st == ES_STAGGER) { ps->lean = -0.45f; ps->armR[0] = 0.4f; ps->armL[0] = -0.4f; ps->headP = -0.45f; ps->kneeL = ps->kneeR = 0.4f; }
	} break;
	case A_NPC: {
		ps->armL[0] = 0.05f; ps->armR[0] = -0.2f; ps->elbowR = -0.6f; ps->wpn = 1.3f;
		if (g.ui == UI_DIALOG && g.dlgI < g.dlgN && g.dlgSp[g.dlgI] == a->npc && distXZ(a->p, g.pl.p) < 4) {
			// Gesten beim Sprechen
			ps->armL[0] = -0.6f + sinf(g.time * 3.1f) * 0.25f; ps->elbowL = -1.0f + sinf(g.time * 2.3f) * 0.3f; ps->armL[2] = -0.3f;
			ps->headP = sinf(g.time * 4.2f) * 0.06f; ps->headY = sinf(g.time * 1.4f) * 0.1f;
		}
		if (a->npc >= 3) ps->bob = sinf(g.time * 1.5f) * 0.05f + 0.05f;
	} break;
	}
	if (a->st == ES_PARRIED) {
		// Taumeln: Oberkoerper nach hinten, Arme rudern, Ausfallschritt zurueck, wackeln
		float u = ez(t / 0.2f) * (1 - ez((t - 1.4f) / 0.4f));
		float w = sinf(t * 9) * (1 - clampf(t / 1.4f, 0, 1));
		ps->lean = -0.55f * u + 0.08f * w; ps->roll = 0.15f * w * u; ps->headP = -0.5f * u; ps->headR = 0.2f * w * u;
		ps->armR[0] = (-0.6f + 0.5f * w) * u; ps->armR[1] = 1.0f * u; ps->elbowR = -0.4f;
		ps->armL[0] = (-0.8f - 0.5f * w) * u; ps->armL[1] = 0.9f * u; ps->elbowL = -0.5f;
		ps->legL = -0.4f * u; ps->legR = 0.55f * u; ps->kneeL = 0.5f * u; ps->kneeR = 0.3f * u; ps->bob = -0.1f * u;
		ps->wpn = 0.3f;
	}
	if (a->recoil > 0 && a->st != ES_PARRIED) {
		// Rueckstoss vom Schild: kurz aus dem Gleichgewicht
		float u = sinf(clampf(1 - a->recoil / 0.5f, 0, 1) * PI);
		ps->lean -= 0.4f * u; ps->headP -= 0.35f * u; ps->armR[0] += 0.7f * u; ps->armR[1] += 0.6f * u; ps->elbowR += 0.4f * u;
		ps->armL[1] += 0.6f * u; ps->legR += 0.4f * u; ps->legL -= 0.2f * u; ps->kneeL += 0.3f * u; ps->roll += 0.12f * u;
	}
	if (a->st == ES_STAGGER && a->type != A_COLOSSUS && a->type != A_QUEEN && a->type != A_UMBRA) {
		float u = 1 - ez(t / 0.5f);
		ps->lean -= 0.35f * u; ps->headP -= 0.3f * u; ps->armL[1] += 0.4f * u; ps->armR[1] += 0.4f * u;
	}
	if (a->st == ES_DYING) {
		float u = ez(t / 0.7f);
		ps->kneeL = ps->kneeR = 1.3f * u; ps->bob = -0.5f * u; ps->lean = 0.5f * u; ps->headP = 0.5f * u; ps->armL[0] = ps->armR[0] = 0.3f * u;
	}
}

void anim_actor(Actor* a, Pose* out) {
	float dt = s_dt;
	int i = (int)(a - g.act);
	AnimState* s = &s_act[i];
	if (s->init && distXZ(s->lastP, a->p) > 6) s->init = 0;
	int fresh = !s->init;
	motion(s, a->p, a->yaw, dt);
	Pose tgt;
	enemyTarget(a, s, &tgt, dt);
	if (fresh) s->cur = tgt;
	int fast = a->st == ES_ACTIVE || a->st == ES_S1;
	int rolling = a->type == A_UMBRA && a->st == ES_S1;
	if (!rolling) s->cur.lean = wrapAngle(s->cur.lean); // nach der Rolle nicht zurueckdrehen
	pose_blend(&s->cur, &tgt, 1 - expf(-dt * (fast ? 35 : 12)));
	if (rolling) s->cur.lean = tgt.lean;
	secondary(s, &s->cur, dt);
	*out = s->cur;
}

void anim_quad(Actor* a, QPose* q) {
	float dt = s_dt;
	int i = (int)(a - g.act);
	AnimState* s = &s_act[i];
	if (s->init && distXZ(s->lastP, a->p) > 6) s->init = 0;
	motion(s, a->p, a->yaw, dt);
	memset(q, 0, sizeof(*q));
	float sp = s->speed / (a->type == A_STAG ? 6.0f : 5.0f);
	s->ph += dt * (2.0f + s->speed * (a->type == A_STAG ? 0.9f : 2.0f));
	q->phase = s->ph;
	q->speed = sp;
	q->tail = 1;
	q->headY = clampf(-s->turn * 0.1f, -0.4f, 0.4f);
	q->headP = sinf(g.time * 1.6f) * 0.04f;
	q->roll = -s->turn * 0.03f;
	float t = a->t;
	if (a->type == A_HOUND) {
		if (a->st == ES_WIND) { q->crouch = 0.12f * ez(t / 0.3f); q->headP = 0.35f; q->lean = 0.15f; q->jaw = 1; }
		if (a->st == ES_ACTIVE) { q->lean = -0.35f; q->headP = -0.2f; q->speed = 1.2f; }
		if (a->st == ES_RECOVER) q->lean = 0.1f;
		if (a->aware && a->st == ES_CHASE) { q->headP = 0.2f; q->crouch = 0.04f; }
	} else {
		if (a->st == ES_S1) { q->headP = 0.6f * ez(t / 0.3f); q->crouch = 0.25f; q->lean = 0.1f; q->phase = g.time * 9 * (sinf(g.time * 3) > 0); q->speed = 0.4f; }
		if (a->st == ES_S2) { q->headP = 0.65f; q->lean = 0.12f; }
		if (a->st == ES_WIND) { q->headP = 0.55f * ez(t / 0.5f); q->headY = -0.4f * ez(t / 0.5f); }
		if (a->st == ES_ACTIVE) { q->headP = -0.4f; q->headY = 0.6f * ezOut(t / 0.2f) - 0.4f; }
		if (a->st == ES_S3) {
			float r = a->done ? 1 - ez((t - 0.85f) / 0.25f) : ez(t / 0.6f);
			q->rear = 0.9f * r; q->headP = -0.3f * r;
		}
		if (a->st == ES_STAGGER) { q->headP = 0.9f; q->crouch = 0.45f; q->roll = sinf(g.time * 3) * 0.08f; }
	}
	if (a->st == ES_DYING) { q->crouch = 0.6f * ez(t / 1.0f); q->roll = 0.5f * ez(t / 1.0f); q->headP = 0.8f; q->speed = 0; }
}

