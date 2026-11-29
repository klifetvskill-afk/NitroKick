#pragma once
enum {
	SFX_SWING, SFX_HIT, SFX_BLOCK, SFX_PARRY, SFX_ROLL, SFX_HURT, SFX_DIE, SFX_EDIE, SFX_CHEST, SFX_ITEM, SFX_DOOR,
	SFX_SWITCH, SFX_BOW, SFX_ARROWHIT, SFX_FUSE, SFX_EXPLODE, SFX_HOOK, SFX_HEAL, SFX_REST, SFX_GLUT, SFX_CLICK,
	SFX_ROAR, SFX_MAGIC, SFX_SECRET, SFX_HEAVY, SFX_STEP,
	SFX_V_ATK1, SFX_V_ATK2, SFX_V_ATK3, SFX_V_SPIN, SFX_V_HEAVY, SFX_V_ROLL, SFX_V_HURT, SFX_V_DIE, SFX_LUMI, SFX_LUMI_TALK, SFX_COUNT
};
enum { MUS_NONE, MUS_TITLE, MUS_OVER, MUS_DUNGEON, MUS_BOSS, MUS_FINAL, MUS_COUNT };
void audio_init(void);
void audio_exit(void);
void audio_set_enabled(int on);
void audio_play(int id, float vol);
void audio_music(int track);
void audio_update(void);   // pro Bild: Musik stueckweise erzeugen
