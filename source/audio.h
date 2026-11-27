#pragma once
enum { SFX_HIT, SFX_BIGHIT, SFX_JUMP, SFX_GOAL, SFX_BEEP, SFX_GO, SFX_CLICK, SFX_PAD, SFX_WALL, SFX_DODGE, SFX_END, SFX_COUNT };
void audio_init(void);
void audio_exit(void);
void audio_play(int id, float vol);
void audio_set_enabled(int on);
void audio_boost(float level); // Dauerton fuer Boost (0 = aus)
