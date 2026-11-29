// Spieler: Bewegung, Ausweichrolle, Kombos, Aufladeschlag, Schild/Parade, Gegenstaende
#include "game.h"
#include "audio.h"
#include <string.h>

static float s_aHeld, s_flick;
static unsigned s_r2 = 99;
static float frs2(void) { s_r2 = s_r2 * 1664525u + 1013904223u; return ((s_r2 >> 8) & 0xFFFF) / 32767.5f - 1; }
static int s_aUsed, s_aTap, s_sprintOK = 1; // A: kurz = Rolle, halten = Rennen
static int s_objHitDone;

static const SwordDef* sword(void) { return &g_swords[g.sv.curSword < NUM_SWORDS ? g.sv.curSword : 0]; }
static const ShieldDef* shield(void) { return &g_shields[g.sv.curShield < NUM_SHIELDS ? g.sv.curShield : 0]; }
float player_damage_out(void) { return (16 + g.sv.str * 3.2f) * sword()->dmg * (game_skill(SK_SHARP) ? 1.1f : 1.0f); }
static float spinCharge(void) { return game_skill(SK_QUICKSPIN) ? 0.26f : 0.42f; }

static const float W_UP[3] = { 0.15f, 0.13f, 0.2f }, W_ACT[3] = { 0.12f, 0.12f, 0.15f }, W_TOT[3] = { 0.5f, 0.48f, 0.66f };

int player_damage(float dmg, V3 from, int unblockable, float knock) {
	Player* p = &g.pl;
	if (p->st == PS_DEAD || p->st == PS_RIPOSTE || p->st == PS_FALL) return 3;
	if (p->iframe > 0 || p->st == PS_HOOKFLY) return 3;
	float rel = fabsf(wrapAngle(yawTo(p->p, from) - p->yaw));
	int front = rel < 1.15f;
	if (!unblockable && front && p->parryT > 0) {
		audio_play(SFX_PARRY, 1.0f);
		V3 sp = v3add(p->p, v3(sinf(p->yaw) * 0.6f, 1.2f, cosf(p->yaw) * 0.6f));
		fx_spark(sp, 22, 0xFFF0C0, 9);
		fx_flash(sp, 2.2f, 0xFFF8E0);
		fx_ring(v3add(p->p, v3(0, 0.1f, 0)), 2.6f, 0xFFE8B0);
		g.hitstop = 0.12f;
		return 2;
	}
	if (front && p->blocking && p->st == PS_MOVE) {
		float cost = dmg * (unblockable ? 1.45f : 1.0f) * shield()->blockCost * (game_skill(SK_GUARD) ? 0.8f : 1.0f);
		if (p->sta >= cost) {
			p->sta -= cost; p->staDelay = 0.6f;
			if (unblockable) p->hp -= dmg * 0.3f;
			audio_play(SFX_BLOCK, 0.9f);
			fx_spark(v3add(p->p, v3(sinf(p->yaw) * 0.55f, 1.1f, cosf(p->yaw) * 0.55f)), 12, 0xFFD080, 7);
			fx_flash(v3add(p->p, v3(sinf(p->yaw) * 0.55f, 1.1f, cosf(p->yaw) * 0.55f)), 0.9f, 0xFFE8C0);
			V3 away = v3norm(v3(p->p.x - from.x, 0, p->p.z - from.z));
			p->kv = v3scale(away, knock * 0.6f);
			if (p->hp > 0) return 1;
		} else {
			p->sta = 0; p->staDelay = 1.0f;
			dmg *= 0.6f;
			// Deckung gebrochen: Schild wird zur Seite geschlagen (Funken statt Text)
			fx_spark(v3add(p->p, v3(sinf(p->yaw) * 0.5f, 1.1f, cosf(p->yaw) * 0.5f)), 18, 0xFFC080, 8);
			fx_ring(v3add(p->p, v3(0, 0.1f, 0)), 1.6f, 0xFFB070);
		}
	}
	p->hp -= dmg;
	p->flash = 0.25f;
	if (p->hp <= 0 && game_skill(SK_LASTWILL) && !p->lastWillUsed) {
		p->hp = 1; p->lastWillUsed = 1; p->iframe = 1.2f;
		fx_flash(v3add(p->p, v3(0, 1.0f, 0)), 2.5f, 0xFFF0C0);
		fx_ring(v3add(p->p, v3(0, 0.1f, 0)), 3.0f, 0xFFE0A0);
		lumi_say("Kael! Nicht aufgeben ... ich halte dich!");
	}
	g.cam.shake = fmaxf(g.cam.shake, 0.25f + dmg / 120);
	g.hitstop = 0.06f;
	V3 away = v3norm(v3(p->p.x - from.x, 0, p->p.z - from.z));
	p->kv = v3scale(away, knock);
	fx_burst(v3add(p->p, v3(0, 1.2f, 0)), 8, 0x902020, 3, 0.15f, 0.5f, 0, 9);
	fx_spark(v3add(p->p, v3(0, 1.1f, 0)), 8, 0xFF8070, 6);
	if (p->hp <= 0) {
		p->hp = 0; p->st = PS_DEAD; p->t = 0; p->lock = -1;
		audio_play(SFX_DIE, 1.0f);
		audio_play(SFX_V_DIE, 0.9f);
		g.sv.deaths++;
		g.sv.dropMap = g.sv.map; g.sv.dropAmt = g.sv.glut;
		V3 dp = p->onGround ? p->p : p->safe;
		g.sv.dropX = dp.x; g.sv.dropY = lvl_ground(dp.x, dp.z); g.sv.dropZ = dp.z;
		g.sv.glut = 0;
		g.ui = UI_DEAD;
		return 0;
	}
	audio_play(SFX_HURT, 0.9f);
	audio_play(SFX_V_HURT, 0.85f);
	p->st = knock > 5 ? PS_KNOCK : PS_HURT; p->t = 0; p->combo = 0;
	p->iframe = knock > 5 ? 0.9f : 0.25f;
	return 0;
}

float actor_radius(const Actor* a) {
	switch (a->type) {
	case A_COLOSSUS: return 2.0f;
	case A_STAG: return 1.5f;
	case A_QUEEN: return 0.8f;
	case A_KNIGHT: return 0.6f;
	default: return 0.45f;
	}
}
float actor_height(const Actor* a) {
	switch (a->type) {
	case A_COLOSSUS: return 6.0f;
	case A_STAG: return 3.0f;
	case A_QUEEN: return 2.8f;
	case A_KNIGHT: return 2.2f;
	case A_HOUND: return 0.9f;
	default: return 1.8f;
	}
}

static int validTarget(int i) {
	if (i < 0) return 0;
	Actor* a = &g.act[i];
	return a->alive && a->type != A_NPC && a->st != ES_DYING && distXZ(a->p, g.pl.p) < 24;
}

static int findLock(float pref) {
	Player* p = &g.pl;
	int best = -1; float bs = 1e9f;
	for (int i = 0; i < g.nact; i++) {
		if (!validTarget(i) || i == p->lock) continue;
		Actor* a = &g.act[i];
		float d = distXZ(a->p, p->p);
		if (d > 18) continue;
		float ang = wrapAngle(yawTo(g.cam.eye, a->p) - g.cam.yaw);
		if (fabsf(ang) > 1.2f) continue;
		if (pref != 0 && ang * pref > 0) continue; // nur auf einer Seite
		if (lvl_raycast(v3add(p->p, v3(0, 1.4f, 0)), v3add(a->p, v3(0, 1.0f, 0)), NULL)) continue;
		float sc = d + fabsf(ang) * 8 + (a->type >= A_STAG && a->type <= A_UMBRA ? -6 : 0);
		if (sc < bs) { bs = sc; best = i; }
	}
	return best;
}

static void swingHits(float reach, float cone, float dmg, float poiseDmg) {
	Player* p = &g.pl;
	reach *= sword()->reach; poiseDmg *= sword()->poise;
	for (int i = 0; i < g.nact; i++) {
		Actor* a = &g.act[i];
		if (!a->alive || a->type == A_NPC || a->hitId == p->hitId || a->st == ES_DYING) continue;
		float rad = actor_radius(a);
		float d = distXZ(a->p, p->p);
		if (d > reach + rad) continue;
		if (a->p.y > p->p.y + 2.5f || a->p.y + actor_height(a) < p->p.y) continue;
		float ang = fabsf(wrapAngle(yawTo(p->p, a->p) - p->yaw));
		if (cone < PI && ang > cone && d > rad + 0.4f) continue;
		a->hitId = p->hitId;
		enemy_damage(a, dmg, poiseDmg, p->p, 0);
		g.hitstop = fmaxf(g.hitstop, 0.05f);
	}
	if (!s_objHitDone) {
		s_objHitDone = 1;
		V3 c = v3add(p->p, v3(sinf(p->yaw) * 1.3f, 1.0f, cosf(p->yaw) * 1.3f));
		game_hit_objects(c, cone >= PI ? 2.2f : 1.1f, 0);
	}
}

static void startAttack(int combo) {
	Player* p = &g.pl;
	p->st = PS_ATK; p->t = 0; p->combo = combo; p->buffered = 0; p->rollAtk = 0;
	p->sta -= 14; p->staDelay = 0.55f;
	// Kampfschrei (nicht bei jedem Hieb, sonst nervt es)
	{ static unsigned r = 7; r = r * 1103515245u + 12345u; int k = (r >> 16) % 10;
	  if (combo == 2) audio_play(SFX_V_ATK3, 0.85f);
	  else if (k < 7) audio_play(k < 4 ? SFX_V_ATK1 : SFX_V_ATK2, 0.75f); }
	if (p->lock >= 0) p->yaw = yawTo(p->p, g.act[p->lock].p);
}

static void startRoll(V3 dir) {
	Player* p = &g.pl;
	int kind = RK_ROLL;
	if (p->lock >= 0 && v3len(dir) >= 0.3f) {
		// anvisiert: Richtung relativ zum Ziel entscheidet (vorn: Sprung, hinten: Salto, seitlich: Rolle)
		V3 to = v3sub(g.act[p->lock].p, p->p); to.y = 0;
		if (v3len(to) > 0.01f) {
			to = v3norm(to);
			V3 d = v3norm(dir);
			float fw = v3dot(d, to), sd = d.z * to.x - d.x * to.z; // sd > 0: nach rechts
			kind = fw > 0.7f ? RK_HOP : (fw < -0.7f ? RK_FLIP : (sd > 0 ? RK_RIGHT : RK_LEFT));
		}
	}
	if (v3len(dir) < 0.2f) dir = v3(sinf(p->yaw), 0, cosf(p->yaw));
	dir = v3norm(dir);
	p->st = PS_ROLL; p->t = 0; p->rollKind = kind;
	p->kv = v3(0, 0, 0);
	p->aimYaw = atan2f(dir.x, dir.z); // Bewegungsrichtung
	if (kind == RK_ROLL) p->yaw = p->aimYaw; // anvisiert bleibt der Blick beim Ziel
	p->sta -= game_skill(SK_DODGE) ? 12 : 18; p->staDelay = 0.55f;
	if (kind == RK_HOP || kind == RK_FLIP) {
		audio_play(SFX_SWING, 0.35f);
		audio_play(SFX_V_ROLL, 0.65f);
	} else {
		audio_play(SFX_ROLL, 0.6f);
		static int k; if ((++k & 1) == 0) audio_play(SFX_V_ROLL, 0.6f);
	}
}

static int riposteCandidate(void) {
	Player* p = &g.pl;
	for (int i = 0; i < g.nact; i++) {
		Actor* a = &g.act[i];
		if (!a->alive || a->st != ES_PARRIED) continue;
		if (distXZ(a->p, p->p) > 2.8f + actor_radius(a)) continue;
		if (fabsf(wrapAngle(yawTo(p->p, a->p) - p->yaw)) > 1.0f) continue;
		return i;
	}
	return -1;
}

static void useItem(void) {
	Player* p = &g.pl;
	int it = g.sv.curItem;
	if (!game_has(it)) { game_msg("Kein Gegenstand ausgerüstet"); return; }
	if (it == IT_BOW) {
		if (g.sv.arrows == 0) { game_msg("Keine Pfeile"); audio_play(SFX_CLICK, 0.4f); return; }
		p->st = PS_BOW; p->t = 0; p->draw = 0;
		p->aimYaw = p->lock >= 0 ? yawTo(p->p, g.act[p->lock].p) : g.cam.yaw;
		p->aimPitch = 0.05f;
		audio_play(SFX_BOW, 0.4f);
	} else if (it == IT_BOMB) {
		if (g.sv.bombs == 0) { game_msg("Keine Bomben"); audio_play(SFX_CLICK, 0.4f); return; }
		p->st = PS_THROW; p->t = 0;
		if (p->lock >= 0) p->yaw = yawTo(p->p, g.act[p->lock].p);
	} else if (it == IT_HOOK) {
		p->st = PS_HOOKSHOT; p->t = 0;
		V3 from = v3add(p->p, v3(0, 1.3f, 0));
		int oi, ai;
		float yaw = p->lock >= 0 ? yawTo(p->p, g.act[p->lock].p) : p->yaw;
		if (game_hook_target(from, yaw, &p->hookTgt, &oi, &ai)) { p->hookObj = oi >= 0 ? oi : -(ai + 2); p->yaw = yawTo(p->p, p->hookTgt); }
		else { p->hookObj = -1; p->hookTgt = v3add(from, v3(sinf(yaw) * 14, 0, cosf(yaw) * 14)); }
		p->hookP = from;
		p->aimPitch = 1; // ausfahrend
		audio_play(SFX_HOOK, 0.8f);
	}
}

static V3 aimAssist(V3 from, float yaw, float pitch) {
	V3 dir = v3(sinf(yaw) * cosf(pitch), sinf(pitch), cosf(yaw) * cosf(pitch));
	float best = 0.13f; V3 res = dir;
	for (int i = 0; i < g.nob; i++) {
		Obj* o = &g.ob[i];
		if (!o->alive || (o->type != O_EYE && o->type != O_CRYSTAL)) continue;
		V3 t = v3add(o->p, v3(0, o->type == O_EYE ? 2.95f : 1.0f, 0));
		V3 d = v3sub(t, from); float l = v3len(d);
		if (l > 34) continue;
		d = v3scale(d, 1 / l);
		float ang = acosf(clampf(v3dot(d, dir), -1, 1)) * 0.08f; // Schalter: grosszuegig und bevorzugt
		if (ang < best) { best = ang; res = d; }
	}
	for (int i = 0; i < g.nact; i++) {
		Actor* a = &g.act[i];
		if (!a->alive || a->type == A_NPC) continue;
		V3 t = v3add(a->p, v3(0, actor_height(a) * (a->type == A_STAG ? 0.75f : 0.55f), 0));
		V3 d = v3sub(t, from); float l = v3len(d);
		if (l > 34) continue;
		d = v3scale(d, 1 / l);
		float ang = acosf(clampf(v3dot(d, dir), -1, 1));
		if (ang < best) { best = ang; res = d; }
	}
	return res;
}

static void hazardCheck(void) {
	Player* p = &g.pl;
	int cx = lvl_cx(p->p.x), cz = lvl_cx(p->p.z);
	Cell* c = lvl_cell(cx, cz);
	int fall = 0;
	if (c->type == C_PIT && p->p.y < c->lvl * LVLH - 2.5f) fall = 1;
	if ((c->type == C_WATER || c->type == C_LAVA) && p->p.y <= lvl_ground(p->p.x, p->p.z) + 0.05f) {
		fall = c->type == C_WATER ? 2 : 3;
		fx_burst(p->p, 18, c->type == C_WATER ? 0x90B0C0 : 0xFF7020, 4, 0.25f, 0.6f, c->type == C_LAVA, 10);
	}
	if (fall) {
		p->st = PS_FALL; p->t = 0; p->aimYaw = (float)fall;
		audio_play(fall == 3 ? SFX_HURT : SFX_ROLL, 0.8f);
	}
}

void player_update(float dt, const Input* in) {
	Player* p = &g.pl;
	float maxSta = game_max_sta();
	float tdt = dt * ((p->st == PS_ATK || p->st == PS_HEAVY || p->st == PS_SPIN) ? sword()->speed : 1.0f);
	p->t += tdt;
	if (p->iframe > 0) p->iframe -= dt;
	if (p->parryT > 0) p->parryT -= dt;
	if (p->flash > 0) p->flash -= dt;
	if (p->staDelay > 0) p->staDelay -= dt;
	// A kurz antippen = Rolle (beim Loslassen), A halten = Rennen
	s_aTap = 0;
	if (in->down & IN_A) { s_aHeld = 0; s_aUsed = 0; }
	if (in->held & IN_A) s_aHeld += dt;
	else {
		if (s_aHeld > 0 && s_aHeld < 0.25f && !s_aUsed) s_aTap = 1;
		s_aHeld = 0;
	}

	if (p->st == PS_DEAD) { p->kv = v3scale(p->kv, 0.9f); return; }

	// Ausdauer
	int busy = p->st == PS_ATK || p->st == PS_ROLL || p->st == PS_SPIN || p->st == PS_HEAVY || p->st == PS_CHARGE;
	if (p->staDelay <= 0 && !busy && !p->sprint) p->sta = fminf(maxSta, p->sta + (p->blocking ? 18 : 55) * (game_skill(SK_BREATH) ? 1.25f : 1.0f) * dt);
	if (p->sta < -20) p->sta = -20;

	// Bewegungsrichtung relativ zur Kamera
	float cy = g.cam.yaw;
	V3 fwd = v3(sinf(cy), 0, cosf(cy)), right = v3(-cosf(cy), 0, sinf(cy));
	V3 mv = v3add(v3scale(fwd, in->my), v3scale(right, in->mx));
	float mag = fminf(1, v3len(mv));
	if (mag > 0.01f) mv = v3scale(v3norm(mv), mag);

	// Anvisieren
	if (p->lock >= 0 && !validTarget(p->lock)) p->lock = -1;
	if (in->down & IN_L) {
		if (p->lock >= 0) p->lock = -1;
		else {
			p->lock = findLock(0);
			if (p->lock < 0) { g.cam.yaw = p->yaw; g.cam.pitch = 0.3f; }
			else audio_play(SFX_CLICK, 0.5f);
		}
	}
	if (p->lock >= 0 && p->st != PS_BOW) {
		if (fabsf(in->cx) > 0.7f && s_flick <= 0) {
			int n = findLock(in->cx > 0 ? -1 : 1);
			if (n >= 0) { p->lock = n; audio_play(SFX_CLICK, 0.4f); }
			s_flick = 1;
		}
		if (fabsf(in->cx) < 0.3f) s_flick = 0;
	}
	// Gegenstand wechseln
	if (in->down & IN_ZL) {
		for (int k = 1; k <= IT_COUNT; k++) {
			int it = (g.sv.curItem + k) % IT_COUNT;
			if (game_has(it)) { if (it != g.sv.curItem) { g.sv.curItem = it; game_msg(game_item_name(it)); audio_play(SFX_CLICK, 0.5f); } break; }
		}
	}

	if (game_skill(SK_REGEN) && p->st == PS_MOVE && p->hp > 0 && p->hp < game_max_hp()) {
		int foe = 0;
		for (int i = 0; i < g.nact && !foe; i++) { Actor* a = &g.act[i]; if (a->alive && a->type != A_NPC && a->aware && distXZ(a->p, p->p) < 15) foe = 1; }
		if (!foe) {
			p->hp = fminf(game_max_hp(), p->hp + 2.5f * dt);
			p->regenT += dt;
			if (p->regenT > 0.3f) { p->regenT = 0; fx_part(v3add(p->p, v3(frs2() * 0.4f, 0.6f + frs2() * 0.3f, frs2() * 0.4f)), v3(0, 0.8f, 0), 0x80FFC0, 0.07f, 0.8f, 1, -0.2f); }
		}
	}
	V3 vel = v3(0, 0, 0);
	p->sprint = 0;
	if (p->st != PS_MOVE) p->blocking = 0;
	switch (p->st) {
	case PS_MOVE: {
		p->blocking = (in->held & IN_R) != 0;
		if (in->down & IN_R) p->parryT = shield()->parry + (game_skill(SK_PARRY) ? 0.08f : 0);
		if (p->sta <= 0) s_sprintOK = 0;
		if (p->sta > game_max_sta() * 0.3f || !(in->held & IN_A)) s_sprintOK = 1;
		int canSprint = s_aHeld >= 0.25f && !s_aUsed && mag > 0.3f && p->sta > 0 && s_sprintOK && !p->blocking;
		p->sprint = canSprint;
		float speed = (p->blocking ? 1.9f * shield()->moveMul : (canSprint ? 6.8f : 4.4f)) * mag;
		if (g.ui == UI_DIALOG) speed = 0;
		if (mag > 0.1f) {
			if (p->lock >= 0 && !canSprint) p->yaw = turnTo(p->yaw, yawTo(p->p, g.act[p->lock].p), dt * 12);
			else p->yaw = turnTo(p->yaw, atan2f(mv.x, mv.z), dt * 13);
			vel = v3scale(v3norm(mv), speed);
			p->walkPh += dt * speed * 2.1f;
			if (game_try_push(mv, dt)) vel = v3scale(vel, 0.2f);
		} else if (p->lock >= 0) p->yaw = turnTo(p->yaw, yawTo(p->p, g.act[p->lock].p), dt * 10);
		if (canSprint) { p->sta -= 14 * dt; p->staDelay = 0.3f; }
		if ((in->down & IN_A) && g.interact >= 0) { game_do_interact(); s_aUsed = 1; }
		else if (s_aTap && p->sta > 0) startRoll(mv);
		else if (in->down & IN_B) {
			int r = riposteCandidate();
			if (r >= 0) {
				p->st = PS_RIPOSTE; p->t = 0; p->riposte = r; p->yaw = yawTo(p->p, g.act[r].p);
				g.act[r].st = ES_PARRIED; g.act[r].t = 0;
			} else if (p->sta > 0) startAttack(0);
		} else if ((in->down & IN_ZR) && p->sta > 0) {
			p->st = PS_HEAVY; p->t = 0; p->sta -= 28; p->staDelay = 0.7f;
			audio_play(SFX_V_HEAVY, 0.85f);
			if (p->lock >= 0) p->yaw = yawTo(p->p, g.act[p->lock].p);
		} else if (in->down & IN_X) {
			if (g.sv.flasks > 0) { p->st = PS_DRINK; p->t = 0; }
			else { game_msg("Keine Tränen mehr. Ruhe an einem Lichtschrein."); audio_play(SFX_CLICK, 0.4f); }
		} else if (in->down & IN_Y) useItem();
	} break;
	case PS_ROLL: {
		int k = p->rollKind;
		// Dauer, Tempo und Unverwundbarkeit je Bewegung (Sprung/Salto: Absprung, Flug, Landung)
		float T, sp, i0, i1, t = p->t;
		if (k == RK_HOP) { T = 0.55f; sp = t < 0.08f ? 1.5f : (t < 0.42f ? 7.2f : 1.0f); i0 = 0.08f; i1 = 0.36f; }
		else if (k == RK_FLIP) { T = 0.62f; sp = t < 0.08f ? 0.8f : (t < 0.46f ? 6.2f : 0.8f); i0 = 0.06f; i1 = 0.4f; }
		else if (k == RK_ROLL) { T = 0.58f; sp = t < 0.4f ? 7.4f : 2.4f; i0 = 0.03f; i1 = 0.4f; }
		else { T = 0.55f; sp = t < 0.38f ? 6.8f : 2.0f; i0 = 0.03f; i1 = 0.38f; }
		if (game_skill(SK_DODGE)) i1 += 0.07f;
		V3 d = v3(sinf(p->aimYaw), 0, cosf(p->aimYaw));
		vel = v3scale(d, sp);
		p->iframe = (t > i0 && t < i1) ? 0.02f : p->iframe;
		if (k != RK_ROLL && p->lock >= 0) p->yaw = turnTo(p->yaw, yawTo(p->p, g.act[p->lock].p), dt * 12);
		if (k == RK_HOP || k == RK_FLIP) {
			// Staub beim Absprung, Staub und Schritt bei der Landung
			float tl = k == RK_HOP ? 0.42f : 0.46f;
			unsigned dc = g_lv.th->outdoor ? 0x8A7A60 : (g_lv.id == MAP_ASH ? 0x3A3030 : 0x6A6870);
			if (t - dt < 0.08f && t >= 0.08f) fx_smoke(v3add(p->p, v3(0, 0.08f, 0)), 3, dc, 0.35f);
			if (t - dt < tl && t >= tl) { fx_smoke(v3add(p->p, v3(0, 0.08f, 0)), 5, dc, 0.45f); audio_play(SFX_STEP, 0.7f); }
		}
		if (in->down & IN_B) p->buffered = 1;
		if (p->t >= T) {
			p->st = PS_MOVE; p->t = 0;
			if (p->buffered && p->sta > 0) { startAttack(0); p->rollAtk = game_skill(SK_ROLLATK); }
		}
	} break;
	case PS_ATK: {
		int c = p->combo;
		float w = W_UP[c], a = W_ACT[c], T = W_TOT[c];
		if (p->lock >= 0 && p->t < w) p->yaw = turnTo(p->yaw, yawTo(p->p, g.act[p->lock].p), dt * 14);
		else if (p->t < w && mag > 0.2f) p->yaw = turnTo(p->yaw, atan2f(mv.x, mv.z), dt * 10);
		if (p->t < w + a) vel = v3scale(v3(sinf(p->yaw), 0, cosf(p->yaw)), p->rollAtk ? 6.5f : (c == 2 ? 3.4f : 2.4f));
		if (p->t - tdt < w && p->t >= w) { p->hitId++; s_objHitDone = 0; audio_play(SFX_SWING, 0.6f); }
		if (c == 0 && p->t > 0.13f && p->t < w && (in->held & IN_B) && p->t - tdt <= 0.13f) { p->st = PS_CHARGE; p->t = 0; break; }
		if (p->t >= w && p->t < w + a) {
			float dmg = player_damage_out() * (c == 2 ? 1.3f : 1.0f) * (p->rollAtk ? 1.6f : 1.0f);
			swingHits(2.0f, 1.25f, dmg, c == 2 ? 22 : 15);
		}
		if ((in->down & IN_B) && p->t > 0.12f) p->buffered = 1;
		if (p->t > w + a && (in->down & IN_A) && p->sta > 0) { startRoll(mv); s_aUsed = 1; break; }
		if (p->t >= T * 0.72f && p->buffered && c < 2 && p->sta > 0) { startAttack(c + 1); break; }
		if (p->t >= T) { p->st = PS_MOVE; p->t = 0; p->combo = 0; }
	} break;
	case PS_CHARGE: {
		p->charge = p->t;
		if (p->t > spinCharge() + 0.03f && ((int)(p->t * 20) & 1)) fx_part(p->tip, v3(0, 0.5f, 0), 0xA0D0FF, 0.15f, 0.3f, 1, 0);
		if (!(in->held & IN_B) || p->t > 1.4f) {
			if (p->t >= spinCharge()) {
				p->st = PS_SPIN; p->t = 0; p->sta -= 22; p->staDelay = 0.8f; p->hitId++; s_objHitDone = 0; audio_play(SFX_HEAVY, 0.8f); audio_play(SFX_V_SPIN, 0.9f);
				if (game_skill(SK_BEAM) && p->hp >= game_max_hp() - 0.5f) {
					V3 f = v3(sinf(p->yaw), 0, cosf(p->yaw));
					proj_spawn(PR_BEAM, v3add(v3mad(p->p, f, 0.8f), v3(0, 1.0f, 0)), v3scale(f, 18), player_damage_out() * 1.2f, 0);
					audio_play(SFX_MAGIC, 0.8f);
				}
			}
			else { p->st = PS_ATK; p->combo = 0; p->t = W_UP[0] - 0.01f; }
		}
		if (mag > 0.1f) { p->yaw = turnTo(p->yaw, atan2f(mv.x, mv.z), dt * 6); vel = v3scale(mv, 1.2f); }
	} break;
	case PS_SPIN: {
		float T = 0.62f;
		if (p->t > 0.06f && p->t < 0.42f) {
			p->yaw = wrapAngle(p->yaw + dt * (2 * PI / 0.36f));
			swingHits(2.6f, 4, player_damage_out() * 1.9f, 40);
		}
		if (p->t >= T) { p->st = PS_MOVE; p->t = 0; }
	} break;
	case PS_HEAVY: {
		float w = 0.42f, a = 0.14f, T = 0.95f;
		if (p->lock >= 0 && p->t < w) p->yaw = turnTo(p->yaw, yawTo(p->p, g.act[p->lock].p), dt * 10);
		if (p->t - tdt < w && p->t >= w) { p->hitId++; s_objHitDone = 0; audio_play(SFX_HEAVY, 0.8f); }
		if (p->t > w - 0.1f && p->t < w + a) vel = v3scale(v3(sinf(p->yaw), 0, cosf(p->yaw)), 3.0f);
		if (p->t >= w && p->t < w + a) swingHits(2.3f, 0.9f, player_damage_out() * 2.2f, 45);
		if (p->t - tdt < w + 0.05f && p->t >= w + 0.05f) {
			g.cam.shake = fmaxf(g.cam.shake, 0.2f);
			fx_burst(v3add(p->p, v3(sinf(p->yaw) * 1.8f, 0.1f, cosf(p->yaw) * 1.8f)), 10, 0x908070, 3, 0.25f, 0.6f, 0, 8);
		}
		if (p->t >= T) { p->st = PS_MOVE; p->t = 0; }
	} break;
	case PS_HURT: if (p->t > 0.42f) { p->st = PS_MOVE; p->t = 0; } break;
	case PS_KNOCK: if (p->t > 1.0f) { p->st = PS_MOVE; p->t = 0; } break;
	case PS_DRINK:
		vel = v3scale(mv, 1.3f);
		if (p->t - tdt < 0.6f && p->t >= 0.6f) {
			g.sv.flasks--;
			p->hp = fminf(game_max_hp(), p->hp + game_max_hp() * (game_skill(SK_FLASK) ? 0.72f : 0.55f));
			audio_play(SFX_HEAL, 0.8f);
			fx_burst(v3add(p->p, v3(0, 1.0f, 0)), 18, 0x60FFB0, 2, 0.15f, 0.8f, 1, -1);
		}
		if (p->t > 1.0f) { p->st = PS_MOVE; p->t = 0; }
		break;
	case PS_BOW: {
		p->draw += dt;
		if (p->lock >= 0) {
			Actor* a = &g.act[p->lock];
			V3 t = v3add(a->p, v3(0, actor_height(a) * 0.55f, 0));
			p->aimYaw = yawTo(p->p, t);
			p->aimPitch = atan2f(t.y - (p->p.y + 1.45f), distXZ(t, p->p));
		} else {
			p->aimYaw -= (in->mx * 1.3f + in->cx * 1.8f) * dt;
			p->aimPitch = clampf(p->aimPitch + (in->my * 0.9f + in->cy * 1.2f) * dt, -0.8f, 0.9f);
		}
		p->yaw = p->aimYaw;
		if (!(in->held & IN_Y)) {
			if (p->draw > 0.32f && g.sv.arrows > 0) {
				V3 from = v3add(p->p, v3(sinf(p->yaw) * 0.4f, 1.45f, cosf(p->yaw) * 0.4f));
				V3 dir = aimAssist(from, p->aimYaw, p->aimPitch);
				float pw = clampf(p->draw / 0.7f, 0.6f, 1);
				proj_spawn(PR_ARROW, from, v3scale(dir, 34 * pw), (20 + g.sv.str * 1.5f) * (game_skill(SK_ARROWS) ? 1.3f : 1.0f), 0);
				g.sv.arrows--;
				audio_play(SFX_BOW, 0.8f);
			}
			p->st = PS_MOVE; p->t = 0;
			g.cam.yaw = p->aimYaw; g.cam.pitch = 0.3f;
		}
		if (in->down & IN_A) { p->st = PS_MOVE; startRoll(mv); s_aUsed = 1; }
	} break;
	case PS_THROW:
		if (p->t - tdt < 0.22f && p->t >= 0.22f) {
			V3 from = v3add(p->p, v3(sinf(p->yaw) * 0.4f, 1.6f, cosf(p->yaw) * 0.4f));
			float dist = 7.5f;
			if (p->lock >= 0) dist = clampf(distXZ(g.act[p->lock].p, p->p) * 1.15f, 3, 10);
			proj_spawn(PR_BOMB, from, v3(sinf(p->yaw) * dist * 0.75f, 5.0f, cosf(p->yaw) * dist * 0.75f), 0, 0);
			g.sv.bombs--;
			audio_play(SFX_FUSE, 0.7f);
			audio_play(SFX_V_ATK2, 0.6f);
		}
		if (p->t > 0.5f) { p->st = PS_MOVE; p->t = 0; }
		break;
	case PS_HOOKSHOT: {
		V3 d = v3sub(p->hookTgt, p->hookP);
		float l = v3len(d), step = 34 * dt;
		V3 prev = p->hookP;
		if (p->aimPitch > 0) {
			if (l <= step) {
				p->hookP = p->hookTgt;
				if (p->hookObj >= 0) { p->st = PS_HOOKFLY; p->t = 0; audio_play(SFX_ARROWHIT, 0.7f); }
				else if (p->hookObj <= -2) {
					Actor* a = &g.act[-p->hookObj - 2];
					enemy_damage(a, 6, 30, p->p, 3);
					p->aimPitch = -1;
				} else p->aimPitch = -1;
			} else {
				p->hookP = v3mad(p->hookP, v3scale(d, 1 / l), step);
				float tt;
				if (lvl_raycast(prev, p->hookP, &tt)) { p->aimPitch = -1; audio_play(SFX_ARROWHIT, 0.4f); fx_burst(p->hookP, 5, 0xFFE0A0, 2, 0.1f, 0.3f, 1, 5); }
			}
		} else {
			V3 hand = v3add(p->p, v3(0, 1.3f, 0));
			V3 b = v3sub(hand, p->hookP);
			float lb = v3len(b);
			if (lb < step * 1.2f) { p->st = PS_MOVE; p->t = 0; p->aimPitch = 0; }
			else p->hookP = v3mad(p->hookP, v3scale(b, 1 / lb), step * 1.2f);
		}
		if (p->t > 2.0f) { p->st = PS_MOVE; p->t = 0; p->aimPitch = 0; }
	} break;
	case PS_HOOKFLY: {
		Obj* o = &g.ob[p->hookObj];
		V3 post = o->p;
		V3 to = v3sub(post, p->p); to.y = 0;
		float l = v3len(to);
		if (l < 1.3f || p->t > 2.5f) {
			// neben dem Pfosten auf festem Boden landen
			V3 d = l > 0.01f ? v3scale(to, 1 / l) : v3(0, 0, 1);
			V3 land = v3sub(post, v3scale(d, 1.35f));
			if (!lvl_is_floorlike(lvl_cell(lvl_cx(land.x), lvl_cx(land.z))->type)) {
				const int dx[4] = { 0, 1, 0, -1 }, dz[4] = { 1, 0, -1, 0 };
				for (int k = 0; k < 4; k++) {
					Cell* c = lvl_cell(o->cx + dx[k], o->cz + dz[k]);
					if (lvl_is_floorlike(c->type)) { land = v3add(post, v3(dx[k] * 1.35f, 0, dz[k] * 1.35f)); break; }
				}
			}
			p->p.x = land.x; p->p.z = land.z; p->p.y = lvl_ground(land.x, land.z);
			p->st = PS_MOVE; p->t = 0; p->aimPitch = 0; p->vy = 0;
			p->safe = p->p;
			return;
		}
		V3 dir = v3scale(to, 1 / l);
		p->p = v3mad(p->p, dir, fminf(l, 19 * dt));
		float ty = fmaxf(lvl_ground(p->p.x, p->p.z), post.y) + 0.3f;
		p->p.y = lerpf(p->p.y, fmaxf(ty, post.y + 0.4f), dt * 8);
		p->hookP = v3add(post, v3(0, 2.4f, 0));
		p->yaw = atan2f(dir.x, dir.z);
		return;
	}
	case PS_RIPOSTE: {
		Actor* a = &g.act[p->riposte];
		p->iframe = 0.05f;
		if (p->t - tdt < 0.5f && p->t >= 0.5f && a->alive) {
			p->hitId++;
			a->hitId = p->hitId;
			enemy_damage(a, player_damage_out() * 4.2f * (game_skill(SK_RIPOSTE) ? 1.5f : 1.0f), 999, p->p, 4);
			audio_play(SFX_V_HEAVY, 0.9f);
			g.hitstop = 0.18f; g.cam.shake = 0.4f;
			audio_play(SFX_HEAVY, 1.0f);
			fx_burst(v3add(a->p, v3(0, 1.2f, 0)), 26, 0xB02020, 4, 0.2f, 0.8f, 0, 9);
		}
		if (p->t > 1.1f) { p->st = PS_MOVE; p->t = 0; }
	} break;
	case PS_FALL:
		vel = v3(0, 0, 0);
		if (p->t > 0.9f) {
			int kind = (int)p->aimYaw;
			float dmg = game_max_hp() * (kind == 3 ? 0.3f : (kind == 2 ? 0.08f : 0.15f));
			p->p = p->safe; p->vy = 0; p->st = PS_MOVE; p->t = 0; p->kv = v3(0, 0, 0);
			p->hp -= dmg; p->flash = 0.3f;
			if (p->hp <= 0) { p->hp = 1; player_damage(5, p->p, 1, 0); }
			p->iframe = 0.8f;
		}
		return;
	case PS_OPEN: if (p->t > 1.2f && g.ui != UI_ITEMGET) { p->st = PS_MOVE; p->t = 0; } break;
	case PS_REST: if (g.ui != UI_REST) { p->st = PS_MOVE; p->t = 0; } break;
	}

	// Schwert und Schild ziehen / wegstecken
	{
		int combat = p->st == PS_ATK || p->st == PS_CHARGE || p->st == PS_SPIN || p->st == PS_HEAVY || p->st == PS_RIPOSTE || p->blocking || (p->lock >= 0 && p->st == PS_MOVE);
		int stowNow = p->sprint || (p->st == PS_ROLL && p->rollKind == RK_ROLL) || p->st == PS_BOW || p->st == PS_THROW || p->st == PS_HOOKSHOT || p->st == PS_HOOKFLY || p->st == PS_REST || p->st == PS_OPEN;
		if (stowNow) {
			if (p->drawn) { p->drawn = 0; audio_play(SFX_BLOCK, 0.18f); }
		} else if (combat) {
			if (!p->drawn) { p->drawn = 1; audio_play(SFX_SWING, 0.35f); }
			p->sheatheT = 3.5f;
		} else if (p->drawn && p->st == PS_MOVE) {
			p->sheatheT -= dt;
			if (p->sheatheT <= 0) { p->drawn = 0; audio_play(SFX_BLOCK, 0.18f); }
		}
	}
	// Physik
	p->kv = v3scale(p->kv, fmaxf(0, 1 - dt * 7));
	V3 np = v3mad(p->p, v3add(vel, p->kv), dt);
	lvl_collide(&np, 0.4f, p->p.y);
	// Objekte mit eigener Kollision (Bloecke bewegen sich)
	for (int i = 0; i < g.nob; i++) {
		Obj* o = &g.ob[i];
		if (!o->alive || o->type != O_BLOCK || o->anim <= 0) continue;
		float dx = np.x - o->p.x, dz = np.z - o->p.z;
		if (fabsf(dx) < 1.4f && fabsf(dz) < 1.4f) { if (fabsf(dx) > fabsf(dz)) np.x = o->p.x + signf(dx) * 1.4f; else np.z = o->p.z + signf(dz) * 1.4f; }
	}
	float gy = lvl_ground(np.x, np.z);
	p->p.x = np.x; p->p.z = np.z;
	if (p->p.y <= gy + 0.62f && p->vy <= 0 && gy > p->p.y - 0.62f && (p->onGround || p->p.y <= gy + 0.05f)) {
		p->p.y = gy; p->vy = 0; p->onGround = 1;
	} else {
		p->onGround = 0;
		p->vy -= 26 * dt;
		p->p.y += p->vy * dt;
		if (p->p.y <= gy) { p->p.y = gy; p->vy = 0; p->onGround = 1; }
	}
	// Staub: Rennen, Rolle, Landung
	{
		static float dustT;
		int sprintingNow = p->sprint && p->onGround;
		if ((sprintingNow || (p->st == PS_ROLL && p->rollKind <= RK_RIGHT && p->t < 0.4f)) && (dustT -= dt) <= 0) {
			dustT = p->st == PS_ROLL ? 0.08f : 0.22f;
			unsigned dc = g_lv.th->outdoor ? 0x8A7A60 : (g_lv.id == MAP_ASH ? 0x3A3030 : 0x6A6870);
			fx_new(PT_SMOKE, v3add(p->p, v3(frs2() * 0.2f, 0.1f, frs2() * 0.2f)), v3(frs2() * 0.4f, 0.4f, frs2() * 0.4f), dc, 0.35f, 0.7f, 0, -0.2f);
		}
		static float lastVy;
		if (p->onGround && lastVy < -7) {
			fx_smoke(v3add(p->p, v3(0, 0.1f, 0)), 5, 0x7A7060, 0.5f);
			audio_play(SFX_STEP, 0.8f);
		}
		lastVy = p->vy;
	}
	// sichere Position merken
	if (p->onGround && p->st != PS_FALL) {
		int cx = lvl_cx(p->p.x), cz = lvl_cx(p->p.z), ok = 1;
		for (int dz = -1; dz <= 1 && ok; dz++)
			for (int dx = -1; dx <= 1 && ok; dx++) {
				int t = lvl_cell(cx + dx, cz + dz)->type;
				if (t == C_PIT || t == C_WATER || t == C_LAVA) ok = 0;
			}
		if (ok) p->safe = p->p;
	}
	if (p->st != PS_FALL) hazardCheck();
}
