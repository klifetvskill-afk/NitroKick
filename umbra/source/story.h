// Texte: Einleitung, NPC-Dialoge, Abspann
#pragma once
#include "game.h"
int story_npc(int npc, SaveData* sv, const char** lines);
extern const char* const g_intro[];
extern const int g_introN;
extern const char* const g_ending[];
extern const int g_endingN;
const char* story_npc_name(int npc);
const char* story_hint(const SaveData* sv);
