#!/bin/sh
# Baut die PC-Testprogramme (Logiktests und Screenshots)
cd "$(dirname "$0")"
SRC="../source/game.c ../source/player.c ../source/enemy.c ../source/level.c ../source/mesh.c ../source/models.c ../source/objmodels.c ../source/anim.c ../source/render.c ../source/maps.c ../source/story.c ../source/tex.c gfx_soft.c audio_stub.c"
CF="-O2 -Wall -Wno-unused-function ${CFLAGS_EXTRA}"
gcc $CF -o sim sim.c $SRC -lm && gcc $CF -o shots shots.c $SRC -lm
