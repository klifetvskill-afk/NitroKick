// Animation: Posen aus dem Spielzustand, weiches Ueberblenden, Nachschwingen
#pragma once
#include "game.h"
void anim_reset(void);
void anim_begin(void);              // einmal pro Bild vor dem Zeichnen
void anim_player(Pose* out);
void anim_actor(Actor* a, Pose* out);
void anim_quad(Actor* a, QPose* q);
