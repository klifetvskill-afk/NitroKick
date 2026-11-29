// Spielwelt: Kartenwechsel, Objekte, Raetsel, Geschosse, Partikel, Kamera, Fortschritt
#include "game.h"
#include "story.h"
#include "audio.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

Game g;

static unsigned s_rng = 1234567;
static float frand(void) { s_rng = s_rng * 1664525u + 1013904223u; return ((s_rng >> 8) & 0xFFFF) / 65535.0f; }
static float frs(void) { return frand() * 2 - 1; }

// ------------------------------------------------------------------ Ausruestung
const SwordDef g_swords[NUM_SWORDS] = {
	{ "Wanderklinge", "Ein schlichtes, verlässliches Schwert.", 0, 0, 1.0f, 1.0f, 1.0f, 1.0f },
	{ "Dornenklinge", "Aus dem Holz des Hains geschmiedet. +25 % Schaden.", 800, 0, 1.25f, 1.0f, 1.0f, 1.1f },
	{ "Kristallklinge", "Leicht und lang, leuchtet in der Dunkelheit. +45 % Schaden, mehr Reichweite.", 2200, 1, 1.45f, 1.08f, 1.15f, 1.0f },
	{ "Glutbrecher", "Schwer und langsam, bricht jede Deckung. +80 % Schaden.", 4200, 2, 1.8f, 0.82f, 1.1f, 1.8f },
};
const ShieldDef g_shields[NUM_SHIELDS] = {
	{ "Holzschild", "Besser als nichts.", 0, 0, 1.1f, 0.2f, 1.0f },
	{ "Eisenschild", "Blocken kostet deutlich weniger Ausdauer.", 600, 0, 0.8f, 0.2f, 1.0f },
	{ "Spiegelschild", "Poliertes Silber: längeres Zeitfenster für die Parade.", 1800, 1, 0.75f, 0.32f, 1.0f },
	{ "Turmschild", "Hält fast alles ab, aber du bist beim Blocken langsam.", 3200, 2, 0.42f, 0.16f, 0.6f },
};
// ------------------------------------------------------------------ Skilltree
const char* const g_skillBranch[3] = { "Klinge", "Schild", "Licht" };
const SkillDef g_skills[SK_COUNT] = {
	{ "Schärfe", "Alle Schwertangriffe machen 10 % mehr Schaden.", 1 },
	{ "Schneller Wirbel", "Der Wirbelschlag lädt sich deutlich schneller auf.", 1 },
	{ "Rollangriff", "Ein Hieb direkt aus der Rolle stürmt vor und trifft 60 % härter.", 2 },
	{ "Konterkunst", "Konter nach einer Parade machen 50 % mehr Schaden.", 2 },
	{ "Lichtwelle", "Bei vollem Leben entfesselt der Wirbelschlag eine Welle aus Licht.", 3 },
	{ "Feste Haltung", "Blocken kostet 20 % weniger Ausdauer.", 1 },
	{ "Paradegespür", "Das Zeitfenster für die Parade wird länger.", 1 },
	{ "Ausweichkünstler", "Die Rolle kostet weniger Ausdauer und schützt länger.", 2 },
	{ "Zweiter Atem", "Ausdauer erholt sich 25 % schneller.", 2 },
	{ "Letzter Wille", "Einmal pro Rast überstehst du einen tödlichen Treffer.", 3 },
	{ "Lumis Segen", "Tränenflaschen heilen mehr.", 1 },
	{ "Köcher", "Pfeile treffen härter, an Schreinen bekommst du mehr Pfeile.", 1 },
	{ "Sprengmeister", "Größere Explosionen, an Schreinen mehr Bomben.", 2 },
	{ "Glutfinder", "Besiegte Gegner lassen 25 % mehr Glut zurück.", 2 },
	{ "Lichtgeist", "Lumi heilt dich langsam, solange kein Feind in der Nähe ist.", 3 },
};
int game_skill_state(int sk) {
	if (game_skill(sk)) return 2;
	if (sk % 5 != 0 && !game_skill(sk - 1)) return 0;
	return 1;
}
int game_learn_skill(int sk) {
	if (sk < 0 || sk >= SK_COUNT || game_skill(sk)) return 0;
	if (game_skill_state(sk) == 0) return -1;
	if (g.sv.skillPts < g_skills[sk].cost) return 0;
	g.sv.skillPts -= g_skills[sk].cost;
	g.sv.skills |= 1u << sk;
	if (sk == SK_BREATH || sk == SK_GUARD) g.pl.sta = game_max_sta();
	audio_play(SFX_ITEM, 0.7f);
	return 1;
}

int game_seal_count(void) { return (g.sv.seals & 1) + ((g.sv.seals >> 1) & 1) + ((g.sv.seals >> 2) & 1); }
int game_buy_sword(int i) {
	if (i < 0 || i >= NUM_SWORDS) return 0;
	if (g.sv.swords & (1 << i)) { g.sv.curSword = i; audio_play(SFX_CLICK, 0.6f); return 1; }
	if (game_seal_count() < g_swords[i].seals) return -1;
	if (g.sv.glut < (unsigned)g_swords[i].price) return 0;
	g.sv.glut -= g_swords[i].price; g.sv.swords |= 1 << i; g.sv.curSword = i;
	audio_play(SFX_ITEM, 0.8f);
	return 1;
}
int game_buy_shield(int i) {
	if (i < 0 || i >= NUM_SHIELDS) return 0;
	if (g.sv.shields & (1 << i)) { g.sv.curShield = i; audio_play(SFX_CLICK, 0.6f); return 1; }
	if (game_seal_count() < g_shields[i].seals) return -1;
	if (g.sv.glut < (unsigned)g_shields[i].price) return 0;
	g.sv.glut -= g_shields[i].price; g.sv.shields |= 1 << i; g.sv.curShield = i;
	audio_play(SFX_ITEM, 0.8f);
	return 1;
}

// ------------------------------------------------------------------ Hilfen
void game_msg(const char* m) { snprintf(g.msg, sizeof g.msg, "%s", m); g.msgT = 2.6f; }
void game_big(const char* m) { snprintf(g.big, sizeof g.big, "%s", m); g.bigT = 3.2f; }

float game_max_hp(void) { return 85 + g.sv.vit * 15.0f; }
float game_max_sta(void) { return 70 + g.sv.end * 8.0f; }
int game_has(int it) { return (g.sv.items >> it) & 1; }
const char* game_item_name(int it) {
	static const char* n[IT_COUNT] = { "Bogen", "Bomben", "Enterhaken" };
	return it >= 0 && it < IT_COUNT ? n[it] : "";
}
int game_level_cost(void) { int l = g.sv.level; return 60 + l * l * 7 + l * 30; }
void game_level_up(int stat) {
	int c = game_level_cost();
	if (g.sv.glut < (unsigned)c) { audio_play(SFX_CLICK, 0.4f); return; }
	g.sv.glut -= c; g.sv.level++;
	g.sv.skillPts++;
	if (stat == 0) g.sv.vit++; else if (stat == 1) g.sv.end++; else g.sv.str++;
	g.pl.hp = game_max_hp(); g.pl.sta = game_max_sta();
	audio_play(SFX_ITEM, 0.7f);
}
int obj_done(int idx) { return (g.sv.done[g.sv.map][idx >> 5] >> (idx & 31)) & 1; }
void obj_set_done(int idx) { g.sv.done[g.sv.map][idx >> 5] |= 1u << (idx & 31); }
int game_shrine_lit(int map, int idx) { return (g.sv.lit[map] >> idx) & 1; }

static int s_ptNext;
Part* fx_new(int type, V3 p, V3 v, unsigned col, float size, float life, int add, float grav) {
	for (int k = 0; k < MAX_PART; k++) {
		int i = (s_ptNext + k) % MAX_PART;
		Part* q = &g.pt[i];
		if (q->life > 0) continue;
		s_ptNext = i + 1;
		q->p = p; q->v = v; q->col = col; q->size = size; q->life = q->max = life; q->add = (unsigned char)add; q->grav = grav;
		q->type = (unsigned char)type; q->rot = frand() * 6.28f;
		return q;
	}
	return NULL;
}
void fx_part(V3 p, V3 v, unsigned col, float size, float life, int add, float grav) { fx_new(PT_SOFT, p, v, col, size, life, add, grav); }
void fx_spark(V3 p, int n, unsigned col, float speed) {
	for (int i = 0; i < n; i++) {
		V3 v = v3scale(v3norm(v3(frs(), frs() * 0.6f + 0.5f, frs())), speed * (0.5f + frand()));
		fx_new(PT_SPARK, p, v, col, 0.025f + 0.02f * frand(), 0.18f + 0.22f * frand(), 1, 14);
	}
}
void fx_ring(V3 p, float r, unsigned col) { fx_new(PT_RING, p, v3(0, 0, 0), col, r, 0.45f, 1, 0); }
void fx_smoke(V3 p, int n, unsigned col, float size) {
	for (int i = 0; i < n; i++)
		fx_new(PT_SMOKE, v3add(p, v3(frs() * size * 0.5f, frand() * size * 0.3f, frs() * size * 0.5f)), v3(frs() * 0.8f, 0.4f + frand() * 0.8f, frs() * 0.8f), col, size * (0.6f + 0.5f * frand()), 0.8f + 0.7f * frand(), 0, -0.3f);
}
void fx_flash(V3 p, float size, unsigned col) { fx_new(PT_SOFT, p, v3(0, 0, 0), col, size, 0.12f, 1, 0); }
void fx_glut(V3 p, int n) {
	for (int i = 0; i < n; i++)
		fx_new(PT_GLUT, v3add(p, v3(frs() * 0.4f, 0.8f + frand() * 0.6f, frs() * 0.4f)), v3(frs() * 3, 2 + frand() * 3, frs() * 3), 0x50FFB0, 0.14f, 2.5f, 1, 0);
}
void fx_burst(V3 p, int n, unsigned col, float speed, float size, float life, int add, float grav) {
	for (int i = 0; i < n; i++) {
		V3 v = v3(frs() * speed, frand() * speed * 0.9f + speed * 0.2f, frs() * speed);
		fx_part(p, v, col, size * (0.6f + 0.6f * frand()), life * (0.6f + 0.6f * frand()), add, grav);
	}
}

int proj_spawn(int type, V3 p, V3 v, float dmg, int owner) {
	for (int i = 0; i < MAX_PROJ; i++) {
		Proj* q = &g.pr[i];
		if (q->alive) continue;
		memset(q, 0, sizeof(*q));
		q->alive = 1; q->type = type; q->p = p; q->v = v; q->dmg = dmg; q->owner = owner;
		q->life = type == PR_BOMB ? 2.2f : (type == PR_HOOK ? 0.6f : (type == PR_BEAM ? 0.9f : 4.0f));
		return i;
	}
	return -1;
}

Actor* actor_spawn(int type, V3 p) {
	Actor* a = NULL;
	for (int i = 0; i < MAX_ACT; i++) if (!g.act[i].alive && g.act[i].spawn < 0) { a = &g.act[i]; if (i >= g.nact) g.nact = i + 1; break; }
	if (!a) return NULL;
	memset(a, 0, sizeof(*a));
	a->alive = 1; a->type = type; a->p = p; a->home = p; a->spawn = -1;
	a->p.y = lvl_ground(p.x, p.z);
	static const float hp[A_TYPES] = { 70, 45, 50, 230, 1, 35, 950, 1000, 1400, 1350, 40, 1 };
	static const float po[A_TYPES] = { 14, 10, 12, 55, 1, 10, 9999, 9999, 9999, 120, 10, 999 };
	a->hp = a->maxhp = hp[type];
	a->poise = a->poiseMax = po[type];
	a->yaw = frand() * 6.28f;
	return a;
}

// ------------------------------------------------------------------ Objekte
static Obj* obj_add(int type, int cx, int cz) {
	if (g.nob >= MAX_OBJ) return NULL;
	Obj* o = &g.ob[g.nob++];
	memset(o, 0, sizeof(*o));
	o->type = type; o->cx = cx; o->cz = cz; o->alive = 1; o->idx = -1;
	Cell* c = lvl_cell(cx, cz);
	o->p = v3((cx + 0.5f) * CS, c->lvl * LVLH, (cz + 0.5f) * CS);
	// Tueren: Ausrichtung nach den Nachbarwaenden
	o->axis = lvl_is_solid(lvl_cell(cx - 1, cz)->type) || lvl_cell(cx - 1, cz)->ch == c->ch ? 0 : 1;
	return o;
}

static int groupHasSwitch(int grp) {
	const char* gs = g_lv.def->groups;
	for (int i = 0; gs && gs[i]; i++) if (gs[i] - '0' == grp) return 1;
	return 0;
}

static void spawnObjects(void) {
	int pidx = 0, chest = 0, sw = 0, warp = 0, npc = 0, shrine = 0, spawn = 0;
	const MapDef* d = g_lv.def;
	g.bossIdx = -1;
	for (int z = 0; z < g_lv.h; z++)
		for (int x = 0; x < g_lv.w; x++) {
			Cell* c = lvl_cell(x, z);
			char ch = c->ch;
			Obj* o = NULL;
			V3 ctr = v3((x + 0.5f) * CS, c->lvl * LVLH, (z + 0.5f) * CS);
			switch (ch) {
			case 'C':
				o = obj_add(O_CHEST, x, z); o->idx = pidx++; o->param = d->chests && d->chests[chest] ? d->chests[chest] : 'g'; chest++;
				if (obj_done(o->idx)) { o->state = 1; o->anim = 1; }
				break;
			case 'D': case 'B': case '0':
				o = obj_add(ch == 'D' ? O_DOOR : (ch == 'B' ? O_BOSSDOOR : O_SEALGATE), x, z); o->idx = pidx++;
				if (obj_done(o->idx)) { o->state = 1; o->anim = 1; lvl_set_type(x, z, C_FLOOR); }
				break;
			case '%':
				o = obj_add(O_CRACK, x, z); o->idx = pidx++;
				if (obj_done(o->idx)) { o->alive = 0; lvl_set_type(x, z, C_FLOOR); }
				break;
			case 'c': case 'e': case 'p':
				o = obj_add(ch == 'c' ? O_CRYSTAL : (ch == 'e' ? O_EYE : O_PLATE), x, z); o->idx = pidx++;
				o->group = d->groups && (int)strlen(d->groups) > sw ? d->groups[sw] - '0' : 0; sw++;
				if (obj_done(o->idx)) o->state = 1;
				if (ch == 'e') {
					// Auge schaut zur offenen Seite
					const int dx[4] = { 0, 1, 0, -1 }, dz[4] = { 1, 0, -1, 0 };
					for (int k = 0; k < 4; k++) if (lvl_is_floorlike(lvl_cell(x + dx[k], z + dz[k])->type)) { o->param = k; break; }
				}
				break;
			case 'S':
				o = obj_add(O_SHRINE, x, z); o->idx = pidx++; o->param = shrine++;
				break;
			case 'P': o = obj_add(O_BLOCK, x, z); break;
			case '*': o = obj_add(O_POT, x, z); break;
			case 'O': o = obj_add(O_HOOK, x, z); break;
			case 't': o = obj_add(O_BRAZIER, x, z); break;
			case '>': o = obj_add(O_WARP, x, z); o->param = warp++; break;
			case 'M': o = obj_add(O_MIRROR, x, z); break;
			case 'N': {
				Actor* a = actor_spawn(A_NPC, ctr);
				if (a) { a->npc = d->npcs ? d->npcs[npc] - '0' : 0; a->yaw = 0; a->spawn = 1000 + npc; }
				npc++;
			} break;
			case 'h': case 'd': case 'a': case 'k': case 'w': case 'b': {
				int t = ch == 'h' ? A_HUSK : ch == 'd' ? A_HOUND : ch == 'a' ? A_ARCHER : ch == 'k' ? A_KNIGHT : ch == 'w' ? A_WISP : d->boss;
				int myspawn = spawn++;
				if (ch == 'b') {
					int bit = 1 << (d->boss - A_STAG);
					if (g.sv.bossDead & bit) {
						// Boss besiegt: Portal zurueck
						Obj* po = obj_add(O_PORTAL, x, z);
						(void)po;
						break;
					}
				}
				Actor* a = actor_spawn(t, ctr);
				if (a) {
					a->spawn = myspawn;
					if (ch == 'b') { g.bossIdx = (int)(a - g.act); a->yaw = 0; }
				}
			} break;
			}
			// Gruppentore
			if (ch >= '1' && ch <= '9') {
				o = obj_add(O_GATE, x, z); o->idx = pidx++; o->group = ch - '0';
				o->param = groupHasSwitch(o->group) ? 0 : 1; // 1: oeffnet nach Kampf
				if (obj_done(o->idx)) { o->state = 1; o->anim = 1; lvl_set_type(x, z, C_FLOOR); }
			}
		}
	// Fallen gelassene Glut
	if (g.sv.dropAmt > 0 && g.sv.dropMap == g.sv.map) {
		Obj* o = obj_add(O_DROP, lvl_cx(g.sv.dropX), lvl_cx(g.sv.dropZ));
		if (o) { o->p = v3(g.sv.dropX, g.sv.dropY, g.sv.dropZ); o->param = g.sv.dropAmt; }
	}
}

static Obj* findObj(int type, int param) {
	for (int i = 0; i < g.nob; i++) if (g.ob[i].type == type && g.ob[i].param == param) return &g.ob[i];
	return NULL;
}

static void placePlayer(int mode, int idx) {
	Player* p = &g.pl;
	V3 pos = v3(g_lv.w * CS * 0.5f, 0, g_lv.h * CS * 0.5f);
	float yaw = 0;
	if (mode == SP_WARP) {
		Obj* o = findObj(O_WARP, idx);
		if (o) {
			const int dx[4] = { 0, 1, 0, -1 }, dz[4] = { 1, 0, -1, 0 };
			pos = o->p;
			for (int k = 0; k < 4; k++) {
				Cell* n = lvl_cell(o->cx + dx[k], o->cz + dz[k]);
				if (lvl_is_floorlike(n->type) && n->type != C_WARP) { pos = v3mad(o->p, v3(dx[k], 0, dz[k]), 1.6f); yaw = atan2f(dx[k], dz[k]); break; }
			}
		}
	} else if (mode == SP_SHRINE) {
		Obj* o = findObj(O_SHRINE, idx);
		if (o) {
			const int dx[4] = { 0, 1, 0, -1 }, dz[4] = { 1, 0, -1, 0 };
			pos = o->p;
			for (int k = 0; k < 4; k++) {
				Cell* n = lvl_cell(o->cx + dx[k], o->cz + dz[k]);
				if (lvl_is_floorlike(n->type)) { pos = v3mad(o->p, v3(dx[k], 0, dz[k]), 1.8f); yaw = atan2f(dx[k], dz[k]); break; }
			}
		}
	} else if (mode == SP_START) {
		for (int z = 0; z < g_lv.h; z++) for (int x = 0; x < g_lv.w; x++) if (lvl_cell(x, z)->ch == '@') pos = lvl_center(x, z);
		yaw = PI;
	} else if (mode == SP_KEEP) {
		pos = p->p; yaw = p->yaw;
	}
	pos.y = lvl_ground(pos.x, pos.z);
	p->p = pos; p->safe = pos; p->yaw = yaw; p->vy = 0;
	p->st = PS_MOVE; p->t = 0; p->lock = -1; p->kv = v3(0, 0, 0);
	g.cam.yaw = yaw; g.cam.pitch = 0.32f; g.cam.dist = 5.4f;
	g.cam.target = v3add(pos, v3(0, 1.5f, 0));
	g.cam.eye = v3sub(g.cam.target, v3(sinf(yaw) * 5, -2, cosf(yaw) * 5));
}

void game_enter_map(int map, int idx, int mode) {
	lvl_load(map);
	g.sv.map = map;
	memset(g.act, 0, sizeof(g.act));
	for (int i = 0; i < MAX_ACT; i++) g.act[i].spawn = -1;
	memset(g.pr, 0, sizeof(g.pr));
	memset(g.pt, 0, sizeof(g.pt));
	g.nact = 0; g.nob = 0;
	spawnObjects();
	placePlayer(mode, idx);
	g.fade = 1; g.fadeDir = -1;
	g.pendMap = -1;
	game_big(g_lv.def->name);
	audio_music(g_lv.def->music);
	g.newArea = 1;
	g.interact = -1; g.interactKind = 0;
	g.lumi.hint = 1;
	g.lumi.p = v3add(g.pl.p, v3(0, 2.0f, 0)); g.lumi.v = v3(0, 0, 0);
	for (int i = 0; i < 10; i++) g.lumi.trail[i] = g.lumi.p;
}

// ------------------------------------------------------------------ Neues Spiel / Laden
void game_new(void) {
	memset(&g, 0, sizeof(g));
	SaveData* s = &g.sv;
	s->magic = SAVE_MAGIC;
	s->vit = s->end = s->str = 1; s->level = 1;
	s->flasks = s->flasksMax = 3;
	s->swords = 1; s->shields = 1;
	s->shrineMap = MAP_OVER; s->shrineIdx = 0;
	g.pl.hp = game_max_hp(); g.pl.sta = game_max_sta();
	game_enter_map(MAP_OVER, 0, SP_START);
	g.bigT = 0;
	// Erwachen: Kael kniet am Dorfschrein (der dem Start naechste), Lumi erscheint
	{
		Obj* s2 = NULL; float best = 1e9f;
		for (int i = 0; i < g.nob; i++) if (g.ob[i].type == O_SHRINE && distXZ(g.ob[i].p, g.pl.p) < best) { best = distXZ(g.ob[i].p, g.pl.p); s2 = &g.ob[i]; }
		if (s2) {
			s->shrineIdx = s2->param;
			s->lit[MAP_OVER] = 1u << s2->param;
			g.pl.p = v3add(s2->p, v3(0, 0, 1.7f)); g.pl.p.y = lvl_ground(g.pl.p.x, g.pl.p.z); g.pl.yaw = PI;
			g.lumi.p = v3add(s2->p, v3(0, 1.6f, 0));
		}
		g.cut = 1; g.cutT = 0; g.cutStage = 0;
		g.pl.st = PS_REST;
	}
}

void game_continue(void) {
	SaveData keep = g.sv;
	memset(&g, 0, sizeof(g));
	g.sv = keep;
	g.pl.hp = game_max_hp(); g.pl.sta = game_max_sta();
	game_enter_map(g.sv.shrineMap, g.sv.shrineIdx, SP_SHRINE);
}

// ------------------------------------------------------------------ Schrein
static void respawnEnemies(void) {
	for (int i = 0; i < g.nact; i++) {
		Actor* a = &g.act[i];
		if (a->spawn < 0 || a->spawn >= 1000) continue;
		if (a->type >= A_STAG && a->type <= A_UMBRA) {
			// Boss: volle Lebenskraft, zurueck an den Platz
			if (!a->alive) continue;
		}
		int t = a->type, sp = a->spawn;
		V3 home = a->home;
		memset(a, 0, sizeof(*a));
		Actor* n = a;
		n->alive = 1; n->type = t; n->spawn = sp; n->p = home; n->home = home;
		static const float hp[A_TYPES] = { 70, 45, 50, 230, 1, 35, 950, 1000, 1400, 1350, 40, 1 };
		static const float po[A_TYPES] = { 14, 10, 12, 55, 1, 10, 9999, 9999, 9999, 120, 10, 999 };
		n->hp = n->maxhp = hp[t]; n->poise = n->poiseMax = po[t];
	}
	// beschworene Diener entfernen
	for (int i = 0; i < g.nact; i++) if (g.act[i].spawn < 0) g.act[i].alive = 0;
	// Toepfe zurueck
	for (int i = 0; i < g.nob; i++) if (g.ob[i].type == O_POT) { g.ob[i].alive = 1; }
}

void game_rest(void) {
	g.pl.hp = game_max_hp(); g.pl.sta = game_max_sta();
	g.sv.flasks = g.sv.flasksMax;
	int na = game_skill(SK_ARROWS) ? 25 : 15, nb = game_skill(SK_BOMBS) ? 8 : 5;
	if (game_has(IT_BOW) && g.sv.arrows < na) g.sv.arrows = na;
	if (game_has(IT_BOMB) && g.sv.bombs < nb) g.sv.bombs = nb;
	g.pl.lastWillUsed = 0;
	respawnEnemies();
	audio_play(SFX_REST, 0.8f);
}

void game_warp_to_shrine(int map, int idx) {
	g.pendMap = map; g.pendWarp = idx; g.pendMode = SP_SHRINE;
	g.fadeDir = 1;
	g.sv.shrineMap = map; g.sv.shrineIdx = idx;
}

void game_close_ui(void) { g.ui = UI_NONE; }

void game_dialog_next(void) {
	g.dlgI++;
	if (g.dlgI >= g.dlgN) { g.ui = UI_NONE; g.dlgN = 0; }
	audio_play(SFX_CLICK, 0.4f);
}

static void startDialog(const char** lines, const int* speakers, int n) {
	if (n <= 0) return;
	g.dlgN = n > 16 ? 16 : n;
	for (int i = 0; i < g.dlgN; i++) { g.dlg[i] = lines[i]; g.dlgSp[i] = speakers[i]; }
	g.dlgI = 0; g.dlgSpeaker = speakers[0]; g.ui = UI_DIALOG;
	if (speakers[0] == SPK_LUMI) audio_play(SFX_LUMI_TALK, 0.6f);
}

// ------------------------------------------------------------------ Lumi, der Lichtfunke
void lumi_say(const char* m) {
	if (!m) return;
	snprintf(g.lumi.say, sizeof g.lumi.say, "%s", m);
	g.lumi.sayT = 4.5f;
	audio_play(SFX_LUMI, 0.7f);
}

static int nearObj(int type, float r, int needState) {
	for (int i = 0; i < g.nob; i++) {
		Obj* o = &g.ob[i];
		if (!o->alive || o->type != type) continue;
		if (needState >= 0 && o->state != needState) continue;
		if (distXZ(o->p, g.pl.p) < r) return 1;
	}
	return 0;
}

void game_lumi_talk(void) {
	const char* lines[8]; int sp[8];
	int ctx = LC_NONE;
	if (g.pl.hp < game_max_hp() * 0.3f) ctx = LC_LOWHP;
	else if (nearObj(O_BOSSDOOR, 7, 0)) ctx = LC_BOSS_DOOR;
	else if (nearObj(O_EYE, 14, 0)) ctx = LC_EYE;
	else if (game_has(IT_HOOK) && nearObj(O_HOOK, 12, -1)) ctx = LC_HOOK;
	else if (nearObj(O_CRACK, 8, -1)) ctx = LC_CRACK;
	else if (nearObj(O_BLOCK, 8, -1) && nearObj(O_PLATE, 14, 0)) ctx = LC_BLOCK;
	else if (g.sv.map != MAP_OVER && g.sv.keys[g.sv.map] > 0 && nearObj(O_DOOR, 60, 0)) ctx = LC_KEY;
	int n = story_lumi(&g.sv, g.sv.map, ctx, lines, sp);
	g.lumi.hint = 0;
	startDialog(lines, sp, n);
}

static V3 actorHead(const Actor* a) {
	if (a->head.y != 0 || a->head.x != 0) return a->head;
	return v3add(a->p, v3(0, actor_height(a) * 0.85f, 0));
}

static void lumiUpdate(float dt) {
	Player* p = &g.pl;
	float t = (g.lumi.t += dt);
	if (g.lumi.sayT > 0) g.lumi.sayT -= dt;
	if (g.lumi.chimeT > 0) g.lumi.chimeT -= dt;
	V3 head = v3add(p->p, v3(0, 1.5f * HERO_SCALE, 0));
	V3 fwd = v3(sinf(p->yaw), 0, cosf(p->yaw)), right = v3(-cosf(p->yaw), 0, sinf(p->yaw));
	V3 tgt = v3add(head, v3add(v3scale(right, -0.55f + 0.15f * sinf(t * 1.3f)), v3add(v3scale(fwd, -0.2f + 0.18f * cosf(t * 0.9f)), v3(0, 0.38f + 0.12f * sinf(t * 2.1f), 0))));
	unsigned col = 0xB8ECFF;
	float k = 26;
	V3 toCam = v3norm(v3sub(g.cam.eye, head));
	if (g.cut && g.cutStage == 0) {
		Obj* s = NULL;
		for (int i = 0; i < g.nob; i++) if (g.ob[i].type == O_SHRINE && g.ob[i].param == g.sv.shrineIdx) { s = &g.ob[i]; break; }
		if (s && g.cutT < 2.8f) { tgt = v3add(s->p, v3(sinf(t * 2) * 0.3f, 1.6f + sinf(t * 3) * 0.1f, cosf(t * 2) * 0.3f)); k = 40; }
		else { tgt = v3add(head, v3(sinf(t * 2.5f) * 0.5f, 0.3f + sinf(t * 4) * 0.1f, cosf(t * 2.5f) * 0.5f)); k = 14; }
	} else if (g.ui == UI_DIALOG && g.dlgI < g.dlgN) {
		int sp = g.dlgSp[g.dlgI];
		if (sp == SPK_LUMI) { tgt = v3add(head, v3add(v3scale(toCam, 0.55f), v3(0.25f * sinf(t * 3), 0.12f + 0.08f * sinf(t * 5), 0))); col = 0xD8F6FF; k = 34; }
		else if (g.interact >= 0 && g.interactKind == 5) {
			V3 nh = actorHead(&g.act[g.interact]);
			tgt = v3add(v3lerp(head, nh, 0.35f), v3(0, 0.4f + 0.06f * sinf(t * 3), 0));
		}
	} else if (g.lumi.sayT > 0) {
		tgt = v3add(head, v3add(v3scale(toCam, 0.6f), v3(0.2f * sinf(t * 3), 0.15f + 0.08f * sinf(t * 6), 0)));
		col = 0xFFE6A0; k = 32;
	} else if (p->lock >= 0 && g.act[p->lock].alive) {
		V3 h = actorHead(&g.act[p->lock]);
		float up = g.act[p->lock].type == A_COLOSSUS ? 1.5f : (g.act[p->lock].type == A_STAG ? 1.2f : 0.55f);
		tgt = v3add(h, v3(0.3f * sinf(t * 4), up + 0.1f * sinf(t * 6), 0.3f * cosf(t * 4)));
		col = 0xFF9A78; k = 30;
	} else if (g.interact >= 0 && g.interactKind != 5) {
		V3 o = g.ob[g.interact].p;
		tgt = v3add(o, v3(0.4f * sinf(t * 2.5f), 1.7f + 0.1f * sinf(t * 4), 0.4f * cosf(t * 2.5f)));
		col = 0xFFE090;
	} else if (g.lumi.hint) {
		col = col_mix(0xB8ECFF, 0xFFD870, 0.5f + 0.5f * sinf(t * 5));
	}
	// Federbewegung
	V3 acc = v3sub(v3scale(v3sub(tgt, g.lumi.p), k), v3scale(g.lumi.v, 7.5f));
	g.lumi.v = v3mad(g.lumi.v, acc, dt);
	g.lumi.p = v3mad(g.lumi.p, g.lumi.v, dt);
	if (v3len(v3sub(g.lumi.p, head)) > 30) { g.lumi.p = v3add(head, v3(0, 0.5f, 0)); g.lumi.v = v3(0, 0, 0); }
	g.lumi.col = col_mix(g.lumi.col ? g.lumi.col : col, col, fminf(1, dt * 6));
	for (int i = 9; i > 0; i--) g.lumi.trail[i] = g.lumi.trail[i - 1];
	g.lumi.trail[0] = g.lumi.p;
	if (frand() < dt * 14) fx_part(g.lumi.p, v3(frs() * 0.3f, -0.2f - frand() * 0.3f, frs() * 0.3f), g.lumi.col, 0.05f, 0.7f, 1, 0.5f);
	// Hinweis: bei Gefahr meldet sich Lumi von selbst
	if (p->hp > 0 && p->hp < game_max_hp() * 0.25f && g.lumi.chimeT <= 0 && g.ui == UI_NONE) {
		const char* l[2]; int sp[2];
		story_lumi(&g.sv, g.sv.map, LC_LOWHP, l, sp);
		lumi_say(l[0]);
		g.lumi.chimeT = 45;
	}
	static int lastLock = -1;
	if (p->lock >= 0 && p->lock != lastLock) {
		int ty = g.act[p->lock].type;
		if (ty < 32 && !(g.seenEnemy & (1u << ty)) && story_enemy_tip(ty)) { g.seenEnemy |= 1u << ty; lumi_say(story_enemy_tip(ty)); }
	}
	lastLock = p->lock;
}

// ------------------------------------------------------------------ Zwischensequenz: Erwachen am Schrein
static void cutUpdate(float dt) {
	Player* p = &g.pl;
	g.cutT += dt;
	Obj* s = NULL;
	for (int i = 0; i < g.nob; i++) if (g.ob[i].type == O_SHRINE && g.ob[i].param == g.sv.shrineIdx) { s = &g.ob[i]; break; }
	V3 base = s ? s->p : p->p;
	V3 kael = v3add(p->p, v3(0, 0.8f, 0));
	switch (g.cutStage) {
	case 0: {
		p->st = PS_REST; p->t = 1;
		float u = smooth01((g.cutT - 0.5f) / 3.5f);
		const Theme* th = g_lv.th;
		V3 sky = v3add(base, v3(th->sunX * 40, 12 + th->sunY * 40, th->sunZ * 40));
		V3 e0 = v3add(base, v3(2, 3, 9)), e1 = v3add(p->p, v3(sinf(p->yaw - 0.7f) * 3.0f, 1.5f, cosf(p->yaw - 0.7f) * 3.0f));
		g.cam.eye = v3lerp(e0, e1, u);
		g.cam.target = v3lerp(sky, kael, u);
		g.cam.fov = 58;
		if (g.cutT > 2.8f && g.cutT - dt <= 2.8f) audio_play(SFX_LUMI, 0.8f);
		if (g.cutT > 4.6f) {
			const char* l[8]; int sp[8];
			int n = story_wake(l, sp);
			startDialog(l, sp, n);
			g.cutStage = 1; g.cutT = 0;
		}
	} break;
	case 1:
		if (g.ui != UI_DIALOG) { g.cutStage = 2; g.cutT = 0; p->st = PS_MOVE; p->t = 0; audio_play(SFX_V_ROLL, 0.5f); }
		break;
	case 2: {
		float u = smooth01(g.cutT / 1.4f);
		V3 e = v3sub(v3add(p->p, v3(0, 1.55f, 0)), v3(sinf(p->yaw) * 5.4f, -2.0f, cosf(p->yaw) * 5.4f));
		g.cam.eye = v3lerp(g.cam.eye, e, u * 0.2f + 0.02f);
		g.cam.target = v3lerp(g.cam.target, v3add(p->p, v3(0, 1.55f, 0)), u * 0.2f + 0.02f);
		if (g.cutT > 1.5f) { g.cut = 0; g.cam.yaw = p->yaw; g.cam.pitch = 0.32f; g.cam.dist = 5.4f; g.lumi.hint = 1; }
	} break;
	}
}

// ------------------------------------------------------------------ Gegenstaende
static void giveItem(int ch) {
	char buf[96];
	g.itemGet = ch;
	switch (ch) {
	case 'k': g.sv.keys[g.sv.map]++; game_msg("Kleiner Schlüssel"); break;
	case 'K': g.sv.bigKey |= 1 << g.sv.map; game_msg("Großer Schlüssel! Er öffnet die Tür des Wächters."); break;
	case 'b': g.sv.items |= 1 << IT_BOW; g.sv.arrows += 20; g.sv.curItem = IT_BOW; game_msg("Bogen der Dämmerung! Y: zielen und schiessen"); break;
	case 'o': g.sv.items |= 1 << IT_BOMB; g.sv.bombs += 8; g.sv.curItem = IT_BOMB; game_msg("Bomben! Y: werfen. Rissige Wände brechen."); break;
	case 'h': g.sv.items |= 1 << IT_HOOK; g.sv.curItem = IT_HOOK; game_msg("Enterhaken! Y: an goldene Pfosten ziehen"); break;
	case 'f': g.sv.flasksMax++; g.sv.flasks++; g.sv.shards++; snprintf(buf, sizeof buf, "Tränenflasche! Jetzt %d Flaschen", g.sv.flasksMax); game_msg(buf); break;
	case 'a': g.sv.arrows += 10; game_msg("10 Pfeile"); break;
	case 'B': g.sv.bombs += 5; game_msg("5 Bomben"); break;
	case 'G': g.sv.glut += 600; game_msg("Große Glutseele: +600 Glut"); break;
	case 'v': g.sv.vit++; g.pl.hp = game_max_hp(); game_msg("Herz der Eiche: Vitalität +1"); break;
	default: g.sv.glut += 150; game_msg("Glutseele: +150 Glut"); break;
	}
	if (ch == 'b' || ch == 'o' || ch == 'h' || ch == 'K' || ch == 'f' || ch == 'v') { g.ui = UI_ITEMGET; audio_play(SFX_ITEM, 0.9f); }
	else audio_play(SFX_GLUT, 0.7f);
}

// ------------------------------------------------------------------ Interaktion
static int facing(V3 target, float maxAng) {
	float d = wrapAngle(yawTo(g.pl.p, target) - g.pl.yaw);
	return fabsf(d) < maxAng;
}

static void findInteract(void) {
	g.interact = -1; g.interactKind = 0;
	Player* p = &g.pl;
	if (p->st != PS_MOVE) return;
	float best = 2.4f;
	for (int i = 0; i < g.nob; i++) {
		Obj* o = &g.ob[i];
		if (!o->alive) continue;
		float d = distXZ(o->p, p->p);
		int kind = 0;
		switch (o->type) {
		case O_CHEST: if (!o->state && d < 2.0f && facing(o->p, 1.2f)) kind = 1; break;
		case O_DOOR: if (!o->state && d < 2.3f && facing(o->p, 1.0f)) kind = 2; break;
		case O_BOSSDOOR: if (!o->state && d < 2.3f && facing(o->p, 1.0f)) kind = 3; break;
		case O_SHRINE: if (d < 2.4f) kind = 4; break;
		case O_REWARD: if (d < 2.0f) kind = 6; break;
		default: break;
		}
		if (kind && d < best) { best = d; g.interact = i; g.interactKind = kind; }
	}
	for (int i = 0; i < g.nact; i++) {
		Actor* a = &g.act[i];
		if (!a->alive || a->type != A_NPC) continue;
		float d = distXZ(a->p, p->p);
		if (d < 2.4f && d < best + 0.3f && facing(a->p, 1.3f)) { best = d; g.interact = i; g.interactKind = 5; }
	}
}

void game_do_interact(void) {
	Player* p = &g.pl;
	if (g.interact < 0) return;
	if (g.interactKind == 5) {
		Actor* a = &g.act[g.interact];
		const char* lines[16]; int sp[16];
		int n = story_npc(a->npc, &g.sv, lines, sp);
		a->yaw = yawTo(a->p, p->p);
		startDialog(lines, sp, n);
		return;
	}
	Obj* o = &g.ob[g.interact];
	switch (g.interactKind) {
	case 1:
		o->state = 1; o->t = 0; obj_set_done(o->idx);
		p->st = PS_OPEN; p->t = 0; p->yaw = yawTo(p->p, o->p);
		audio_play(SFX_CHEST, 0.8f);
		break;
	case 2:
		if (g.sv.keys[g.sv.map] > 0) {
			g.sv.keys[g.sv.map]--;
			o->state = 1; o->t = 0; obj_set_done(o->idx); lvl_set_type(o->cx, o->cz, C_FLOOR);
			audio_play(SFX_DOOR, 0.8f);
		} else { game_msg("Verschlossen. Du brauchst einen kleinen Schlüssel."); audio_play(SFX_CLICK, 0.4f); }
		break;
	case 3:
		if (g.sv.bigKey & (1 << g.sv.map)) {
			o->state = 1; o->t = 0; obj_set_done(o->idx); lvl_set_type(o->cx, o->cz, C_FLOOR);
			audio_play(SFX_DOOR, 1.0f);
		} else { game_msg("Ein mächtiges Siegel. Der große Schlüssel fehlt."); audio_play(SFX_CLICK, 0.4f); }
		break;
	case 4: {
		int first = !game_shrine_lit(g.sv.map, o->param);
		g.sv.lit[g.sv.map] |= 1u << o->param;
		g.sv.shrineMap = g.sv.map; g.sv.shrineIdx = o->param;
		game_rest();
		g.ui = UI_REST;
		p->st = PS_REST; p->t = 0;
		if (first) game_big("Lichtschrein entzündet");
	} break;
	case 6: {
		o->alive = 0;
		int bit = 1 << (g_lv.def->boss - A_STAG);
		g.sv.seals |= bit;
		g.sv.flasksMax++; g.sv.flasks = g.sv.flasksMax;
		g.sv.skillPts += 2;
		g.itemGet = 'S'; g.ui = UI_ITEMGET;
		audio_play(SFX_ITEM, 1.0f);
		game_msg("Siegel des Lichts! Eine Tränenflasche mehr und 2 Fähigkeitspunkte.");
		Obj* po = obj_add(O_PORTAL, o->cx, o->cz);
		if (po) po->p = o->p;
	} break;
	}
}

// ------------------------------------------------------------------ Treffer an Objekten
void game_hit_objects(V3 p, float r, int kind) {
	for (int i = 0; i < g.nob; i++) {
		Obj* o = &g.ob[i];
		if (!o->alive) continue;
		V3 c = o->p;
		if (o->type == O_EYE) c.y += 2.95f; else if (o->type == O_CRYSTAL) c.y += 1.0f; else c.y += 0.4f;
		float d = v3len(v3sub(c, p));
		if (o->type == O_CRYSTAL && !o->state && d < r + 0.6f) {
			o->state = 1; obj_set_done(o->idx); audio_play(SFX_SWITCH, 0.8f);
			fx_burst(c, 14, 0x80C0FF, 3, 0.25f, 0.7f, 1, 0);
		} else if (o->type == O_EYE && !o->state && kind == 1 && d < r + 0.6f) {
			o->state = 1; obj_set_done(o->idx); audio_play(SFX_SWITCH, 0.9f);
			fx_burst(c, 14, 0xFF6040, 3, 0.25f, 0.7f, 1, 0);
		} else if (o->type == O_POT && d < r + 0.5f) {
			o->alive = 0;
			fx_burst(c, 10, 0xB08060, 3, 0.2f, 0.6f, 0, 12);
			audio_play(SFX_HIT, 0.4f);
			float k = frand();
			int pick = -1;
			if (game_has(IT_BOW) && k < 0.35f) pick = 'a';
			else if (game_has(IT_BOMB) && k < 0.6f) pick = 'B';
			else if (k < 0.85f) pick = 'g';
			if (pick >= 0) {
				Obj* q = obj_add(O_PICKUP, o->cx, o->cz);
				if (q) { q->p = o->p; q->param = pick; }
			}
		} else if (o->type == O_CRACK && kind == 2 && distXZ(o->p, p) < r + 1.2f) {
			o->alive = 0; obj_set_done(o->idx); lvl_set_type(o->cx, o->cz, C_FLOOR);
			fx_burst(v3add(o->p, v3(0, 1.5f, 0)), 24, 0x908070, 5, 0.4f, 1.0f, 0, 10);
			audio_play(SFX_SECRET, 0.9f);
		}
	}
}

void game_explosion(V3 p, float r, float dmg) {
	audio_play(SFX_EXPLODE, 1.0f);
	fx_burst(p, 18, 0xFF9030, 6, 0.6f, 0.5f, 1, -2);
	fx_flash(p, 3.2f, 0xFFE0A0);
	fx_ring(v3(p.x, lvl_ground(p.x, p.z) + 0.1f, p.z), r * 1.3f, 0xFFB060);
	fx_smoke(p, 10, 0x302820, 1.2f);
	fx_spark(p, 16, 0xFFD080, 9);
	g.cam.shake = fmaxf(g.cam.shake, 0.5f);
	for (int i = 0; i < g.nact; i++) {
		Actor* a = &g.act[i];
		if (!a->alive || a->type == A_NPC) continue;
		if (v3len(v3sub(a->p, p)) < r + 0.8f) enemy_damage(a, dmg, 60, p, 2);
	}
	if (v3len(v3sub(g.pl.p, p)) < r) player_damage(dmg * 0.5f, p, 1, 6);
	game_hit_objects(p, r, 2);
}

int game_hook_target(V3 from, float yaw, V3* out, int* objIdx, int* actIdx) {
	float best = 1e9f; int found = 0;
	*objIdx = -1; *actIdx = -1;
	for (int i = 0; i < g.nob; i++) {
		Obj* o = &g.ob[i];
		if (!o->alive || o->type != O_HOOK) continue;
		V3 t = v3add(o->p, v3(0, 2.4f, 0));
		float d = distXZ(t, from);
		if (d > 16 || d < 1.5f) continue;
		float da = fabsf(wrapAngle(yawTo(from, t) - yaw));
		if (da > 0.45f) continue;
		float score = d + da * 10;
		if (score < best) { best = score; *out = t; *objIdx = i; found = 1; }
	}
	if (!found) {
		for (int i = 0; i < g.nact; i++) {
			Actor* a = &g.act[i];
			if (!a->alive || a->type == A_NPC) continue;
			float d = distXZ(a->p, from);
			if (d > 14) continue;
			float da = fabsf(wrapAngle(yawTo(from, a->p) - yaw));
			if (da > 0.35f) continue;
			if (d < best) { best = d; *out = v3add(a->p, v3(0, a->type == A_COLOSSUS ? 4.5f : 1.0f, 0)); *actIdx = i; found = 1; }
		}
	}
	return found;
}

// ------------------------------------------------------------------ Objekte aktualisieren
static void groupsUpdate(void) {
	for (int grp = 1; grp <= 9; grp++) {
		int any = 0, all = 1, gates = 0, closed = 0;
		for (int i = 0; i < g.nob; i++) {
			Obj* o = &g.ob[i];
			if (o->group != grp) continue;
			if (o->type == O_GATE) { gates++; if (!o->state) closed++; continue; }
			any = 1;
			if (!o->state) all = 0;
		}
		if (!gates || !closed) continue;
		int open = 0;
		if (any) open = all;
		else {
			// Kampftor: alle Gegner im Umkreis besiegt
			open = 1; int near = 0;
			for (int i = 0; i < g.nob && open; i++) {
				Obj* o = &g.ob[i];
				if (o->group != grp || o->type != O_GATE) continue;
				if (distXZ(o->p, g.pl.p) < 18) near = 1;
				for (int k = 0; k < g.nact; k++) {
					Actor* a = &g.act[k];
					if (a->alive && a->type != A_NPC && a->type < A_STAG && distXZ(a->p, o->p) < 18) { open = 0; break; }
				}
			}
			if (!near) open = 0;
		}
		if (open) {
			for (int i = 0; i < g.nob; i++) {
				Obj* o = &g.ob[i];
				if (o->group != grp || o->type != O_GATE || o->state) continue;
				o->state = 1; o->t = 0; obj_set_done(o->idx); lvl_set_type(o->cx, o->cz, C_FLOOR);
			}
			audio_play(SFX_SECRET, 0.8f);
			game_msg("Ein Tor hat sich geöffnet.");
		}
	}
}

static void objectsUpdate(float dt) {
	Player* p = &g.pl;
	for (int i = 0; i < g.nob; i++) {
		Obj* o = &g.ob[i];
		if (!o->alive) continue;
		o->t += dt;
		switch (o->type) {
		case O_CHEST:
			if (o->state == 1) {
				o->anim = fminf(1, o->anim + dt * 2.0f);
				if (o->anim >= 1 && o->t > 0.6f) { o->state = 2; giveItem(o->param); }
			}
			break;
		case O_DOOR: case O_BOSSDOOR: case O_GATE: case O_SEALGATE:
			if (o->state) o->anim = fminf(1, o->anim + dt * 0.9f);
			if (o->type == O_SEALGATE && !o->state && g.sv.seals == 7 && distXZ(o->p, p->p) < 14) {
				o->state = 1; obj_set_done(o->idx); lvl_set_type(o->cx, o->cz, C_FLOOR);
				audio_play(SFX_SECRET, 1.0f); g.cam.shake = 0.6f;
				game_msg("Die drei Siegel leuchten. Der Weg zum Spiegelturm ist frei.");
			}
			break;
		case O_PLATE: {
			int on = 0;
			for (int k = 0; k < g.nob; k++) if (g.ob[k].alive && g.ob[k].type == O_BLOCK && g.ob[k].cx == o->cx && g.ob[k].cz == o->cz && g.ob[k].anim <= 0) on = 1;
			if (on && !o->state) { o->state = 1; obj_set_done(o->idx); audio_play(SFX_SWITCH, 0.8f); }
		} break;
		case O_BLOCK:
			if (o->anim > 0) {
				o->anim = fmaxf(0, o->anim - dt * 2.0f);
				float k = 1 - o->anim;
				V3 from = v3((o->param >> 8) * CS + CS * 0.5f, o->p.y, (o->param & 255) * CS + CS * 0.5f);
				V3 to = lvl_center(o->cx, o->cz); to.y = o->p.y;
				o->p = v3lerp(from, to, smooth01(k));
				if (o->anim <= 0) { o->p = to; lvl_set_type(from.x / CS, from.z / CS, C_FLOOR); }
			}
			break;
		case O_WARP:
			if (lvl_cx(p->p.x) == o->cx && lvl_cx(p->p.z) == o->cz && g.pendMap < 0 && p->st != PS_DEAD) {
				const WarpDef* w = &g_lv.def->warps[o->param];
				g.pendMap = w->map; g.pendWarp = w->idx; g.pendMode = SP_WARP; g.fadeDir = 1;
			}
			break;
		case O_PORTAL:
			if (distXZ(o->p, p->p) < 1.2f && g.pendMap < 0 && o->t > 1.0f) {
				// zurueck zum Eingang des Dungeons in der Oberwelt
				// Eingang dieses Dungeons in der Oberwelt: der Durchgang, der hierher fuehrt
				int w = 0;
				for (int k = 0; k < 4; k++) if (g_maps[MAP_OVER].warps[k].map == g_lv.id) { w = k; break; }
				g.pendMap = MAP_OVER; g.pendWarp = w; g.pendMode = SP_WARP; g.fadeDir = 1;
			}
			if (frand() < 0.3f) fx_part(v3add(o->p, v3(frs() * 0.8f, 0.2f, frs() * 0.8f)), v3(0, 2.0f, 0), 0x8060FF, 0.25f, 1.0f, 1, 0);
			break;
		case O_DROP:
			if (frand() < 0.25f) fx_part(v3add(o->p, v3(frs() * 0.3f, 0.3f, frs() * 0.3f)), v3(0, 1.2f, 0), 0x40FFA0, 0.18f, 1.0f, 1, 0);
			if (v3len(v3sub(o->p, p->p)) < 1.4f) {
				g.sv.glut += o->param; g.sv.dropAmt = 0; o->alive = 0;
				game_msg("Verlorene Glut zurückgewonnen");
				audio_play(SFX_GLUT, 0.9f);
				fx_burst(o->p, 20, 0x40FFA0, 3, 0.2f, 0.8f, 1, 0);
			}
			break;
		case O_PICKUP:
			if (o->t > 0.5f && distXZ(o->p, p->p) < 1.2f) {
				o->alive = 0;
				if (o->param == 'a') { g.sv.arrows += 5; game_msg("+5 Pfeile"); }
				else if (o->param == 'B') { g.sv.bombs += 2; game_msg("+2 Bomben"); }
				else { int v = 15 + (int)(frand() * 30); g.sv.glut += v; }
				audio_play(SFX_GLUT, 0.6f);
			}
			break;
		case O_SHRINE:
			if (frand() < 0.3f) fx_part(v3add(o->p, v3(frs() * 0.2f, 1.4f, frs() * 0.2f)), v3(frs() * 0.3f, 1.4f, frs() * 0.3f), 0xFFB050, 0.16f, 1.0f, 1, 0);
			break;
		case O_BRAZIER:
			if (frand() < 0.25f) fx_part(v3add(o->p, v3(frs() * 0.15f, 1.5f, frs() * 0.15f)), v3(frs() * 0.3f, 1.5f, frs() * 0.3f), 0xFF7020, 0.12f, 0.8f, 1, 0);
			break;
		}
	}
	groupsUpdate();
}

// Bloecke schieben: wird vom Spieler aufgerufen
int game_try_push(V3 dir, float dt) {
	static float pushT = 0;
	Player* p = &g.pl;
	int ax = fabsf(dir.x) > fabsf(dir.z) ? (dir.x > 0 ? 1 : -1) : 0;
	int az = ax ? 0 : (dir.z > 0 ? 1 : -1);
	int cx = lvl_cx(p->p.x) + ax, cz = lvl_cx(p->p.z) + az;
	for (int i = 0; i < g.nob; i++) {
		Obj* o = &g.ob[i];
		if (o->type != O_BLOCK || o->cx != cx || o->cz != cz || o->anim > 0) continue;
		// nah genug an der Blockflaeche?
		float edge = ax ? fabsf(p->p.x - o->p.x) : fabsf(p->p.z - o->p.z);
		float side = ax ? fabsf(p->p.z - o->p.z) : fabsf(p->p.x - o->p.x);
		if (edge > 1.75f || side > 0.7f) { pushT = 0; return 0; }
		pushT += dt;
		if (pushT < 0.45f) return 1;
		pushT = 0;
		Cell* n = lvl_cell(cx + ax, cz + az);
		Cell* me = lvl_cell(cx, cz);
		int blockedObj = 0;
		for (int k = 0; k < g.nob; k++) {
			Obj* q = &g.ob[k];
			if (q->alive && q->cx == cx + ax && q->cz == cz + az && q->type != O_PLATE) blockedObj = 1;
		}
		if (n->type != C_FLOOR || n->lvl != me->lvl || blockedObj) { audio_play(SFX_CLICK, 0.3f); return 1; }
		o->param = (o->cx << 8) | o->cz;
		o->cx += ax; o->cz += az; o->anim = 1;
		lvl_set_type(o->cx, o->cz, C_BLOCK);
		audio_play(SFX_DOOR, 0.5f);
		return 1;
	}
	pushT = 0;
	return 0;
}

// ------------------------------------------------------------------ Geschosse
static void projUpdate(float dt) {
	Player* pl = &g.pl;
	for (int i = 0; i < MAX_PROJ; i++) {
		Proj* q = &g.pr[i];
		if (!q->alive) continue;
		q->t += dt;
		if (q->type == PR_HOOK) continue; // vom Spieler gesteuert
		if (q->t > q->life) {
			if (q->type == PR_BOMB) game_explosion(q->p, game_skill(SK_BOMBS) ? 4.2f : 3.2f, game_skill(SK_BOMBS) ? 85 : 70);
			q->alive = 0; continue;
		}
		V3 old = q->p;
		float grav = q->type == PR_BOMB ? 16 : (q->type == PR_ARROW || q->type == PR_EARROW ? 3 : (q->type == PR_FIRE ? 9 : 0));
		q->v.y -= grav * dt;
		if (q->type == PR_ORB) {
			// leicht zielsuchend
			V3 to = v3norm(v3sub(v3add(pl->p, v3(0, 1.0f, 0)), q->p));
			V3 nv = v3add(v3scale(q->v, 1 - dt * 1.2f), v3scale(to, 9 * dt * 1.2f));
			q->v = nv;
		}
		q->p = v3mad(q->p, q->v, dt);
		if (q->type == PR_BOMB) {
			float gy = lvl_ground(q->p.x, q->p.z);
			if (q->p.y < gy + 0.25f) { q->p.y = gy + 0.25f; q->v.y = -q->v.y * 0.3f; q->v.x *= 0.6f; q->v.z *= 0.6f; }
			if (lvl_collide(&q->p, 0.25f, q->p.y - 0.25f)) { q->v.x *= -0.4f; q->v.z *= -0.4f; }
			if (frand() < 0.5f) fx_part(v3add(q->p, v3(0, 0.5f, 0)), v3(0, 1, 0), 0xFFC040, 0.1f, 0.3f, 1, 0);
			continue;
		}
		if (q->type == PR_ORB || q->type == PR_WAVE) fx_part(q->p, v3(0, 0.3f, 0), q->type == PR_ORB ? 0x6080FF : 0x9040FF, 0.35f, 0.35f, 1, 0);
		if (q->type == PR_BEAM) fx_part(v3add(q->p, v3(frs() * 0.4f, frs() * 0.2f, frs() * 0.4f)), v3(0, 0.4f, 0), 0xC0E8FF, 0.2f, 0.35f, 1, 0);
		if (q->type == PR_FIRE) fx_part(q->p, v3(0, 0.5f, 0), 0xFF6010, 0.5f, 0.4f, 1, 0);
		// Treffer
		if (q->owner == 0) {
			game_hit_objects(q->p, 0.3f, 1);
			for (int k = 0; k < g.nact; k++) {
				Actor* a = &g.act[k];
				if (!a->alive || a->type == A_NPC) continue;
				float rad = a->type == A_COLOSSUS ? 2.0f : (a->type == A_STAG ? 1.6f : 0.7f);
				float hgt = a->type == A_COLOSSUS ? 6.0f : (a->type == A_STAG ? 3.0f : 1.9f);
				if (distXZ(a->p, q->p) < rad && q->p.y > a->p.y && q->p.y < a->p.y + hgt) {
					enemy_damage(a, q->dmg, 8, old, 1);
					q->alive = 0; break;
				}
			}
			if (!q->alive) continue;
		} else {
			V3 c = v3add(pl->p, v3(0, 1.0f, 0));
			float r = q->type == PR_FIRE ? 1.2f : (q->type == PR_WAVE ? 0.9f : 0.6f);
			if (v3len(v3sub(c, q->p)) < r + 0.3f) {
				player_damage(q->dmg, old, q->type == PR_FIRE, q->type == PR_WAVE ? 4 : 2);
				if (q->type == PR_FIRE) fx_burst(q->p, 12, 0xFF7020, 4, 0.4f, 0.6f, 1, -1);
				q->alive = 0; continue;
			}
		}
		float tt;
		if (lvl_raycast(old, q->p, &tt) || q->p.y < -20) {
			if (q->type == PR_ARROW || q->type == PR_EARROW) { audio_play(SFX_ARROWHIT, 0.4f); fx_burst(old, 4, 0xC0B090, 2, 0.1f, 0.3f, 0, 8); }
			if (q->type == PR_FIRE) { fx_burst(old, 14, 0xFF7020, 4, 0.5f, 0.7f, 1, -1); if (v3len(v3sub(pl->p, old)) < 2.2f) player_damage(q->dmg * 0.6f, old, 1, 3); }
			q->alive = 0;
		}
	}
}

static void partUpdate(float dt) {
	V3 chest = v3add(g.pl.p, v3(0, 1.1f, 0));
	for (int i = 0; i < MAX_PART; i++) {
		Part* q = &g.pt[i];
		if (q->life <= 0) continue;
		q->life -= dt;
		switch (q->type) {
		case PT_GLUT: {
			// erst aufsteigen, dann zum Helden fliegen
			float age = q->max - q->life;
			if (age > 0.35f) {
				V3 d = v3sub(chest, q->p);
				float l = v3len(d);
				if (l < 0.4f) { q->life = 0; fx_flash(chest, 0.3f, 0x60FFC0); continue; }
				q->v = v3add(v3scale(q->v, 1 - dt * 4), v3scale(d, dt * 40 / (l + 0.5f)));
			} else q->v = v3scale(q->v, 1 - dt * 3);
		} break;
		case PT_LEAF:
			q->v.x += sinf(g.time * 3 + q->rot) * dt * 2; q->v.z += cosf(g.time * 2.3f + q->rot) * dt * 2;
			q->v = v3scale(q->v, 1 - dt * 1.5f); q->rot += dt * 3;
			break;
		case PT_SMOKE: q->v = v3scale(q->v, 1 - dt * 1.2f); break;
		default: break;
		}
		q->v.y -= q->grav * dt;
		q->p = v3mad(q->p, q->v, dt);
	}
}

// ------------------------------------------------------------------ Kamera
void cam_update(float dt, const Input* in) {
	Cam* c = &g.cam;
	Player* p = &g.pl;
	V3 focus = v3add(p->p, v3(0, 1.55f, 0));
	float wantDist = 5.4f;
	int bossNear = g.bossIdx >= 0 && g.act[g.bossIdx].alive && g.act[g.bossIdx].aware;
	if (bossNear) wantDist = g.act[g.bossIdx].type == A_COLOSSUS || g.act[g.bossIdx].type == A_STAG ? 7.5f : 6.2f;
	if (p->lock >= 0 && g.act[p->lock].alive) {
		Actor* a = &g.act[p->lock];
		V3 tp = a->p;
		float want = yawTo(p->p, tp);
		c->yaw = turnTo(c->yaw, want, dt * 6.0f);
		float d = distXZ(tp, p->p);
		float wp = 0.38f - clampf(d / 30, 0, 0.2f);
		c->pitch = lerpf(c->pitch, wp, dt * 4);
	} else {
		c->yaw -= in->cx * 2.7f * dt;
		c->pitch = clampf(c->pitch - in->cy * 1.7f * dt, -0.45f, 1.15f);
	}
	if (p->st == PS_BOW) { wantDist = 2.3f; }
	c->dist = lerpf(c->dist, wantDist, dt * 5);
	V3 f = v3(sinf(c->yaw) * cosf(c->pitch), -sinf(c->pitch), cosf(c->yaw) * cosf(c->pitch));
	V3 target = focus;
	if (p->st == PS_BOW) {
		V3 right = v3(-cosf(c->yaw), 0, sinf(c->yaw));
		target = v3add(focus, v3scale(right, -0.7f));
		f = v3(sinf(p->aimYaw) * cosf(p->aimPitch), sinf(p->aimPitch), cosf(p->aimYaw) * cosf(p->aimPitch));
		c->yaw = p->aimYaw; c->pitch = -p->aimPitch;
	}
	V3 eye = v3sub(target, v3scale(f, c->dist));
	float t;
	if (lvl_raycast(target, eye, &t)) eye = v3lerp(target, eye, fmaxf(0.12f, t - 0.06f));
	float gy = lvl_ground(eye.x, eye.z);
	if (eye.y < gy + 0.35f) eye.y = gy + 0.35f;
	if (p->st == PS_BOW) { c->eye = eye; c->target = v3add(eye, f); }
	else {
		c->eye = v3lerp(c->eye, eye, fminf(1, dt * 14));
		c->target = v3lerp(c->target, target, fminf(1, dt * 16));
		if (v3len(v3sub(c->eye, eye)) > 6) c->eye = eye;
	}
	c->fov = 58;
	if (c->shake > 0) c->shake = fmaxf(0, c->shake - dt * 1.8f);
}

// ------------------------------------------------------------------ Hauptschleife
void game_update(float dt, const Input* in) {
	g.time += dt;
	if (g.msgT > 0) g.msgT -= dt;
	if (g.bigT > 0) g.bigT -= dt;
	// Blende / Kartenwechsel
	if (g.fadeDir != 0) {
		g.fade = clampf(g.fade + g.fadeDir * dt * 2.5f, 0, 1);
		if (g.fadeDir > 0 && g.fade >= 1) {
			if (g.pendMap >= 0) {
				int m = g.pendMap;
				if (g.pl.st == PS_DEAD) { g.pl.hp = game_max_hp(); g.pl.sta = game_max_sta(); g.sv.flasks = g.sv.flasksMax; }
				game_enter_map(m, g.pendWarp, g.pendMode);
				if (g.pendMode == SP_SHRINE) game_rest();
				return;
			}
			g.fadeDir = -1;
		}
		if (g.fadeDir < 0 && g.fade <= 0) g.fadeDir = 0;
	}
	lumiUpdate(dt);
	if (g.cut) {
		cutUpdate(dt);
		partUpdate(dt);
		objectsUpdate(dt);
		return;
	}
	if (g.ui == UI_DIALOG || g.ui == UI_REST || g.ui == UI_ITEMGET || g.ui == UI_ENDING) {
		partUpdate(dt);
		objectsUpdate(0);
		cam_update(dt, in);
		return;
	}
	if (g.hitstop > 0) { g.hitstop -= dt; cam_update(dt, in); return; }
	g.sv.playTime += 0; // Spielzeit wird in main gezaehlt
	// Besuchte Zellen merken (Karte)
	{
		int cx = lvl_cx(g.pl.p.x), cz = lvl_cx(g.pl.p.z);
		for (int dz = -3; dz <= 3; dz++)
			for (int dx = -3; dx <= 3; dx++) {
				int x = cx + dx, z = cz + dz;
				if (x < 0 || z < 0 || x >= g_lv.w || z >= g_lv.h) continue;
				int bit = z * LMAX + x;
				g.sv.visited[g.sv.map][bit >> 3] |= 1 << (bit & 7);
			}
	}
	findInteract();
	player_update(dt, in);
	for (int i = 0; i < g.nact; i++) if (g.act[i].alive) enemy_update(&g.act[i], dt);
	// Figuren auseinanderschieben
	for (int i = 0; i < g.nact; i++) {
		Actor* a = &g.act[i];
		if (!a->alive || a->type == A_WISP) continue;
		float ra = a->type == A_COLOSSUS ? 2.2f : (a->type == A_STAG ? 1.5f : (a->type == A_KNIGHT ? 0.6f : 0.45f));
		float d = distXZ(a->p, g.pl.p), m = ra + 0.4f;
		if (d < m && d > 1e-3f && g.pl.st != PS_HOOKFLY) {
			V3 n = v3scale(v3(g.pl.p.x - a->p.x, 0, g.pl.p.z - a->p.z), 1 / d);
			float push = (m - d);
			float wp = a->type >= A_STAG && a->type <= A_COLOSSUS ? 1.0f : 0.5f;
			if (a->type == A_NPC) wp = 1.0f;
			g.pl.p = v3mad(g.pl.p, n, push * wp);
			a->p = v3mad(a->p, n, -push * (1 - wp));
			lvl_collide(&g.pl.p, 0.4f, g.pl.p.y);
		}
		for (int k = i + 1; k < g.nact; k++) {
			Actor* b = &g.act[k];
			if (!b->alive || b->type == A_WISP) continue;
			float dd = distXZ(a->p, b->p), mm = 0.9f;
			if (dd < mm && dd > 1e-3f) {
				V3 n = v3scale(v3(b->p.x - a->p.x, 0, b->p.z - a->p.z), 1 / dd);
				a->p = v3mad(a->p, n, -(mm - dd) * 0.5f);
				b->p = v3mad(b->p, n, (mm - dd) * 0.5f);
			}
		}
	}
	projUpdate(dt);
	partUpdate(dt);
	objectsUpdate(dt);
	cam_update(dt, in);
	// Boss besiegt? Belohnung
	if (g.bossIdx >= 0) {
		Actor* b = &g.act[g.bossIdx];
		if (!b->alive && b->hp <= 0 && !(g.sv.bossDead & (1 << (b->type - A_STAG)))) {
			g.sv.bossDead |= 1 << (b->type - A_STAG);
			if (b->type == A_UMBRA) {
				g.ui = UI_ENDING; g.sv.cleared = 1;
			} else {
				Obj* o = obj_add(O_REWARD, lvl_cx(b->home.x), lvl_cx(b->home.z));
				if (o) o->p = v3(b->home.x, lvl_ground(b->home.x, b->home.z), b->home.z);
			}
		}
	}
	// Tod
	if (g.pl.st == PS_DEAD) {
		g.deadT += dt;
		if (g.deadT > 3.2f && g.pendMap < 0) {
			g.pendMap = g.sv.shrineMap; g.pendWarp = g.sv.shrineIdx; g.pendMode = SP_SHRINE; g.fadeDir = 1;
		}
	} else g.deadT = 0;
}

const char* enemy_name(int type) {
	static const char* n[A_TYPES] = { "Hohlwicht", "Schattenhund", "Knochenschütze", "Steinwächter", "Irrlicht", "Knochendiener",
		"Der Dornenhirsch", "Die Knochenkönigin", "Der Glutkoloss", "Umbra, dein Schatten", "Schatten", "" };
	return n[type];
}
