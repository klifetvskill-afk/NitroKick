// Kartendefinitionen und Themen. Die Raster selbst erzeugt tools/mapgen.py (maps_data.h).
#include "maps.h"
#include "mesh.h"
#include "game.h"
#include "audio.h"
#include "maps_data.h"

const Theme g_themes[TH_COUNT] = {
	// fog       skyTop    skyBot    ambient   sun       sunX  sunY  sunZ  fogS fogE floor     wall      raised    path      wallH rough wallRough outdoor floorTint wallTint
	{ 0x2C2234, 0x0E0A18, 0x6A3434, 0x585270, 0xB07050, -0.3f, 0.45f, -0.8f, 16, 72, TX_GRASS, TX_ROCK, TX_GRASS, TX_DIRT, 7.0f, 0.45f, 1.6f, 1, 0xB0B0A0, 0xB8B0B0 },
	{ 0x0C1810, 0, 0, 0x3C5444, 0, 0, 1, 0, 9, 42, TX_FLAG, TX_MOSS, TX_GRASS, TX_DIRT, 5.5f, 0, 0, 0, 0xC0CCB0, 0xD0D8C0 },
	{ 0x080C18, 0, 0, 0x384060, 0, 0, 1, 0, 9, 40, TX_FLAG, TX_BRICK, TX_CRYSTAL, TX_FLAG, 5.5f, 0, 0, 0, 0xB0B8D8, 0xA8B0D0 },
	{ 0x1C0C06, 0, 0, 0x4C342A, 0, 0, 1, 0, 10, 44, TX_ASH, TX_BRICK, TX_ASH, TX_ASH, 6.0f, 0, 0, 0, 0xB0A098, 0x907868 },
	{ 0x0A0612, 0, 0, 0x3E3658, 0, 0, 1, 0, 11, 48, TX_OBSID, TX_OBSID, TX_OBSID, TX_OBSID, 7.0f, 0, 0, 0, 0xE0D8F0, 0xD0C8E8 },
};

const MapDef g_maps[MAP_COUNT] = {
	{ "Veyra - Daemmerland", TH_OVER, map_over_rows, map_over_groups, map_over_chests, map_over_warps, map_over_npcs, 0, MUS_OVER },
	{ "Hain der Dornen", TH_FOREST, map_forest_rows, map_forest_groups, map_forest_chests, map_forest_warps, map_forest_npcs, A_STAG, MUS_DUNGEON },
	{ "Kristallgruft", TH_CRYPT, map_crypt_rows, map_crypt_groups, map_crypt_chests, map_crypt_warps, map_crypt_npcs, A_QUEEN, MUS_DUNGEON },
	{ "Aschefeste", TH_ASH, map_ash_rows, map_ash_groups, map_ash_chests, map_ash_warps, map_ash_npcs, A_COLOSSUS, MUS_DUNGEON },
	{ "Spiegelturm", TH_TOWER, map_tower_rows, map_tower_groups, map_tower_chests, map_tower_warps, map_tower_npcs, A_UMBRA, MUS_DUNGEON },
};
