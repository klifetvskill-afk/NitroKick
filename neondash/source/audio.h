#pragma once
enum { SFX_COIN, SFX_JUMP, SFX_SLIDE, SFX_LANE, SFX_STUMBLE, SFX_CRASH, SFX_POWER, SFX_CLICK, SFX_ZONE, SFX_SHIELD, SFX_BUY, SFX_COUNT };
void audio_init(void);
void audio_exit(void);
void audio_play(int id, float vol);
void audio_set_enabled(int on);
void audio_music(int on);
