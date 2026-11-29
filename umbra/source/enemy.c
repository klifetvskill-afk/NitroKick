// Gegner- und Boss-KI
#include "game.h"
#include "audio.h"
#include <string.h>

static unsigned s_rng = 777;
static float frand(void) { s_rng = s_rng * 1664525u + 1013904223u; return ((s_rng >> 8) & 0xFFFF) / 65535.0f; }
static float frs(void) { return frand() * 2 - 1; }

static const int GLUT[A_TYPES] = { 30, 25, 35, 160, 15, 0, 2000, 3000, 4500, 0, 0, 0 };

static int isBoss(const Actor* a) { return a->type >= A_STAG && a->type <= A_UMBRA; }
static float dToP(const Actor* a) { return distXZ(a->p, g.pl.p); }
static float angToP(const Actor* a) { return wrapAngle(yawTo(a->p, g.pl.p) - a->yaw); }
static void face(Actor* a, float rate, float dt) { a->yaw = turnTo(a->yaw, yawTo(a->p, g.pl.p), rate * dt); }
static V3 fwdOf(float yaw) { return v3(sinf(yaw), 0, cosf(yaw)); }
static void setSt(Actor* a, int st) { a->st = st; a->t = 0; a->done = 0; }

static int canSee(const Actor* a) {
	if (g.pl.st == PS_DEAD) return 0;
	return !lvl_raycast(v3add(a->p, v3(0, 1.4f, 0)), v3add(g.pl.p, v3(0, 1.2f, 0)), NULL);
}

// Bewegung mit Wand-/Abgrundvermeidung. Rueckgabe: 1 wenn gegen etwas gestossen
static int actorMove(Actor* a, V3 vel, float dt, int floats) {
	float r = actor_radius(a);
	V3 np = v3mad(a->p, v3add(vel, a->kv), dt);
	a->kv = v3scale(a->kv, fmaxf(0, 1 - dt * 6));
	if (!floats) {
		Cell* c = lvl_cell(lvl_cx(np.x), lvl_cx(np.z));
		float gy = lvl_ground(np.x, np.z);
		if (c->type == C_PIT || c->type == C_WATER || c->type == C_LAVA || gy < a->p.y - 1.2f) { np.x = a->p.x; np.z = a->p.z; }
	}
	V3 want = np;
	int hit = lvl_collide(&np, r, a->p.y);
	// geschlossene Tueren/Bloecke etc. sind Zellen - lvl_collide deckt das ab
	a->p.x = np.x; a->p.z = np.z;
	float gy = lvl_ground(a->p.x, a->p.z);
	if (gy > -50) a->p.y = gy;
	if (v3len(v3sub(np, want)) > 0.02f) hit = 1;
	if (v3len(vel) > 0.1f) a->walkPh += dt * v3len(vel) * 2.2f;
	return hit;
}

static void moveToward(Actor* a, V3 tgt, float speed, float dt, int floats) {
	V3 d = v3sub(tgt, a->p); d.y = 0;
	float l = v3len(d);
	if (l < 0.05f) return;
	V3 dir = v3scale(d, 1 / l);
	if (actorMove(a, v3scale(dir, speed), dt, floats)) {
		// seitlich ausweichen
		V3 side = v3(-dir.z, 0, dir.x);
		if (((int)(a->home.x * 7) & 1)) side = v3scale(side, -1);
		actorMove(a, v3scale(side, speed * 0.8f), dt, floats);
	}
}

// Nahkampftreffer gegen den Spieler (einmal pro Schlag)
static int meleeHit(Actor* a, float reach, float cone, float dmg, float knock, int unblock) {
	if (a->done) return 0;
	Player* p = &g.pl;
	float d = distXZ(a->p, p->p);
	if (d > reach + 0.4f) return 0;
	if (p->p.y > a->p.y + actor_height(a) + 0.5f || p->p.y + 1.8f < a->p.y) return 0;
	if (fabsf(wrapAngle(yawTo(a->p, p->p) - a->yaw)) > cone && d > 1.0f) return 0;
	a->done = 1;
	int r = player_damage(dmg, a->p, unblock, knock);
	int big = a->type == A_STAG || a->type == A_COLOSSUS || a->type == A_QUEEN;
	if (r == 2) {
		// Pariert: der Gegner taumelt rueckwaerts und ist offen fuer einen Konter
		setSt(a, ES_PARRIED);
		a->kv = v3scale(fwdOf(a->yaw), -3.8f);
		a->recoil = 0.8f;
		fx_smoke(v3add(a->p, v3(0, 0.1f, 0)), 3, 0x7A7060, 0.45f);
	} else if (r == 1 && !big) {
		// Schlag prallt am Schild ab: Gegner verliert kurz das Gleichgewicht
		setSt(a, ES_RECOVER);
		a->recoil = 0.5f;
		a->kv = v3scale(fwdOf(a->yaw), -2.8f);
		fx_smoke(v3add(a->p, v3(0, 0.1f, 0)), 2, 0x7A7060, 0.35f);
	}
	return r;
}

// Kreis-Flaechenschaden (Stampfer, Explosion)
static void areaHit(V3 c, float r, float dmg, float knock, int unblock) {
	if (distXZ(c, g.pl.p) < r && g.pl.p.y < c.y + 2.0f) player_damage(dmg, c, unblock, knock);
}

static void dieFx(Actor* a) {
	unsigned col = a->type == A_ARCHER || a->type == A_BONE ? 0xE0D8C0 : (a->type == A_UMBRA || a->type == A_SHADE ? 0x8040FF : (a->type == A_COLOSSUS ? 0xFF7020 : 0x40FFA0));
	fx_burst(v3add(a->p, v3(0, 1.0f, 0)), isBoss(a) ? 60 : 22, col, isBoss(a) ? 6 : 3, isBoss(a) ? 0.4f : 0.2f, 1.2f, 1, -1);
}

void enemy_damage(Actor* a, float dmg, float poiseDmg, V3 from, int kind) {
	if (!a->alive || a->st == ES_DYING || a->type == A_NPC) return;
	Player* p = &g.pl;
	float rel = fabsf(wrapAngle(yawTo(a->p, from) - a->yaw));
	a->aware = 1;
	switch (a->type) {
	case A_KNIGHT:
		if (kind == 0 && poiseDmg < 40 && rel < 1.1f && (a->st == ES_CHASE || a->st == ES_IDLE)) {
			audio_play(SFX_BLOCK, 0.9f);
			fx_spark(v3add(a->p, v3(sinf(a->yaw) * 0.6f, 1.3f, cosf(a->yaw) * 0.6f)), 12, 0xFFD080, 7);
			p->kv = v3scale(v3norm(v3sub(p->p, a->p)), 3);
			p->sta -= 12; p->staDelay = 0.6f;
			a->cool = fminf(a->cool, 0.2f);
			return;
		}
		break;
	case A_QUEEN:
		if (a->barrier > 0) {
			if (kind == 2) {
				a->barrier = 0; a->aux2 = 14;
				setSt(a, ES_STAGGER); a->aux = 3.5f;
				audio_play(SFX_EXPLODE, 1.0f);
				game_msg("Die Knochenbarriere zerbricht!");
				fx_burst(v3add(a->p, v3(0, 2.0f, 0)), 30, 0xE0E0FF, 6, 0.3f, 1.0f, 1, 4);
			} else {
				audio_play(SFX_BLOCK, 0.7f);
				fx_burst(v3add(a->p, v3(0, 2.0f, 0)), 6, 0xA0C0FF, 2, 0.2f, 0.3f, 1, 0);
			}
			return;
		}
		break;
	case A_COLOSSUS:
		if (kind == 3 && a->aux > 0) {
			setSt(a, ES_STAGGER); a->aux2 = 5.0f; a->aux = 0;
			game_msg("Du reißt den Glutkern heraus!");
			audio_play(SFX_ROAR, 1.0f);
			g.cam.shake = 0.6f;
			return;
		}
		if (a->st == ES_STAGGER) dmg *= 3.0f;
		else if (a->aux > 0) dmg *= 1.6f;
		else dmg *= 0.25f;
		break;
	case A_STAG:
		if (kind == 1 && (a->st == ES_S1 || a->st == ES_S2)) {
			setSt(a, ES_STAGGER); a->aux2 = 2.6f;
			dmg *= 1.5f;
			game_msg("Ins Auge getroffen!");
			audio_play(SFX_ROAR, 0.9f);
		}
		if (a->st == ES_STAGGER) dmg *= 1.5f;
		break;
	case A_UMBRA:
		if (a->st == ES_S1 || a->st == ES_S3) return; // in der Rolle / im Schatten
		if (kind == 0 && (a->st == ES_CHASE) && rel < 1.0f && frand() < (a->phase ? 0.4f : 0.28f)) {
			// Umbra blockt und kontert sofort
			audio_play(SFX_BLOCK, 0.9f);
			fx_burst(v3add(a->p, v3(sinf(a->yaw) * 0.5f, 1.2f, cosf(a->yaw) * 0.5f)), 8, 0xC080FF, 3, 0.12f, 0.3f, 1, 6);
			setSt(a, ES_WIND); a->atk = 0; a->aux = 0.14f;
			return;
		}
		break;
	case A_WISP: dmg = 999; break;
	}
	if (kind == 4) setSt(a, ES_STAGGER);
	a->hp -= dmg;
	a->flash = 0.15f;
	audio_play(SFX_HIT, 0.8f);
	{
		unsigned col = a->type == A_ARCHER || a->type == A_BONE ? 0xE8E0C8 : (a->type == A_UMBRA || a->type == A_SHADE ? 0x9050FF : (a->type == A_COLOSSUS ? 0xFF8030 : (a->type == A_STAG ? 0x80C040 : 0x701010)));
		V3 hp = v3add(a->p, v3(0, actor_height(a) * 0.55f, 0));
		V3 toward = v3norm(v3sub(from, hp)); toward.y = 0;
		hp = v3mad(hp, toward, actor_radius(a) * 0.7f);
		int armored = a->type == A_KNIGHT || a->type == A_COLOSSUS || a->type == A_ARCHER || a->type == A_BONE;
		fx_spark(hp, isBoss(a) ? 14 : 9, armored ? 0xFFE0A0 : 0xFFF0E0, isBoss(a) ? 8 : 6);
		fx_burst(hp, 6, col, 3, 0.12f, 0.45f, a->type == A_UMBRA || a->type == A_COLOSSUS, 9);
		fx_flash(hp, isBoss(a) ? 1.4f : 0.8f, 0xFFF4E0);
		if (kind == 4 || poiseDmg >= 40) fx_ring(v3(a->p.x, a->p.y + 0.1f, a->p.z), 2.0f, 0xFFE0B0);
	}
	if (a->hp <= 0) {
		a->hp = 0;
		setSt(a, ES_DYING);
		dieFx(a);
		fx_smoke(v3add(a->p, v3(0, actor_height(a) * 0.4f, 0)), isBoss(a) ? 16 : 6, a->type == A_COLOSSUS ? 0x403020 : 0x1A1420, isBoss(a) ? 1.6f : 0.7f);
		if (GLUT[a->type]) fx_glut(a->p, GLUT[a->type] > 500 ? 18 : (3 + GLUT[a->type] / 40));
		audio_play(isBoss(a) ? SFX_ROAR : SFX_EDIE, 1.0f);
		if (GLUT[a->type]) {
			g.sv.glut += (unsigned)(GLUT[a->type] * (game_skill(SK_GLUT) ? 1.25f : 1.0f));
			fx_burst(v3add(a->p, v3(0, 1.0f, 0)), 10, 0x40FFA0, 2, 0.12f, 0.7f, 1, -3);
		}
		if (isBoss(a) && a->type != A_UMBRA) game_big("Wächter bezwungen");
		if (p->lock == (int)(a - g.act)) p->lock = -1;
		// Diener des Bosses verschwinden mit ihm
		if (isBoss(a)) for (int i = 0; i < g.nact; i++) if (g.act[i].alive && (g.act[i].type == A_BONE || g.act[i].type == A_SHADE)) { setSt(&g.act[i], ES_DYING); }
		return;
	}
	if (!isBoss(a) || a->type == A_UMBRA) {
		a->poise -= poiseDmg;
		if (a->poise <= 0 && a->st != ES_PARRIED) {
			a->poise = a->poiseMax;
			setSt(a, ES_STAGGER); a->aux2 = a->type == A_UMBRA ? 0.9f : 0.55f;
			a->kv = v3scale(v3norm(v3sub(a->p, from)), 3.5f);
		}
	}
}

// --------------------------------------------------------------------- Normale Gegner
static int leash(Actor* a, float dt) {
	// zu weit weg von zu Hause: zurueckkehren
	if (distXZ(a->p, a->home) > 32 || (a->aware && dToP(a) > 30) || g.pl.st == PS_DEAD) {
		a->aware = 0;
		if (a->st != ES_IDLE) setSt(a, ES_IDLE);
	}
	if (a->st == ES_IDLE) {
		if (distXZ(a->p, a->home) > 1.0f) { moveToward(a, a->home, 2.4f, dt, a->type == A_WISP); a->yaw = turnTo(a->yaw, yawTo(a->p, a->home), dt * 5); }
		else a->hp = fminf(a->maxhp, a->hp + a->maxhp * 0.2f * dt);
		if (dToP(a) < (a->type == A_WISP ? 11 : 13) && canSee(a) && g.pl.st != PS_DEAD) { a->aware = 1; setSt(a, ES_CHASE); }
		return 1;
	}
	return 0;
}

static void commonStates(Actor* a, float dt) {
	switch (a->st) {
	case ES_STAGGER:
		actorMove(a, v3(0, 0, 0), dt, a->type == A_WISP);
		if (a->t > (a->aux2 > 0 ? a->aux2 : 0.5f)) { setSt(a, ES_CHASE); a->aux2 = 0; a->cool = 0.3f; }
		break;
	case ES_PARRIED:
		actorMove(a, v3(0, 0, 0), dt, 0);
		if (a->t > 1.8f) { setSt(a, ES_CHASE); a->cool = 0.4f; }
		break;
	case ES_DYING:
		if (a->t > (isBoss(a) ? 2.6f : 1.1f)) a->alive = 0;
		break;
	}
}

static void husk(Actor* a, float dt) {
	int bone = a->type == A_BONE, shade = a->type == A_SHADE;
	float speed = shade ? 3.6f : (bone ? 2.9f : 2.3f);
	float dmg = shade ? 16 : (bone ? 12 : 18);
	switch (a->st) {
	case ES_CHASE: {
		face(a, 4.5f, dt);
		float d = dToP(a);
		if (d > 1.7f) moveToward(a, g.pl.p, speed, dt, 0);
		a->cool -= dt;
		if (d < 2.1f && a->cool <= 0 && fabsf(angToP(a)) < 0.5f) { setSt(a, ES_WIND); a->atk = frand() < 0.35f ? 1 : 0; }
	} break;
	case ES_WIND:
		face(a, 3.0f, dt);
		if (a->t > (a->atk == 2 ? 0.3f : (shade ? 0.38f : 0.58f))) { setSt(a, ES_ACTIVE); audio_play(SFX_SWING, 0.45f); }
		break;
	case ES_ACTIVE:
		actorMove(a, v3scale(fwdOf(a->yaw), 2.4f), dt, 0);
		meleeHit(a, 1.9f, 0.95f, dmg, 2.5f, 0);
		if (a->t > 0.18f) {
			if (a->atk == 1) { setSt(a, ES_WIND); a->atk = 2; }
			else setSt(a, ES_RECOVER);
		}
		break;
	case ES_RECOVER:
		if (a->t > 0.7f) { setSt(a, ES_CHASE); a->cool = 0.4f + frand() * 0.9f; }
		break;
	}
}

static void hound(Actor* a, float dt) {
	switch (a->st) {
	case ES_CHASE: {
		float d = dToP(a);
		face(a, 7, dt);
		a->cool -= dt;
		if (d > 5.5f) moveToward(a, g.pl.p, 5.6f, dt, 0);
		else {
			// umkreisen
			V3 to = v3norm(v3sub(g.pl.p, a->p));
			V3 side = v3(-to.z, 0, to.x);
			if (a->aux < 0) side = v3scale(side, -1);
			actorMove(a, v3add(v3scale(side, 3.8f), v3scale(to, (d - 4.2f) * 1.5f)), dt, 0);
			if (frand() < dt * 0.6f) a->aux = -a->aux;
			if (a->aux == 0) a->aux = 1;
		}
		if (a->cool <= 0 && d < 6.5f && canSee(a)) setSt(a, ES_WIND);
	} break;
	case ES_WIND:
		face(a, 8, dt);
		if (a->t > 0.45f) { setSt(a, ES_ACTIVE); a->tgt = g.pl.p; audio_play(SFX_ROAR, 0.35f); }
		break;
	case ES_ACTIVE:
		actorMove(a, v3scale(fwdOf(a->yaw), 9.5f), dt, 0);
		meleeHit(a, 1.4f, 1.3f, 13, 3, 0);
		if (a->t > 0.4f) setSt(a, ES_RECOVER);
		break;
	case ES_RECOVER:
		actorMove(a, v3scale(fwdOf(a->yaw), -2.8f), dt, 0);
		if (a->t > 0.6f) { setSt(a, ES_CHASE); a->cool = 1.0f + frand(); }
		break;
	}
}

static void archer(Actor* a, float dt) {
	switch (a->st) {
	case ES_CHASE: {
		float d = dToP(a);
		face(a, 5, dt);
		a->cool -= dt;
		int see = canSee(a);
		if (d < 6) { V3 away = v3norm(v3sub(a->p, g.pl.p)); actorMove(a, v3scale(away, 2.3f), dt, 0); }
		else if (d > 14 || !see) moveToward(a, g.pl.p, 2.4f, dt, 0);
		if (d < 2.3f && a->cool <= 0) { setSt(a, ES_WIND); a->atk = 1; }
		else if (a->cool <= 0 && see && d < 24) { setSt(a, ES_WIND); a->atk = 0; }
	} break;
	case ES_WIND:
		face(a, 4, dt);
		if (a->atk == 0 && a->t > 0.95f) {
			V3 from = v3add(a->p, v3(sinf(a->yaw) * 0.4f, 1.45f, cosf(a->yaw) * 0.4f));
			V3 to = v3add(g.pl.p, v3(0, 1.0f, 0));
			float dist = v3len(v3sub(to, from));
			to.y += dist * dist * 0.004f; // Fallkorrektur
			proj_spawn(PR_EARROW, from, v3scale(v3norm(v3sub(to, from)), 21), 15, 1);
			audio_play(SFX_BOW, 0.6f);
			setSt(a, ES_RECOVER);
		} else if (a->atk == 1 && a->t > 0.45f) { setSt(a, ES_ACTIVE); audio_play(SFX_SWING, 0.4f); }
		break;
	case ES_ACTIVE:
		meleeHit(a, 1.6f, 1.0f, 10, 2.5f, 0);
		if (a->t > 0.15f) setSt(a, ES_RECOVER);
		break;
	case ES_RECOVER:
		if (a->t > 0.55f) { setSt(a, ES_CHASE); a->cool = 1.5f + frand() * 1.2f; }
		break;
	}
}

static void knight(Actor* a, float dt) {
	static const float WIND[3] = { 0.85f, 0.7f, 0.65f }, ACT[3] = { 0.18f, 0.24f, 0.45f };
	switch (a->st) {
	case ES_CHASE: {
		float d = dToP(a);
		face(a, 3.2f, dt);
		a->cool -= dt;
		if (d > 2.3f) moveToward(a, g.pl.p, 1.8f, dt, 0);
		if (a->cool <= 0) {
			if (d < 2.9f) { setSt(a, ES_WIND); a->atk = frand() < 0.5f ? 0 : 1; }
			else if (d > 4 && d < 8 && canSee(a) && frand() < dt * 1.5f) { setSt(a, ES_WIND); a->atk = 2; }
		}
	} break;
	case ES_WIND:
		face(a, a->atk == 2 ? 4 : 2.2f, dt);
		if (a->t > WIND[a->atk]) { setSt(a, ES_ACTIVE); audio_play(SFX_HEAVY, 0.6f); }
		break;
	case ES_ACTIVE:
		if (a->atk == 2) { actorMove(a, v3scale(fwdOf(a->yaw), 8.0f), dt, 0); meleeHit(a, 1.9f, 0.8f, 32, 6, 0); }
		else {
			actorMove(a, v3scale(fwdOf(a->yaw), 1.5f), dt, 0);
			meleeHit(a, a->atk ? 2.9f : 2.6f, a->atk ? 1.5f : 0.6f, a->atk ? 30 : 38, a->atk ? 5 : 7, 0);
		}
		if (a->t > ACT[a->atk]) {
			if (a->atk == 0) { g.cam.shake = fmaxf(g.cam.shake, 0.15f); fx_burst(v3add(a->p, v3mad(v3(0, 0.1f, 0), fwdOf(a->yaw), 2.2f)), 10, 0x908070, 3, 0.25f, 0.5f, 0, 9); }
			setSt(a, ES_RECOVER);
		}
		break;
	case ES_RECOVER:
		if (a->t > 0.95f) { setSt(a, ES_CHASE); a->cool = 0.6f + frand() * 1.0f; }
		break;
	}
}

static void wisp(Actor* a, float dt) {
	switch (a->st) {
	case ES_CHASE:
		moveToward(a, g.pl.p, 2.7f, dt, 1);
		face(a, 5, dt);
		if (dToP(a) < 1.8f) { setSt(a, ES_WIND); audio_play(SFX_FUSE, 0.6f); }
		break;
	case ES_WIND:
		moveToward(a, g.pl.p, 1.2f, dt, 1);
		if (a->t > 0.85f) {
			fx_burst(v3add(a->p, v3(0, 1.4f, 0)), 20, 0x60C0FF, 5, 0.3f, 0.5f, 1, 0);
			audio_play(SFX_EXPLODE, 0.6f);
			areaHit(a->p, 2.5f, 26, 5, 0);
			a->hp = 0; setSt(a, ES_DYING); a->t = 1.0f;
		}
		break;
	}
}

// --------------------------------------------------------------------- Bosse
static void bossWake(Actor* a) {
	if (a->aware) return;
	if (dToP(a) < 15 && canSee(a)) {
		a->aware = 1; setSt(a, ES_CHASE); a->cool = 1.5f;
		audio_play(SFX_ROAR, 1.0f);
		g.cam.shake = 0.5f;
		game_big(enemy_name(a->type));
		audio_music(a->type == A_UMBRA ? MUS_FINAL : MUS_BOSS);
	}
}

static void phaseCheck(Actor* a, const char* msg) {
	if (!a->phase && a->hp < a->maxhp * 0.5f) {
		a->phase = 1;
		game_msg(msg);
		audio_play(SFX_ROAR, 1.0f);
		g.cam.shake = 0.5f;
	}
}

// Dornen / Lava aus dem Boden: Warnung an a->tgt, Ausbruch nach 0.9 s
static void eruptions(Actor* a, float dt, float period, unsigned col) {
	a->aux2 -= dt;
	if (a->aux2 <= 0 && a->tgt.y > -500) {
		// Ausbruch
		fx_burst(v3add(a->tgt, v3(0, 0.2f, 0)), 14, col, 5, 0.3f, 0.7f, 1, 9);
		fx_ring(v3add(a->tgt, v3(0, 0.08f, 0)), 2.0f, col);
		fx_smoke(v3add(a->tgt, v3(0, 0.3f, 0)), 4, a->type == A_STAG ? 0x304020 : 0x402010, 0.8f);
		a->erupt = 0.8f; a->eruptP = a->tgt; // Ausbruch sichtbar (Dornen im Renderer)
		areaHit(a->tgt, 1.7f, 24, 5, 1);
		a->tgt.y = -1000;
		a->aux2 = period;
	} else if (a->aux2 <= 0) {
		a->tgt = g.pl.p; a->aux2 = 0.9f;
	} else if (a->tgt.y > -500 && frand() < 0.6f) {
		float ang = frand() * 6.28f;
		fx_part(v3add(a->tgt, v3(cosf(ang) * 1.5f, 0.05f, sinf(ang) * 1.5f)), v3(0, 0.6f, 0), col, 0.15f, 0.4f, 1, 0);
	}
}

static void stag(Actor* a, float dt) {
	bossWake(a);
	if (!a->aware) return;
	phaseCheck(a, "Der Hirsch rast vor Schmerz. Dornen brechen aus dem Boden!");
	if (a->phase && a->st != ES_DYING) eruptions(a, dt, 3.2f, 0x60A030);
	switch (a->st) {
	case ES_CHASE: {
		float d = dToP(a);
		face(a, 2.4f, dt);
		a->cool -= dt;
		if (d > 6) moveToward(a, g.pl.p, 2.6f, dt, 0);
		if (a->cool <= 0) {
			if (d < 5) { if (frand() < 0.55f) { setSt(a, ES_WIND); a->atk = 0; } else setSt(a, ES_S3); }
			else setSt(a, ES_S1);
		}
	} break;
	case ES_WIND: // Geweihhieb
		face(a, 2, dt);
		if (a->t > 0.6f) { setSt(a, ES_ACTIVE); audio_play(SFX_HEAVY, 0.8f); }
		break;
	case ES_ACTIVE:
		actorMove(a, v3scale(fwdOf(a->yaw), 3), dt, 0);
		meleeHit(a, 4.2f, 1.1f, 32, 7, 1);
		if (a->t > 0.28f) setSt(a, ES_RECOVER);
		break;
	case ES_S1: // Anlauf: Huf scharren, Auge leuchtet
		face(a, 3.5f, dt);
		if (frand() < 0.4f) fx_part(v3add(a->p, v3(frs() * 0.8f, 0.1f, frs() * 0.8f)), v3(0, 1.5f, 0), 0x806040, 0.25f, 0.5f, 0, 2);
		if (a->t > (a->phase ? 0.7f : 0.95f)) { setSt(a, ES_S2); audio_play(SFX_ROAR, 0.8f); }
		break;
	case ES_S2: { // Ansturm
		if (a->t < 0.3f) face(a, 1.5f, dt);
		int hit = actorMove(a, v3scale(fwdOf(a->yaw), a->phase ? 12.5f : 11), dt, 0);
		meleeHit(a, 2.4f, 1.2f, 36, 10, 1);
		if (frand() < 0.5f) fx_part(v3add(a->p, v3(frs(), 0.1f, frs())), v3(0, 1, 0), 0x806040, 0.3f, 0.5f, 0, 1);
		if (hit && a->t > 0.15f) {
			g.cam.shake = 0.7f; audio_play(SFX_EXPLODE, 0.8f);
			fx_burst(v3add(a->p, v3mad(v3(0, 2, 0), fwdOf(a->yaw), 2)), 16, 0x908070, 5, 0.4f, 0.9f, 0, 9);
			fx_smoke(v3add(a->p, v3mad(v3(0, 1.5f, 0), fwdOf(a->yaw), 2.5f)), 8, 0x605548, 1.2f);
			fx_spark(v3add(a->p, v3mad(v3(0, 2, 0), fwdOf(a->yaw), 2.5f)), 14, 0xFFE0A0, 8);
			setSt(a, ES_STAGGER); a->aux2 = 2.8f;
			game_msg("Der Hirsch ist benommen!");
		} else if (a->t > 2.4f) setSt(a, ES_RECOVER);
	} break;
	case ES_S3: // Aufbaeumen und Stampfen
		if (a->t > 0.85f && !a->done) {
			a->done = 1;
			g.cam.shake = 0.6f; audio_play(SFX_EXPLODE, 0.9f);
			fx_burst(v3add(a->p, v3(0, 0.2f, 0)), 20, 0x908070, 7, 0.4f, 0.8f, 0, 8);
			fx_smoke(v3add(a->p, v3(0, 0.3f, 0)), 10, 0x605548, 1.4f);
		}
		if (a->done) {
			// Schockwelle: Ring
			float r = 1.5f + (a->t - 0.85f) * 11;
			float d = dToP(a);
			if (fabsf(d - r) < 0.8f && g.pl.onGround && a->aux < 0.5f) { if (player_damage(28, a->p, 1, 6) == 0) a->aux = 1; }
			if (r > 9) { a->aux = 0; setSt(a, ES_RECOVER); }
		}
		break;
	case ES_RECOVER:
		if (a->t > (a->phase ? 0.6f : 1.0f)) { setSt(a, ES_CHASE); a->cool = 0.6f + frand() * 0.8f; }
		break;
	}
}

static void queen(Actor* a, float dt) {
	bossWake(a);
	if (!a->aware) { a->barrier = 1; return; }
	phaseCheck(a, "\"Ihr Lebenden ... ihr seid so laut.\"");
	if (a->barrier <= 0 && a->st != ES_STAGGER) { a->aux2 -= dt; if (a->aux2 <= 0) { a->barrier = 1; audio_play(SFX_MAGIC, 0.7f); } }
	switch (a->st) {
	case ES_CHASE: {
		float d = dToP(a);
		face(a, 3, dt);
		a->cool -= dt;
		a->aux -= dt;
		// Abstand halten
		V3 to = v3norm(v3sub(g.pl.p, a->p));
		V3 side = v3(-to.z, 0, to.x);
		actorMove(a, v3add(v3scale(to, (d - 7) * 0.8f), v3scale(side, 1.2f * sinf(g.time * 0.7f))), dt, 1);
		if (a->aux <= 0) { setSt(a, ES_S3); break; }
		if (a->cool <= 0) {
			if (d < 3.4f) setSt(a, ES_S2);
			else {
				int bones = 0;
				for (int i = 0; i < g.nact; i++) if (g.act[i].alive && g.act[i].type == A_BONE) bones++;
				if (bones < 3 && frand() < 0.35f) setSt(a, ES_S1);
				else setSt(a, ES_WIND);
			}
		}
	} break;
	case ES_WIND: // Kugeln
		face(a, 4, dt);
		if (a->t > 0.8f) {
			int n = a->phase ? 5 : 3;
			for (int i = 0; i < n; i++) {
				float ang = a->yaw + (i - (n - 1) * 0.5f) * 0.35f;
				proj_spawn(PR_ORB, v3add(a->p, v3(sinf(ang) * 0.8f, 2.6f, cosf(ang) * 0.8f)), v3(sinf(ang) * 7, 0.5f, cosf(ang) * 7), 18, 1);
			}
			audio_play(SFX_MAGIC, 0.8f);
			setSt(a, ES_RECOVER);
		}
		break;
	case ES_S1: // Beschwoerung
		if (frand() < 0.6f) fx_part(v3add(a->p, v3(frs() * 2, 0.2f, frs() * 2)), v3(0, 2, 0), 0xA0C0FF, 0.2f, 0.6f, 1, 0);
		if (a->t > 1.2f) {
			for (int i = 0; i < 2; i++) {
				float ang = frand() * 6.28f;
				V3 sp = v3add(a->p, v3(cosf(ang) * 3, 0, sinf(ang) * 3));
				if (!lvl_is_floorlike(lvl_cell(lvl_cx(sp.x), lvl_cx(sp.z))->type)) sp = a->p;
				Actor* b = actor_spawn(A_BONE, sp);
				if (b) { b->aware = 1; b->st = ES_CHASE; fx_burst(v3add(sp, v3(0, 0.5f, 0)), 14, 0xE0E0FF, 3, 0.2f, 0.6f, 1, 0); }
			}
			audio_play(SFX_MAGIC, 0.8f);
			setSt(a, ES_RECOVER);
		}
		break;
	case ES_S2: // Nova
		if (frand() < 0.7f) fx_part(v3add(a->p, v3(frs() * 0.5f, 1.8f, frs() * 0.5f)), v3(frs() * 2, frs() * 2, frs() * 2), 0x80A0FF, 0.2f, 0.4f, 1, 0);
		if (a->t > 0.8f) {
			fx_burst(v3add(a->p, v3(0, 1.5f, 0)), 40, 0x80A0FF, 8, 0.35f, 0.6f, 1, 0);
			areaHit(a->p, 3.6f, 26, 8, 0);
			audio_play(SFX_EXPLODE, 0.8f);
			setSt(a, ES_RECOVER);
		}
		break;
	case ES_S3: // Teleport
		if (a->t > 0.4f && !a->done) {
			a->done = 1;
			fx_burst(v3add(a->p, v3(0, 1.5f, 0)), 16, 0x6070C0, 3, 0.3f, 0.6f, 1, 0);
			for (int tries = 0; tries < 12; tries++) {
				float ang = frand() * 6.28f, r = 4 + frand() * 6;
				V3 np = v3add(a->home, v3(cosf(ang) * r, 0, sinf(ang) * r));
				Cell* c = lvl_cell(lvl_cx(np.x), lvl_cx(np.z));
				if (c->type == C_FLOOR && distXZ(np, g.pl.p) > 4) { a->p = np; a->p.y = lvl_ground(np.x, np.z); break; }
			}
			audio_play(SFX_MAGIC, 0.6f);
		}
		if (a->t > 0.8f) { setSt(a, ES_CHASE); a->aux = (a->phase ? 4 : 6) + frand() * 3; a->cool = 0.5f; }
		break;
	case ES_STAGGER:
		break;
	case ES_RECOVER:
		if (a->t > (a->phase ? 0.7f : 1.1f)) { setSt(a, ES_CHASE); a->cool = 1.0f + frand(); }
		break;
	}
}

static void colossus(Actor* a, float dt) {
	bossWake(a);
	if (!a->aware) return;
	phaseCheck(a, "Der Koloss glüht vor Zorn. Lava bricht hervor!");
	if (a->phase && a->st != ES_DYING) eruptions(a, dt, 2.8f, 0xFF6010);
	if (a->aux > 0 && a->st != ES_STAGGER) a->aux -= dt;
	switch (a->st) {
	case ES_CHASE: {
		float d = dToP(a);
		face(a, 1.6f, dt);
		a->cool -= dt;
		if (d > 4.5f) moveToward(a, g.pl.p, 1.7f, dt, 0);
		if (a->cool <= 0) {
			if (d < 6) { setSt(a, ES_WIND); a->atk = frand() < 0.55f ? 0 : 1; }
			else if (d > 8) setSt(a, ES_S1);
		}
	} break;
	case ES_WIND:
		face(a, 1.2f, dt);
		if (a->t > (a->atk == 0 ? 1.1f : 0.9f)) { setSt(a, ES_ACTIVE); audio_play(SFX_HEAVY, 1.0f); }
		break;
	case ES_ACTIVE:
		if (a->atk == 0) {
			if (!a->done) {
				a->done = 1;
				V3 c = v3mad(a->p, fwdOf(a->yaw), 4.2f);
				areaHit(c, 3.6f, 44, 9, 1);
				g.cam.shake = 0.8f; audio_play(SFX_EXPLODE, 1.0f);
				fx_burst(v3add(c, v3(0, 0.2f, 0)), 24, 0xFF7020, 6, 0.4f, 0.8f, 1, 6);
				fx_smoke(v3add(c, v3(0, 0.4f, 0)), 12, 0x504030, 1.6f);
				fx_ring(v3add(c, v3(0, 0.1f, 0)), 4.5f, 0xFF8030);
				fx_spark(v3add(c, v3(0, 0.3f, 0)), 18, 0xFFC060, 10);
				a->aux = 3.2f; // Kern liegt frei
				game_msg("Der Glutkern glüht - jetzt der Enterhaken!");
			}
			if (a->t > 0.3f) setSt(a, ES_RECOVER);
		} else {
			meleeHit(a, 6.5f, 1.5f, 34, 8, 1);
			if (a->t > 0.35f) setSt(a, ES_RECOVER);
		}
		break;
	case ES_S1: // Feuerball werfen
		face(a, 2, dt);
		if (a->t > 0.8f) {
			V3 from = v3add(a->p, v3(sinf(a->yaw) * 1.5f, 5.0f, cosf(a->yaw) * 1.5f));
			V3 to = g.pl.p;
			float T = 1.1f;
			V3 v = v3((to.x - from.x) / T, (to.y - from.y + 0.5f * 9 * T * T) / T, (to.z - from.z) / T);
			proj_spawn(PR_FIRE, from, v, 30, 1);
			audio_play(SFX_MAGIC, 0.9f);
			setSt(a, ES_RECOVER);
		}
		break;
	case ES_STAGGER:
		if (a->aux2 <= 0) a->aux2 = 1.0f;
		break;
	case ES_RECOVER:
		if (a->t > (a->atk == 0 && a->aux > 0 ? 1.8f : 1.2f)) { setSt(a, ES_CHASE); a->cool = 0.8f + frand() * 0.8f; }
		break;
	}
}

static void umbra(Actor* a, float dt) {
	static const float WIND[3] = { 0.28f, 0.2f, 0.32f }, DMG[3] = { 22, 22, 30 };
	Player* p = &g.pl;
	bossWake(a);
	if (!a->aware) return;
	if (!a->phase && a->hp < a->maxhp * 0.5f) {
		a->phase = 1;
		game_msg("\"Du kannst mich nicht töten. Ich BIN du.\"");
		audio_play(SFX_ROAR, 1.0f); g.cam.shake = 0.5f;
		a->aux2 = 0;
	}
	// auf Angriffe des Spielers reagieren: ausweichen
	int playerSwing = (p->st == PS_ATK || p->st == PS_HEAVY) && p->t < 0.08f;
	if (playerSwing && a->st == ES_CHASE && dToP(a) < 3.5f && frand() < (a->phase ? 0.6f : 0.45f)) {
		setSt(a, ES_S1);
		float side = frand() < 0.5f ? 1.3f : -1.3f;
		a->aux = a->yaw + PI + side * 0.5f; // Richtung: zurueck und seitlich
		audio_play(SFX_ROLL, 0.6f);
	}
	if (a->phase && a->st != ES_DYING) {
		a->aux2 += dt;
		if (a->aux2 > 18) {
			a->aux2 = 0;
			for (int i = 0; i < 2; i++) {
				float ang = frand() * 6.28f;
				V3 sp = v3add(a->p, v3(cosf(ang) * 2.5f, 0, sinf(ang) * 2.5f));
				if (!lvl_is_floorlike(lvl_cell(lvl_cx(sp.x), lvl_cx(sp.z))->type)) sp = a->p;
				Actor* s = actor_spawn(A_SHADE, sp);
				if (s) { s->aware = 1; s->st = ES_CHASE; }
			}
			fx_burst(v3add(a->p, v3(0, 1, 0)), 20, 0x8040FF, 4, 0.3f, 0.7f, 1, 0);
			audio_play(SFX_MAGIC, 0.8f);
		}
	}
	switch (a->st) {
	case ES_CHASE: {
		float d = dToP(a);
		face(a, 7, dt);
		a->cool -= dt;
		V3 to = v3norm(v3sub(p->p, a->p));
		V3 side = v3(-to.z, 0, to.x);
		float dir = sinf(g.time * 0.9f + a->home.x) > 0 ? 1 : -1;
		actorMove(a, v3add(v3scale(side, 2.6f * dir), v3scale(to, (d - 3.2f) * 2.2f)), dt, 0);
		if (a->cool <= 0) {
			if (d < 3.0f) { setSt(a, ES_WIND); a->atk = 0; a->aux = WIND[0]; }
			else if (d > 6 && frand() < 0.5f) setSt(a, ES_S2);
			else if (a->phase && frand() < 0.4f) setSt(a, ES_S3);
			else { a->cool = 0.3f; }
		}
	} break;
	case ES_WIND:
		face(a, 9, dt);
		if (a->t < 0.1f) actorMove(a, v3scale(fwdOf(a->yaw), 4), dt, 0);
		if (a->t > a->aux) { setSt(a, ES_ACTIVE); audio_play(SFX_SWING, 0.7f); }
		break;
	case ES_ACTIVE:
		actorMove(a, v3scale(fwdOf(a->yaw), 3.0f), dt, 0);
		meleeHit(a, 2.1f, 1.1f, DMG[a->atk] * (a->phase ? 1.15f : 1), 3, 0);
		if (a->t > 0.14f) {
			int maxc = a->phase ? 3 : 2;
			if (a->atk + 1 < maxc && dToP(a) < 3.5f) { int n = a->atk + 1; setSt(a, ES_WIND); a->atk = n; a->aux = WIND[n]; }
			else setSt(a, ES_RECOVER);
		}
		break;
	case ES_S1: { // Ausweichrolle
		V3 d = v3(sinf(a->aux), 0, cosf(a->aux));
		actorMove(a, v3scale(d, a->t < 0.35f ? 7.5f : 2), dt, 0);
		if (a->t > 0.5f) { setSt(a, ES_CHASE); a->cool = frand() < 0.6f ? 0 : 0.4f; }
	} break;
	case ES_S2: // Schattenwelle
		face(a, 6, dt);
		if (a->t > 0.6f) {
			V3 from = v3add(a->p, v3(sinf(a->yaw) * 0.8f, 0.6f, cosf(a->yaw) * 0.8f));
			int n = a->phase ? 3 : 1;
			for (int i = 0; i < n; i++) {
				float ang = a->yaw + (i - (n - 1) * 0.5f) * 0.3f;
				proj_spawn(PR_WAVE, from, v3(sinf(ang) * 12, 0, cosf(ang) * 12), 24, 1);
			}
			audio_play(SFX_MAGIC, 0.8f);
			setSt(a, ES_RECOVER);
		}
		break;
	case ES_S3: // in den Schatten tauchen, hinter dem Spieler auftauchen
		if (a->t > 0.35f && !a->done) {
			a->done = 1;
			fx_burst(v3add(a->p, v3(0, 1, 0)), 16, 0x401060, 3, 0.35f, 0.6f, 0, 0);
			V3 behind = v3sub(p->p, v3scale(fwdOf(p->yaw), 2.0f));
			if (lvl_is_floorlike(lvl_cell(lvl_cx(behind.x), lvl_cx(behind.z))->type)) { a->p = behind; a->p.y = lvl_ground(behind.x, behind.z); }
			a->yaw = yawTo(a->p, p->p);
			fx_burst(v3add(a->p, v3(0, 1, 0)), 16, 0x8040FF, 3, 0.3f, 0.6f, 1, 0);
		}
		if (a->t > 0.55f) { setSt(a, ES_WIND); a->atk = 2; a->aux = 0.22f; }
		break;
	case ES_RECOVER:
		if (a->t > (a->phase ? 0.4f : 0.6f)) { setSt(a, ES_CHASE); a->cool = 0.3f + frand() * 0.6f; }
		break;
	}
}

static void npc(Actor* a, float dt) {
	if (dToP(a) < 5) face(a, 3, dt);
	else a->yaw = turnTo(a->yaw, 0, dt);
}

void enemy_update(Actor* a, float dt) {
	a->t += dt;
	if (a->erupt > 0) a->erupt -= dt;
	if (a->recoil > 0) a->recoil -= dt;
	if (a->flash > 0) a->flash -= dt;
	if (a->type == A_NPC) { npc(a, dt); return; }
	if (a->st == ES_STAGGER || a->st == ES_PARRIED || a->st == ES_DYING) {
		commonStates(a, dt);
		if (a->type == A_COLOSSUS && a->st == ES_STAGGER && a->t > 5) setSt(a, ES_RECOVER);
		if (a->type == A_QUEEN && a->st == ES_STAGGER && a->t > 3.5f) { setSt(a, ES_S3); a->aux2 = 14; }
		if (a->st == ES_DYING && a->type == A_UMBRA && frand() < 0.8f) fx_part(v3add(a->p, v3(frs() * 0.5f, frand() * 1.8f, frs() * 0.5f)), v3(0, 1.5f, 0), 0x8040FF, 0.25f, 0.8f, 1, 0);
		return;
	}
	if (!isBoss(a) && a->type != A_BONE && a->type != A_SHADE && leash(a, dt)) return;
	if ((a->type == A_BONE || a->type == A_SHADE) && a->st == ES_IDLE) setSt(a, ES_CHASE);
	switch (a->type) {
	case A_HUSK: case A_BONE: case A_SHADE: husk(a, dt); break;
	case A_HOUND: hound(a, dt); break;
	case A_ARCHER: archer(a, dt); break;
	case A_KNIGHT: knight(a, dt); break;
	case A_WISP: wisp(a, dt); break;
	case A_STAG: stag(a, dt); break;
	case A_QUEEN: queen(a, dt); break;
	case A_COLOSSUS: colossus(a, dt); break;
	case A_UMBRA: umbra(a, dt); break;
	}
}
