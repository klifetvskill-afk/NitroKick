// Kartendaten: ASCII-Raster + Tabellen (siehe maps.c fuer die Legende)
#pragma once

typedef struct { unsigned char map, idx; } WarpDef;

typedef struct {
	const char* name;
	int theme;
	const char* const* rows;
	const char* groups;   // Gruppe je Schalter (c, e, p) in Lesereihenfolge, '1'..'9'
	const char* chests;   // Inhalt je Truhe in Lesereihenfolge (siehe ITEM_*-Buchstaben)
	const WarpDef* warps; // Ziel je '>' in Lesereihenfolge
	const char* npcs;     // NPC-Kennung je 'N' in Lesereihenfolge
	int boss;             // Bosstyp fuer 'b'
	int music;
} MapDef;

enum { MAP_OVER, MAP_FOREST, MAP_CRYPT, MAP_ASH, MAP_TOWER, MAP_COUNT };

typedef struct {
	unsigned fog, skyTop, skyBot;
	unsigned ambient, sun;         // Lichtfarben
	float sunX, sunY, sunZ;        // Richtung zur Sonne
	float fogStart, fogEnd;
	int floorTex, wallTex, raisedTex, pathTex;
	float wallH, rough, wallRough;
	int outdoor;
	unsigned floorTint, wallTint;
} Theme;

enum { TH_OVER, TH_FOREST, TH_CRYPT, TH_ASH, TH_TOWER, TH_COUNT };
extern const Theme g_themes[TH_COUNT];
extern const MapDef g_maps[MAP_COUNT];
