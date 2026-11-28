/*
 * weapons.h - weapon definitions, firing logic, EX shots and the super.
 *   0 Quill Shot   : straight, medium damage, fast rate (default)
 *   1 Splatter     : 4-way spread, short range, high close-range damage
 *   2 Return Nib   : boomerang, pierces, hits multiple times on the way back
 *   3 Ink Bomb     : hold to charge, release -> heavy shot, slow rate
 */
#ifndef INK_WEAPONS_H
#define INK_WEAPONS_H

typedef struct {
	const char* name;
	const char* desc;
	int cost;          /* shop price in coins (0 = starter) */
	int fireDelay;
	float dmg;
	const char* exName;
} WeaponDef;

extern const WeaponDef g_weaponDefs[4];

float weapon_dmg_mul(int w);
void weapon_update(int shootHeld, int shootReleased);
void weapon_fire_ex(void);
void weapon_fire_super(void);
void weapon_draw_icon(int w, float x, float y, float s); /* UI icon */

#endif
