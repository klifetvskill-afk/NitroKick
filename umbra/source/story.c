// Texte: Einleitung, Dialoge (Lumi spricht fuer Kael), Hinweise, Abspann
#include "story.h"
#include <stdio.h>

const char* const g_intro[] = {
	"Veyra.",
	"Seit dem Tag, an dem die Sonne erlosch, ist Abend in der Welt. Und es wird nicht mehr Morgen.",
	"In jener Stunde löste sich ein Schatten von seinem Träger. Er nennt sich Umbra.",
	"Er stahl die drei Siegel des Lichts und verbarg sie in den alten Tempeln, bewacht von dem, was einst ihre Hüter waren.",
	"Ohne die Siegel bleibt die Finsternis für immer.",
	"Am letzten Lichtschrein von Veyra schläft ein Junge ...",
};
const int g_introN = sizeof(g_intro) / sizeof(g_intro[0]);

const char* const g_ending[] = {
	"Umbra sinkt in sich zusammen ... und gleitet zurück zu Kaels Füßen.",
	"Wo er ihn berührt, wird der Schatten wieder still.",
	"Über Veyra löst sich die schwarze Scheibe langsam von der Sonne.",
	"\"Kael! Sieh doch! Es wird ... es wird Morgen!\"",
	"Zum ersten Mal seit einer Ewigkeit fällt warmes Licht über das Land.",
	"Und manchmal, wenn es schräg fällt, scheint Kaels Schatten ihm kurz zuzunicken.",
	"UMBRA - Schatten von Veyra\nDanke fürs Spielen!",
};
const int g_endingN = sizeof(g_ending) / sizeof(g_ending[0]);

const char* story_npc_name(int npc) {
	static const char* n[] = { "Mira, Schreinhüterin", "Orrin, Händler", "Alter Totengräber", "Geist eines Ritters", "Geist einer Zofe", "Geist eines Schmieds", "Echo" };
	if (npc == SPK_LUMI) return "Lumi";
	return npc >= 0 && npc < 7 ? n[npc] : "";
}

const char* story_hint(const SaveData* sv) {
	if (!(sv->seals & 1)) return "Ziel: Der Hain der Dornen im Westen";
	if (!(sv->seals & 2)) return "Ziel: Die Kristallgruft hinter dem Friedhof im Osten";
	if (!(sv->seals & 4)) return "Ziel: Die Aschefeste im Süden";
	if (!sv->cleared) return "Ziel: Der Spiegelturm im Norden";
	return "Veyra ist frei.";
}

#define L(sp, txt) do { lines[n] = (txt); speakers[n] = (sp); n++; } while (0)
#define LU SPK_LUMI

int story_wake(const char** lines, int* speakers) {
	int n = 0;
	L(LU, "Hey! Hey, aufwachen! ... Puh. Du lebst noch.");
	L(LU, "Ich bin Lumi. Ein Funke aus diesem Lichtschrein, der letzte, der noch glimmt.");
	L(LU, "Und du bist Kael, oder? Mira hat gesagt, du würdest irgendwann aufwachen. Sie wartet da drüben.");
	L(LU, "Keine Sorge, du musst nicht reden. Das mach ich. Du bist ja eher der ... schweigsame Typ.");
	L(LU, "Wenn du nicht weiterweißt: Steuerkreuz nach oben. Dann sag ich dir, was ich denke!");
	return n;
}

const char* story_enemy_tip(int type) {
	switch (type) {
	case A_HUSK: return "Ein Hohlwicht! Langsam, aber er schlägt fest zu. Ausweichen, dann zuschlagen!";
	case A_HOUND: return "Schattenhunde springen dich an. Schild hoch (R) oder anvisieren (L) und mit A zur Seite rollen!";
	case A_ARCHER: return "Ein Knochenschütze! Lauf im Zickzack auf ihn zu, aus der Nähe ist er schwach.";
	case A_KNIGHT: return "Ein Steinwächter. Sein Schild blockt alles von vorn. Schwere Schläge (ZR) oder Wirbel!";
	case A_WISP: return "Ein Irrlicht! Es explodiert, wenn es dir zu nahe kommt. Schnell zuschlagen!";
	default: return NULL;
	}
}

int story_lumi(const SaveData* sv, int map, int ctx, const char** lines, int* speakers) {
	int n = 0;
	switch (ctx) {
	case LC_LOWHP: L(LU, "Kael, du blutest! Trink eine Träne (X), bevor es zu spät ist!"); return n;
	case LC_BOSS_DOOR:
		if (sv->bigKey & (1 << map)) L(LU, "Hinter dieser Tür ... da ist etwas Riesiges. Ich spür es bis hierher. Bereit?");
		else L(LU, "So ein dickes Siegel ... dafür brauchen wir den großen Schlüssel. Der muss hier irgendwo in einer Truhe liegen.");
		return n;
	case LC_KEY: L(LU, "Wir haben einen kleinen Schlüssel! Irgendwo ist eine verschlossene Tür."); return n;
	case LC_EYE: L(LU, "Dieses steinerne Auge da oben ... es starrt so. Vielleicht weckt es ein Treffer aus der Ferne?"); return n;
	case LC_HOOK: L(LU, "Siehst du den goldenen Pfosten? Mit dem Enterhaken (Y) kommen wir da rüber!"); return n;
	case LC_CRACK: L(LU, "Die Wand hier hat Risse. Die hält bestimmt keine Bombe aus!"); return n;
	case LC_BLOCK: L(LU, "Der Steinblock sieht verschiebbar aus. Lauf einfach dagegen. Vielleicht gehört er auf die Platte?"); return n;
	}
	switch (map) {
	case MAP_OVER:
		if (!(sv->seals & 1)) { L(LU, "Mira sagte: Westen, hinter dem Wald. Der Hain der Dornen."); L(LU, "Halt A gedrückt zum Rennen. Und wenn's brenzlig wird: kurz A tippen zum Ausweichen!"); }
		else if (!(sv->seals & 2)) { L(LU, "Der Friedhof im Osten! Das Tor dort hat ein Auge aus Stein. Mit dem Bogen könnten wir es wecken."); }
		else if (!(sv->seals & 4)) { L(LU, "Die Aschefeste im Süden ... der Weg ist verschüttet. Aber wir haben ja Bomben!"); }
		else if (!sv->cleared) { L(LU, "Alle drei Siegel! Der Spiegelturm im Norden steht offen."); L(LU, "Kael ... Umbra kennt jede deiner Bewegungen. Sei unberechenbar. Und denk an die Parade (R im richtigen Moment)!"); }
		else L(LU, "Es ist Morgen, Kael. Einfach ... Morgen.");
		break;
	case MAP_FOREST:
		if (!(sv->items & 1)) L(LU, "Dieser Hain ist voller Dornen. Irgendwo hier liegt bestimmt etwas, das weiter reicht als dein Schwert.");
		else if (!(sv->bigKey & (1 << map))) L(LU, "Mit dem Bogen (Y) können wir die steinernen Augen wecken! Halt Y, ziel, lass los.");
		else L(LU, "Der Dornenhirsch ... lass ihn gegen Bäume oder Wände rennen. Und ein Pfeil ins Auge, wenn er anstürmt!");
		break;
	case MAP_CRYPT:
		if (!(sv->items & 2)) L(LU, "Brr, Kristalle und Knochen. Schlag auf die Kristallschalter, die öffnen Gitter!");
		else if (!(sv->bigKey & (1 << map))) L(LU, "Bomben! Damit sprengen wir rissige Wände. Wirf mit Y, dann schnell weg!");
		else L(LU, "Die Knochenkönigin versteckt sich hinter einer Barriere. Schwerter prallen ab, aber eine Bombe ...");
		break;
	case MAP_ASH:
		if (!(sv->items & 4)) L(LU, "Heiß hier! Pass auf die Lava auf. Irgendwo muss es einen Weg über die Glutkluft geben.");
		else if (!(sv->bigKey & (1 << map))) L(LU, "Mit dem Enterhaken ziehen wir uns an goldene Pfosten. Ziel und drück Y!");
		else L(LU, "Der Koloss ist aus Stein. Aber nach jedem Hieb liegt sein Glutkern frei. Haken dran!");
		break;
	case MAP_TOWER:
		L(LU, "Spiegel überall ... ich mag das nicht. Jeder davon zeigt dich, Kael. Aber nicht immer so, wie du bist.");
		L(LU, "Umbra wehrt Angriffe ab und weicht aus. Wenn er zuschlägt: Schild im richtigen Moment, dann ist er offen!");
		break;
	}
	return n;
}

int story_npc(int npc, SaveData* sv, const char** lines, int* speakers) {
	int n = 0;
	int t = sv->talk[npc & 15]++;
	switch (npc) {
	case 0: // Mira
		if (sv->cleared) {
			L(0, "Die Sonne ... sie kehrt zurück.");
			L(LU, "Wir haben's geschafft, Mira! Na ja, er hat's geschafft. Ich hab geleuchtet.");
			L(0, "Du siehst müde aus, Kael. Aber dein Schatten liegt ruhig.");
			break;
		}
		if (t == 0) {
			L(0, "Du bist wach. Gut. Ich hatte schon gefürchtet, du würdest wie die anderen einfach ... verblassen.");
			L(LU, "Er ist noch ein bisschen benommen. Aber er hört zu! Stimmt's, Kael?");
			L(0, "Ich bin Mira. Ich hüte diesen Lichtschrein. Und du, kleiner Funke, bist also aus ihm gesprungen.");
			L(0, "Kael, dein Schatten hat sich von dir gelöst. Umbra. Er trägt dein Gesicht, dein Schwert ... und keine Gnade.");
			L(0, "Er hat die drei Siegel des Lichts geraubt: im Hain der Dornen, in der Kristallgruft und in der Aschefeste.");
			L(LU, "Dann holen wir sie eben zurück! Wo fangen wir an?");
			L(0, "Im Westen, hinter dem Wald, liegt der Hain der Dornen. Erst wenn alle drei Siegel leuchten, öffnet sich der Spiegelturm im Norden.");
			L(0, "Ruht euch an den Lichtschreinen aus. Dort heilst du dich und stärkst dich mit Glut. Aber jede Rast weckt auch die Toten wieder.");
			L(LU, "Na wunderbar. ... Okay, Kael. Auf geht's!");
			break;
		}
		if (sv->seals == 7) {
			L(0, "Alle drei Siegel ... ich spüre ihr Licht bis hierher.");
			L(0, "Der Spiegelturm erwartet euch. Umbra kennt jede deiner Bewegungen, Kael.");
			L(LU, "Dann muss er sich eben wundern! Wir passen auf. Parade, Konter, wie geübt.");
		} else if (!(sv->seals & 1)) {
			L(0, "Der Hain der Dornen liegt im Westen, hinter dem Wald.");
			L(0, "Die Hohlwichte dort sind langsam. Weich aus, dann schlag zu.");
			L(LU, "B für Kombos, B halten für den Wirbel, ZR für einen schweren Schlag. Hab ich mir gemerkt!");
		} else if (!(sv->seals & 2)) {
			L(0, "Hinter dem Friedhof im Osten liegt die Kristallgruft.");
			L(0, "Das Tor dort öffnet nur das steinerne Auge.");
			L(LU, "Und wir haben einen Bogen! Das passt doch.");
		} else if (!(sv->seals & 4)) {
			L(0, "Die Aschefeste liegt im Süden, jenseits der Glutfelder.");
			L(0, "Der Weg ist verschüttet. Aber rissiges Gestein hält keiner Bombe stand.");
		} else {
			L(0, "Zwei Siegel habt ihr schon. Eines fehlt noch.");
		}
		if (t > 3 && sv->deaths > 5) L(0, "Du bist oft gefallen, Kael. Das ist keine Schande. Steh einfach wieder auf.");
		break;
	case 1: // Haendler
		if (t == 0) {
			L(1, "Ah, ein Lebendiger! Selten geworden. Und ein sprechendes Glühwürmchen.");
			L(LU, "Ich bin KEIN Glühwürmchen! Ich bin ein Lichtfunke!");
			L(1, "Natürlich, natürlich. Ich bin Orrin. Ich handle mit dem, was die Dämmerung übrig lässt.");
		}
		L(1, "Glut gegen Ware. Pfeile, Bomben ... und für die Mutigen auch Klingen und Schilde. Manches gebe ich erst her, wenn ihr ein Siegel zurückbringt.");
		break;
	case 2: // Totengraeber
		if (sv->items & 1) {
			L(2, "Das steinerne Auge über dem Friedhofstor ... es schläft.");
			L(LU, "Kael, halt Y für den Bogen, ziel und lass los! Mit L zielst du von allein.");
		} else {
			L(2, "Hier liegen sie alle. Und keiner will liegen bleiben.");
			L(2, "Das Tor zur Gruft öffnet nur das steinerne Auge da oben. Ihr braucht etwas, das weiter reicht als ein Schwert.");
			L(LU, "Na toll. Dann erst mal in den Hain, Kael.");
		}
		break;
	case 3: // Ritter im Hain
		L(3, "Du ... bist kein Wicht. Und dein Licht ... es wärmt.");
		L(LU, "Wer bist du? Was ist hier passiert?");
		L(3, "Ich habe diesen Hain bewacht. Der Hirsch, der ihn hütet, war einst sein Herz. Umbra hat ihn mit Dornen vergiftet.");
		L(3, "Wenn er anstürmt, lass ihn gegen Bäume laufen. Und sein Auge ... ein Pfeil darin bringt ihn zu Fall.");
		L(LU, "Danke ... ruh dich aus. Wir machen das.");
		break;
	case 4: // Zofe in der Gruft
		L(4, "Meine Königin ... sie schützt sich mit Knochen und Hass.");
		L(LU, "Gibt es einen Weg durch ihre Barriere?");
		L(4, "Kein Schwert durchdringt sie. Aber Feuer und Donner ... vielleicht.");
		break;
	case 5: // Schmied in der Feste
		L(5, "Der Koloss ... ich habe ihn geschmiedet, um die Feste zu schützen.");
		L(LU, "Und jetzt beschützt er sie vor uns. Super.");
		L(5, "Sein Stein ist zu hart für jede Klinge. Doch nach jedem Schlag liegt sein Glutkern offen. Reißt ihn mit einem Haken heraus!");
		break;
	case 6: // Echo im Turm
		L(6, "\"Kael. Du hast mich gesucht.\"");
		L(LU, "Das ist ... deine Stimme, Kael. Aber du hast nichts gesagt!");
		L(6, "\"Ich bin all das, was du nicht sein wolltest. Ich bin nicht müde. Ich zweifle nicht. Und ich brauche kein Licht, das für mich spricht.\"");
		L(LU, "Hey! Ich spreche, weil ich will!");
		L(6, "\"Kommt nach oben. Lasst uns sehen, wer von uns der Schatten ist.\"");
		break;
	}
	return n;
}
