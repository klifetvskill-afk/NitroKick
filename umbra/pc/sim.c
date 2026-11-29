// Logiktests ohne Grafik: Zufallseingaben, Raetsel, Gegenstaende, Bosse
#include "../source/game.h"
#include "../source/tex.h"
#include "../source/gfx.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FEHLER: %s\n", msg); fails++; } else printf("ok: %s\n", msg); } while (0)

static Input none;
static void skipCut(void) { g.cut = 0; g.pl.st = PS_MOVE; g.ui = UI_NONE; }
static void step(int frames, Input* in) { for (int i = 0; i < frames; i++) game_update(1 / 60.0f, in); }
static void placeAt(int cx, int cz, float yaw) {
	g.pl.p = lvl_center(cx, cz); g.pl.p.y = lvl_ground(g.pl.p.x, g.pl.p.z); g.pl.yaw = yaw; g.pl.st = PS_MOVE; g.pl.vy = 0;
	g.cam.yaw = yaw;
}
static Obj* findObj(int type, int nth) { for (int i = 0; i < g.nob; i++) if (g.ob[i].type == type && nth-- == 0) return &g.ob[i]; return NULL; }
static void killAll(void) { for (int i = 0; i < g.nact; i++) if (g.act[i].type != A_NPC) { g.act[i].alive = 0; } }
// zum Objekt laufen (Kamera zeigt nach yaw, Spieler bewegt sich nach vorn)
static void face(V3 t) { g.pl.yaw = yawTo(g.pl.p, t); g.cam.yaw = g.pl.yaw; }
static void press(unsigned k) { Input in = none; in.down = k; in.held = k; game_update(1 / 60.0f, &in); in.down = 0; in.held = 0; step(2, &in); }
static void tapA(void) { Input in = none; in.down = IN_A; in.held = IN_A; game_update(1 / 60.0f, &in); in.down = 0; in.held = 0; step(2, &in); }

static void fuzz(int map, int seconds, unsigned seed) {
	srand(seed);
	game_enter_map(map, 0, SP_WARP);
	g.sv.items = 7; g.sv.arrows = 50; g.sv.bombs = 30;
	Input in = none;
	for (int f = 0; f < seconds * 60; f++) {
		if (f % 20 == 0) {
			in.mx = (rand() % 200 - 100) / 100.0f; in.my = (rand() % 200 - 100) / 100.0f;
			in.cx = (rand() % 200 - 100) / 150.0f; in.cy = 0;
			in.held = rand() & (IN_A | IN_B | IN_R | IN_Y);
		}
		in.down = (rand() % 12 == 0) ? (1u << (rand() % 9)) : 0;
		if (in.down & IN_START) in.down = 0;
		game_update(1 / 60.0f, &in);
		if (g.ui == UI_DIALOG) game_dialog_next();
		if (g.ui == UI_REST || g.ui == UI_ITEMGET || g.ui == UI_SHOP) game_close_ui();
		if (g.pl.hp <= 0 && g.pl.st == PS_DEAD) { /* Tod wird von game_update behandelt */ }
		if (g.sv.map != map && g.fade <= 0) game_enter_map(map, 0, SP_WARP);
		if (!(g.pl.p.x == g.pl.p.x)) { printf("FEHLER: NaN-Position\n"); fails++; return; }
	}
	printf("ok: Zufallstest Karte %d (%d s), Tode %u\n", map, seconds, g.sv.deaths);
}

static int bossFight(int map, int bx, int bz, int useItems) {
	game_enter_map(map, 0, SP_WARP);
	g.sv.items = 7; g.sv.arrows = 99; g.sv.bombs = 99; g.sv.str = 30;
	Actor* b = &g.act[g.bossIdx];
	placeAt(bx, bz, PI);
	Input in = none;
	for (int f = 0; f < 60 * 240 && b->alive; f++) {
		g.pl.hp = game_max_hp(); // Test: unverwundbar
		if (g.pl.st == PS_DEAD) { g.pl.st = PS_MOVE; }
		if (g.pendMap >= 0) { g.pendMap = -1; g.fadeDir = 0; g.fade = 0; }
		float d = distXZ(b->p, g.pl.p);
		face(b->p);
		in = none;
		if (d > 2.5f + actor_radius(b)) in.my = 1;
		if (g.pl.lock < 0 && (f % 30) == 0) { in.down |= IN_L; }
		if (useItems == 1 && b->type == A_QUEEN && b->barrier > 0 && f % 90 == 0) { g.sv.curItem = IT_BOMB; in.down |= IN_Y; in.held |= IN_Y; }
		else if (useItems == 1 && b->type == A_COLOSSUS && b->aux > 0 && f % 20 == 0) { g.sv.curItem = IT_HOOK; in.down |= IN_Y; in.held |= IN_Y; }
		else if (f % 14 == 0) in.down |= IN_B;
		game_update(1 / 60.0f, &in);
		if (g.ui == UI_DIALOG || g.ui == UI_ITEMGET) game_close_ui();
	}
	if (b->alive) printf("  Boss lebt noch: hp %.0f/%.0f st %d aux %.2f\n", b->hp, b->maxhp, b->st, b->aux);
	return !b->alive || b->hp <= 0;
}

int main(void) {
	static unsigned atlas[TEX_SIZE * TEX_SIZE];
	tex_generate(atlas); gfx_tex_init(atlas); { static unsigned ext[64 * 64]; tex_generate_extra(1, ext); gfx_tex_extra(1, ext); tex_generate_extra(2, ext); gfx_tex_extra(2, ext); } models_init();
	memset(&none, 0, sizeof(none));
	game_new();
	{
		int sawDialog = 0;
		for (int f = 0; f < 60 * 12 && g.cut; f++) {
			game_update(1 / 60.0f, &none);
			if (g.ui == UI_DIALOG) { sawDialog = 1; if (g.dlgSp[g.dlgI] != SPK_LUMI) break; game_dialog_next(); }
		}
		CHECK(sawDialog && !g.cut && g.pl.st == PS_MOVE, "Erwachen: Lumi spricht, danach Steuerung frei");
		CHECK(v3len(v3sub(g.lumi.p, g.pl.p)) < 4, "Lumi folgt Kael");
	}
	CHECK(g.sv.map == MAP_OVER && g.pl.hp > 0, "Neues Spiel startet in Veyra");
	// Ausruhen am Schrein
	{
		Obj* s = findObj(O_SHRINE, 0);
		placeAt(s->cx, s->cz + 1, PI); face(s->p); step(2, &none);
		CHECK(g.interact >= 0 && g.interactKind == 4, "Schrein in Reichweite");
		tapA(); press(IN_A);
		CHECK(g.ui == UI_REST, "Ausruhen oeffnet das Schreinmenue");
		game_close_ui(); step(5, &none);
	}
	// NPC-Dialog
	{
		Actor* m = NULL; for (int i = 0; i < g.nact; i++) if (g.act[i].type == A_NPC && g.act[i].npc == 0) m = &g.act[i];
		placeAt(lvl_cx(m->p.x), lvl_cx(m->p.z) + 1, PI); face(m->p); step(2, &none);
		press(IN_A);
		CHECK(g.ui == UI_DIALOG && g.dlgN > 3, "Mira spricht");
		{ int lumiSpeaks = 0; for (int i = 0; i < g.dlgN; i++) if (g.dlgSp[i] == SPK_LUMI) lumiSpeaks = 1; CHECK(lumiSpeaks, "Lumi spricht fuer Kael"); }
		while (g.ui == UI_DIALOG) game_dialog_next();
	}
	// Lumi um Rat fragen
	{ game_lumi_talk(); CHECK(g.ui == UI_DIALOG && g.dlgSp[0] == SPK_LUMI, "Lumi gibt einen Hinweis"); while (g.ui == UI_DIALOG) game_dialog_next(); }
	// Rolle (A antippen) und Rennen (A halten)
	{
		placeAt(31, 34, PI); step(5, &none);
		Input in = none; in.down = IN_A; in.held = IN_A; game_update(1 / 60.0f, &in); in.down = 0; in.held = 0; game_update(1 / 60.0f, &in);
		CHECK(g.pl.st == PS_ROLL, "A antippen = Rolle");
		step(60, &none);
		in = none; in.my = 1; in.down = IN_A; in.held = IN_A; game_update(1 / 60.0f, &in); in.down = 0;
		for (int i = 0; i < 30; i++) game_update(1 / 60.0f, &in);
		CHECK(g.pl.st == PS_MOVE && g.pl.sprint, "A halten = Rennen");
		step(30, &none);
	}
	// Anvisiert + A: Seitenrolle, Sprung nach vorn, Rueckwaertssalto (Blick bleibt beim Ziel)
	{
		placeAt(31, 34, 0); step(5, &none);
		Actor* e = actor_spawn(A_HUSK, v3add(g.pl.p, v3(0, 0, 6.5f)));
		e->aware = 0; e->st = ES_IDLE;
		press(IN_L);
		CHECK(e && g.pl.lock == (int)(e - g.act), "L visiert den Gegner an");
		struct { float mx, my; int kind; const char* nm; } mv[4] = {
			{ 1, 0, RK_RIGHT, "Anvisiert + A rechts: Seitenrolle nach rechts" }, { -1, 0, RK_LEFT, "Anvisiert + A links: Seitenrolle nach links" },
			{ 0, 1, RK_HOP, "Anvisiert + A vorn: Sprung zum Ziel" }, { 0, -1, RK_FLIP, "Anvisiert + A hinten: Rueckwaertssalto" } };
		for (int k = 0; k < 4; k++) {
			g.pl.sta = 100; e->aware = 0; e->st = ES_IDLE;
			V3 p0 = g.pl.p, to = v3sub(e->p, p0); to.y = 0; to = v3norm(to);
			V3 right = v3(-to.z, 0, to.x);
			Input in = none; in.mx = mv[k].mx; in.my = mv[k].my; in.down = IN_A; in.held = IN_A;
			game_update(1 / 60.0f, &in); in.down = 0; in.held = 0; game_update(1 / 60.0f, &in);
			int kindOk = g.pl.st == PS_ROLL && g.pl.rollKind == mv[k].kind;
			int iframes = 0;
			for (int f = 0; f < 40; f++) { e->aware = 0; e->st = ES_IDLE; game_update(1 / 60.0f, &none); if (g.pl.iframe > 0) iframes++; }
			V3 d = v3sub(g.pl.p, p0);
			float fw = v3dot(d, to), sd = v3dot(d, right);
			float face = fabsf(wrapAngle(g.pl.yaw - yawTo(g.pl.p, e->p)));
			int dirOk = mv[k].kind == RK_RIGHT ? sd > 2.0f : mv[k].kind == RK_LEFT ? sd < -2.0f : mv[k].kind == RK_HOP ? fw > 2.0f : fw < -2.0f;
			CHECK(kindOk && dirOk && face < 0.35f && iframes > 10 && g.pl.st == PS_MOVE && g.pl.lock >= 0, mv[k].nm);
			if (!(kindOk && dirOk)) printf("   kind %d/%d fw %.2f sd %.2f face %.2f iframes %d\n", g.pl.rollKind, mv[k].kind, fw, sd, face, iframes);
			step(10, &none);
		}
		press(IN_L);
		CHECK(g.pl.lock < 0, "L loest das Anvisieren");
		{ Input in = none; in.mx = 1; in.down = IN_A; in.held = IN_A; game_update(1 / 60.0f, &in); in.down = 0; in.held = 0; game_update(1 / 60.0f, &in);
		  CHECK(g.pl.st == PS_ROLL && g.pl.rollKind == RK_ROLL, "Ohne Anvisieren bleibt es die normale Rolle"); }
		e->alive = 0; step(40, &none);
	}
	// Augenschalter am Friedhof mit Pfeil
	{
		g.sv.items |= 1 << IT_BOW; g.sv.arrows = 10; g.sv.curItem = IT_BOW;
		Obj* e = findObj(O_EYE, 0);
		{ const int dx[4] = { 0, 1, 0, -1 }, dz[4] = { 1, 0, -1, 0 }; int k = e->param, dist = 4;
		  while (dist > 1 && !lvl_is_floorlike(lvl_cell(e->cx + dx[k] * dist, e->cz + dz[k] * dist)->type)) dist--;
		  placeAt(e->cx + dx[k] * dist, e->cz + dz[k] * dist, 0); }
		step(5, &none);
		g.pl.lock = -1; face(e->p); g.cam.yaw = g.pl.yaw;
		Input in = none; in.down = IN_Y; in.held = IN_Y; game_update(1 / 60.0f, &in); in.down = 0;
		for (int i = 0; i < 30; i++) game_update(1 / 60.0f, &in);
		in.held = 0; step(90, &in);
		CHECK(e->state == 1, "Pfeil weckt das steinerne Auge");
		Obj* gt = findObj(O_GATE, 0);
		step(10, &none);
		CHECK(gt && gt->state == 1, "Friedhofstor oeffnet sich");
	}
	// Bombe gegen rissige Wand
	{
		g.sv.items |= 1 << IT_BOMB; g.sv.bombs = 5; g.sv.curItem = IT_BOMB;
		Obj* c = findObj(O_CRACK, 0);
		placeAt(c->cx - 1, c->cz - 2, 0); face(c->p);
		press(IN_Y); step(200, &none);
		CHECK(!c->alive && lvl_cell(c->cx, c->cz)->type == C_FLOOR, "Bombe sprengt rissige Wand");
	}
	// Hain: Schluesseltruhe, Tuer, Blockraetsel
	game_enter_map(MAP_FOREST, 0, SP_WARP);
	CHECK(g.sv.map == MAP_FOREST, "Durchgang in den Hain");
	killAll();
	{
		Obj* c = NULL; for (int i = 0; i < g.nob; i++) if (g.ob[i].type == O_CHEST && g.ob[i].param == 'k') c = &g.ob[i];
		Obj* gate = NULL; for (int i = 0; i < g.nob; i++) if (g.ob[i].type == O_GATE && g.ob[i].group == 1) gate = &g.ob[i];
		placeAt(c->cx + 3, c->cz + 2, -PI / 2);
		step(10, &none);
		// Kampfgitter: nach dem Sieg offen?
		CHECK(gate->state == 1 || lvl_cell(gate->cx, gate->cz)->type == C_FLOOR, "Kampfgitter oeffnet nach Sieg");
		placeAt(c->cx, c->cz + 1, PI); g.pl.p.z -= 0.5f; face(c->p); step(2, &none);
		press(IN_A); step(80, &none); game_close_ui(); step(60, &none);
		CHECK(g.sv.keys[MAP_FOREST] == 1, "Truhe gibt kleinen Schluessel");
		Obj* d = findObj(O_DOOR, 0);
		placeAt(d->cx - 1, d->cz, PI / 2); face(d->p); step(2, &none);
		press(IN_A); step(10, &none);
		CHECK(d->state == 1 && g.sv.keys[MAP_FOREST] == 0, "Tuer mit Schluessel geoeffnet");
		Obj* blk = findObj(O_BLOCK, 0); Obj* pl = findObj(O_PLATE, 0);
		for (int k = 0; k < 8 && blk->cz > pl->cz; k++) {
			placeAt(blk->cx, blk->cz + 1, PI); g.pl.p.z -= 0.6f;
			Input in = none; in.my = 1; g.cam.yaw = PI; g.pl.yaw = PI;
			for (int i = 0; i < 60; i++) game_update(1 / 60.0f, &in);
			step(40, &none);
		}
		step(30, &none);
		CHECK(pl->state == 1, "Block auf die Druckplatte geschoben");
		Obj* g2 = NULL; for (int i = 0; i < g.nob; i++) if (g.ob[i].type == O_GATE && g.ob[i].group == 2) g2 = &g.ob[i];
		CHECK(g2 && g2->state == 1, "Plattengitter geoeffnet");
	}
	// Hakenpfosten in der Aschefeste
	game_enter_map(MAP_ASH, 0, SP_WARP);
	killAll();
	{
		g.sv.items |= 1 << IT_HOOK; g.sv.curItem = IT_HOOK;
		Obj* post = NULL; for (int i = 0; i < g.nob; i++) if (g.ob[i].type == O_HOOK && g.ob[i].cz < 25) post = &g.ob[i];
		placeAt(post->cx, post->cz + 7, PI); face(post->p); step(3, &none);
		g.pl.lock = -1;
		press(IN_Y); step(120, &none);
		CHECK(g.pl.p.z < (post->cz + 1) * CS && g.pl.st != PS_FALL, "Enterhaken zieht ueber die Lava");
	}
	// Bosse (Spieler unverwundbar, stark)
	CHECK(bossFight(MAP_FOREST, 23, 12, 0), "Dornenhirsch besiegbar");
	{ int r = 0; for (int i = 0; i < g.nob; i++) if (g.ob[i].type == O_REWARD) r = 1; CHECK(r, "Siegel erscheint nach dem Hirsch"); }
	CHECK(bossFight(MAP_CRYPT, 24, 12, 1), "Knochenkoenigin besiegbar (Bomben)");
	CHECK(bossFight(MAP_ASH, 25, 14, 1), "Glutkoloss besiegbar (Haken)");
	CHECK(bossFight(MAP_TOWER, 19, 12, 0), "Umbra besiegbar");
	CHECK(g.ui == UI_ENDING, "Abspann nach Umbra");
	game_close_ui();
	// Ausruestung kaufen
	{
		game_new(); skipCut();
		float d0 = player_damage_out();
		g.sv.glut = 1000;
		CHECK(game_buy_sword(2) == -1, "Kristallklinge vor dem ersten Siegel gesperrt");
		CHECK(game_buy_sword(1) == 1 && g.sv.curSword == 1 && g.sv.glut == 200, "Dornenklinge gekauft und angelegt");
		CHECK(player_damage_out() > d0 * 1.2f, "Neue Klinge macht mehr Schaden");
		CHECK(game_buy_shield(1) == 0, "Zu wenig Glut fuer den Eisenschild");
		g.sv.glut = 5000; g.sv.seals = 3;
		CHECK(game_buy_shield(3) == 1 && g.sv.curShield == 3, "Turmschild nach zwei Siegeln kaufbar");
		CHECK(game_buy_sword(0) == 1 && g.sv.curSword == 0, "Alte Klinge wieder anlegen kostet nichts");
		// Angriff mit dem langsamen Glutbrecher trifft genau einmal pro Schlag
		g.sv.glut = 5000; game_buy_sword(3);
		placeAt(31, 34, 0); step(5, &none);
		Actor* a = actor_spawn(A_HUSK, v3add(g.pl.p, v3(0, 0, 1.4f)));
		a->hp = a->maxhp = 9999; a->aware = 1; a->st = ES_STAGGER; a->t = 0; a->aux2 = 99;
		float hp0 = a->hp;
		press(IN_B); step(60, &none);
		CHECK(a->hp < hp0 && hp0 - a->hp < player_damage_out() * 1.6f, "Glutbrecher trifft einmal pro Schlag");
		a->alive = 0;
	}
	// Skilltree
	{
		game_new(); skipCut();
		CHECK(g.sv.skillPts == 0, "Neues Spiel ohne Fähigkeitspunkte");
		g.sv.glut = 100000; game_level_up(0); game_level_up(2);
		CHECK(g.sv.skillPts == 2, "Stufenaufstieg gibt Fähigkeitspunkte");
		CHECK(game_learn_skill(SK_QUICKSPIN) == -1, "Stufe 2 erst nach Stufe 1");
		float d0 = player_damage_out();
		CHECK(game_learn_skill(SK_SHARP) == 1 && player_damage_out() > d0 * 1.09f, "Schärfe erhöht den Schaden");
		CHECK(game_learn_skill(SK_QUICKSPIN) == 1 && g.sv.skillPts == 0, "Schneller Wirbel gelernt, Punkte verbraucht");
		CHECK(game_learn_skill(SK_GUARD) == 0, "Ohne Punkte kein Lernen");
		g.sv.skillPts = 30;
		for (int k = SK_ROLLATK; k <= SK_BEAM; k++) game_learn_skill(k);
		for (int k = SK_GUARD; k <= SK_LASTWILL; k++) game_learn_skill(k);
		for (int k = SK_FLASK; k <= SK_REGEN; k++) game_learn_skill(k);
		CHECK(g.sv.skills == (1u << SK_COUNT) - 1, "Alle Fähigkeiten erlernbar");
		// Lichtwelle bei vollem Leben
		placeAt(31, 34, 0); step(5, &none);
		g.pl.hp = game_max_hp(); g.pl.sta = game_max_sta();
		{ Input in = none; in.down = IN_B; in.held = IN_B; game_update(1 / 60.0f, &in); in.down = 0; for (int i = 0; i < 40; i++) game_update(1 / 60.0f, &in); }
		step(5, &none);
		int beam = 0; for (int i = 0; i < MAX_PROJ; i++) if (g.pr[i].alive && g.pr[i].type == PR_BEAM) beam = 1;
		CHECK(g.pl.st == PS_SPIN || beam, "Wirbelschlag mit Lichtwelle");
		CHECK(beam, "Lichtwelle wird abgefeuert");
		step(90, &none);
		// Letzter Wille
		g.pl.hp = 5; g.pl.lastWillUsed = 0; g.pl.iframe = 0; g.pl.st = PS_MOVE;
		player_damage(999, v3add(g.pl.p, v3(0, 0, 1)), 1, 0);
		CHECK(g.pl.st != PS_DEAD && g.pl.hp >= 1, "Letzter Wille rettet einmal");
		g.pl.iframe = 0; step(90, &none); g.pl.iframe = 0; g.pl.st = PS_MOVE;
		player_damage(999, v3add(g.pl.p, v3(0, 0, 1)), 1, 0);
		CHECK(g.pl.st == PS_DEAD, "Zweiter tödlicher Treffer zählt");
		// Lichtgeist heilt ohne Feinde
		game_new(); skipCut(); g.sv.skills = (1u << SK_COUNT) - 1;
		killAll(); placeAt(31, 34, 0); g.pl.hp = 10;
		step(120, &none);
		CHECK(g.pl.hp > 13, "Lichtgeist heilt langsam");
	}
	// Tod und Glut
	{
		game_new(); skipCut();
		g.sv.glut = 500;
		placeAt(31, 34, 0);
		player_damage(9999, v3add(g.pl.p, v3(0, 0, 1)), 1, 0);
		CHECK(g.pl.st == PS_DEAD && g.sv.dropAmt == 500 && g.sv.glut == 0, "Tod laesst Glut fallen");
		step(60 * 5, &none);
		CHECK(g.pl.st != PS_DEAD && g.pl.hp > 0, "Wiederbelebung am Schrein");
		Obj* dr = findObj(O_DROP, 0);
		CHECK(dr != NULL, "Glutfleck liegt in der Welt");
		if (dr) { g.pl.p = dr->p; step(5, &none); CHECK(g.sv.glut == 500, "Glut zurueckgewonnen"); }
	}
	// Zufallstests auf allen Karten
	for (int m = 0; m < MAP_COUNT; m++) { game_new(); skipCut(); fuzz(m, 90, 100 + m); }
	printf("\n%s (%d Fehler)\n", fails ? "FEHLGESCHLAGEN" : "ALLES OK", fails);
	return fails ? 1 : 0;
}
