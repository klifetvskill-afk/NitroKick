#include "story.h"
#include <stdio.h>

const char* const g_intro[] = {
	"Veyra.",
	"Seit dem Tag, an dem die Sonne erlosch, ist Abend in der Welt. Und es wird nicht mehr Morgen.",
	"In jener Stunde löste sich dein Schatten von dir. Er nennt sich Umbra.",
	"Er stahl die drei Siegel des Lichts und verbarg sie in den alten Tempeln, bewacht von dem, was einst ihre Hüter waren.",
	"Ohne die Siegel bleibt die Finsternis für immer.",
	"Erwache, Kael.",
};
const int g_introN = sizeof(g_intro) / sizeof(g_intro[0]);

const char* const g_ending[] = {
	"Umbra sinkt in sich zusammen ... und gleitet zurück zu deinen Füßen.",
	"Wo er dich berührt, wird dein Schatten wieder still.",
	"Über Veyra löst sich die schwarze Scheibe langsam von der Sonne.",
	"Zum ersten Mal seit einer Ewigkeit wird es Morgen.",
	"Doch manchmal, wenn das Licht schräg fällt, fragst du dich,",
	"wer von euch beiden zurückgekehrt ist.",
	"UMBRA - Schatten von Veyra\nDanke fürs Spielen!",
};
const int g_endingN = sizeof(g_ending) / sizeof(g_ending[0]);

const char* story_npc_name(int npc) {
	static const char* n[] = { "Mira, Schreinhüterin", "Orrin, Händler", "Alter Totengräber", "Geist eines Ritters", "Geist einer Zofe", "Geist eines Schmieds", "Echo" };
	return npc >= 0 && npc < 7 ? n[npc] : "";
}

const char* story_hint(const SaveData* sv) {
	if (!(sv->seals & 1)) return "Ziel: Der Hain der Dornen im Westen";
	if (!(sv->seals & 2)) return "Ziel: Die Kristallgruft hinter dem Friedhof im Osten";
	if (!(sv->seals & 4)) return "Ziel: Die Aschefeste im Süden";
	if (!sv->cleared) return "Ziel: Der Spiegelturm im Norden";
	return "Veyra ist frei.";
}

int story_npc(int npc, SaveData* sv, const char** L) {
	int n = 0;
	int t = sv->talk[npc & 15]++;
	switch (npc) {
	case 0: // Mira
		if (sv->cleared) {
			L[n++] = "Die Sonne ... sie kehrt zurück.";
			L[n++] = "Du siehst müde aus, Kael. Aber dein Schatten liegt ruhig.";
			break;
		}
		if (t == 0) {
			L[n++] = "Du bist wach. Gut. Ich hatte schon gefürchtet, du würdest wie die anderen einfach ... verblassen.";
			L[n++] = "Ich bin Mira. Ich hüte diesen Lichtschrein, den letzten, der noch brennt.";
			L[n++] = "Dein Schatten hat sich von dir gelöst. Umbra. Er trägt dein Gesicht, dein Schwert - und keine Gnade.";
			L[n++] = "Er hat die drei Siegel geraubt: im Hain der Dornen, in der Kristallgruft und in der Aschefeste.";
			L[n++] = "Hol sie zurück. Nur mit allen drei öffnet sich das Tor zum Spiegelturm im Norden.";
			L[n++] = "Und Kael: Ruh dich an Lichtschreinen aus (A). Dort heilst du, füllst deine Tränenflaschen und stärkst dich mit Glut.";
			L[n++] = "Aber jede Rast weckt auch die Toten wieder auf. So ist das in dieser Dämmerung.";
			break;
		}
		if (sv->seals == 7) {
			L[n++] = "Alle drei Siegel ... ich spüre ihr Licht bis hierher.";
			L[n++] = "Der Spiegelturm erwartet dich. Umbra kennt jede deiner Bewegungen.";
			L[n++] = "Sei unberechenbar. Und wenn er zuschlägt: Schild im richtigen Moment (R) - dann ist er offen.";
		} else if (!(sv->seals & 1)) {
			L[n++] = "Der Hain der Dornen liegt im Westen, hinter dem Wald.";
			L[n++] = "Die Hohlwichte dort sind langsam. Weich aus (A antippen), dann schlag zu (B).";
			L[n++] = "Halte A gedrückt, um zu rennen. Und vergiss nicht: Schwere Schläge mit ZR, B halten für einen Wirbelschlag.";
		} else if (!(sv->seals & 2)) {
			L[n++] = "Hinter dem Friedhof im Osten liegt die Kristallgruft.";
			L[n++] = "Das Tor dort öffnet nur das steinerne Auge. Man sagt, ein Pfeil weckt es.";
		} else if (!(sv->seals & 4)) {
			L[n++] = "Die Aschefeste liegt im Süden, jenseits der Glutfelder.";
			L[n++] = "Der Weg ist verschüttet. Aber rissiges Gestein hält einer Bombe nicht stand.";
		} else {
			L[n++] = "Du hast zwei Siegel. Eines fehlt noch.";
		}
		if (t > 3 && sv->deaths > 5) L[n++] = "Du bist oft gefallen. Das ist keine Schande. Steh einfach wieder auf.";
		break;
	case 1: // Haendler
		if (t == 0) {
			L[n++] = "Ah, ein Lebendiger! Selten geworden.";
			L[n++] = "Ich bin Orrin. Ich handle mit dem, was die Dämmerung übrig lässt.";
		}
		L[n++] = "Glut gegen Ware. Sieh dir an, was ich habe.";
		break;
	case 2: // Totengraeber
		if (game_has(IT_BOW)) {
			L[n++] = "Das steinerne Auge über dem Friedhofstor ... es schläft.";
			L[n++] = "Halt Y für den Bogen, ziel mit dem Schiebepad und lass los. Mit L zielst du von allein auf Feinde.";
		} else {
			L[n++] = "Hier liegen sie alle. Und keiner will liegen bleiben.";
			L[n++] = "Das Tor zur Gruft öffnet nur das steinerne Auge da oben. Du wirst etwas brauchen, das weiter reicht als dein Schwert.";
		}
		break;
	case 3: // Ritter im Hain
		L[n++] = "Du ... bist kein Wicht. Gut.";
		L[n++] = "Der Hirsch, der diesen Hain bewacht, war einst sein Herz. Umbra hat ihn mit Dornen vergiftet.";
		L[n++] = "Wenn er anstürmt, lass ihn gegen die Säulen laufen. Und sein Auge ... ein Pfeil darin bringt ihn zu Fall.";
		break;
	case 4: // Zofe in der Gruft
		L[n++] = "Meine Königin ... sie schützt sich mit Knochen und Hass.";
		L[n++] = "Kein Schwert durchdringt ihre Barriere. Aber Feuer und Donner ... vielleicht.";
		break;
	case 5: // Schmied in der Feste
		L[n++] = "Der Koloss ... ich habe ihn geschmiedet, um die Feste zu schützen.";
		L[n++] = "Sein Stein ist zu hart für jede Klinge. Doch nach jedem Schlag liegt sein Glutkern offen.";
		L[n++] = "Reiß ihn mit einem Haken heraus, dann ist er verwundbar.";
		break;
	case 6: // Echo im Turm
		L[n++] = "\"Kael. Du hast mich gesucht.\"";
		L[n++] = "\"Ich bin all das, was du nicht sein wolltest. Ich bin nicht müde. Ich zweifle nicht.\"";
		L[n++] = "\"Komm nach oben. Lass uns sehen, wer von uns der Schatten ist.\"";
		break;
	}
	return n;
}
