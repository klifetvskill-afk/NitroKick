// Texte: Einleitung, NPC-Dialoge, Abspann
#pragma once
#include "game.h"
int story_npc(int npc, SaveData* sv, const char** lines, int* speakers);
int story_lumi(const SaveData* sv, int map, int ctx, const char** lines, int* speakers);
int story_wake(const char** lines, int* speakers);
const char* story_enemy_tip(int type);
// Kontext fuer Lumis Hinweise
enum { LC_NONE, LC_BOSS_DOOR, LC_LOWHP, LC_KEY, LC_EYE, LC_HOOK, LC_CRACK, LC_BLOCK };
extern const char* const g_intro[];
extern const int g_introN;
extern const char* const g_ending[];
extern const int g_endingN;
const char* story_npc_name(int npc);
const char* story_hint(const SaveData* sv);
