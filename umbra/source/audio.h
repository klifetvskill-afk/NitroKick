#pragma once
enum {
	SFX_SWING, SFX_HIT, SFX_BLOCK, SFX_PARRY, SFX_ROLL, SFX_HURT, SFX_DIE, SFX_EDIE, SFX_CHEST, SFX_ITEM, SFX_DOOR,
	SFX_SWITCH, SFX_BOW, SFX_ARROWHIT, SFX_FUSE, SFX_EXPLODE, SFX_HOOK, SFX_HEAL, SFX_REST, SFX_GLUT, SFX_CLICK,
	SFX_ROAR, SFX_MAGIC, SFX_SECRET, SFX_HEAVY, SFX_STEP, SFX_COUNT
};
enum { MUS_NONE, MUS_TITLE, MUS_OVER, MUS_DUNGEON, MUS_BOSS, MUS_FINAL, MUS_COUNT };
void audio_init(void);
void audio_exit(void);
void audio_set_enabled(int on);
void audio_play(int id, float vol);
void audio_music(int track);
