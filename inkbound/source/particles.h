/* particles.h - Particle System (dust, smoke, ink splats, sparks, debris, rings, text pops) */
#ifndef INK_PARTICLES_H
#define INK_PARTICLES_H
#include <stdint.h>

typedef enum {
	PT_DUST, PT_SMOKE, PT_INK, PT_SPARK, PT_STAR, PT_RING, PT_DEBRIS, PT_CONFETTI, PT_BUBBLE, PT_SPEEDLINE, PT_TEXT, PT_LEAF, PT_FLASH
} ParticleType;

void part_clear(void);
void part_spawn(ParticleType t, float x, float y, float vx, float vy, int life, float size, uint32_t color);
void part_burst(ParticleType t, float x, float y, int count, float speed, float size, uint32_t color);
void part_text(float x, float y, const char* txt, uint32_t color);
void part_update(void);
void part_draw(int foreground); /* draws in world space (ink transform must hold camera) */
int part_count(void);

#endif
