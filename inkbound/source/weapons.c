/* weapons.c - Weapons and abilities */
#include "weapons.h"
#include "game.h"
#include "player.h"
#include "projectile.h"
#include "particles.h"
#include "audio.h"
#include "save.h"

const WeaponDef g_weaponDefs[4] = {
	{ "Quill Shot", "Straight ink shots. Reliable at any range.", 0, 8, 4.0f, "Ink Eel (piercing)" },
	{ "Splatter", "4-way spray. Brutal up close, short reach.", 4, 12, 2.1f, "Burst Blot (cluster)" },
	{ "Return Nib", "Boomerang nib. Pierces and hits again on return.", 4, 20, 3.0f, "Grand Nib (giant boomerang)" },
	{ "Ink Bomb", "Hold to charge, release for a heavy blot.", 5, 14, 4.0f, "Ink Comet (heavy)" },
};

float weapon_dmg_mul(int w) {
	int lv = g_save.weaponLevel[w];
	return 1.0f + 0.15f * (lv > 0 ? lv - 1 : 0);
}

static void muzzle(float* mx, float* my) {
	float cx = P.body.x, cy = P.body.y - (P.state == PS_DUCK ? 8 : 17);
	*mx = cx + P.aimX * 13; *my = cy + P.aimY * 13;
}

static void fire_flash(float x, float y) {
	part_spawn(PT_FLASH, x, y, 0, 0, 5, 5, C_WHITE);
	part_spawn(PT_INK, x, y, P.aimX * 1.5f + frange(-0.5f, 0.5f), P.aimY * 1.5f - 0.5f, 12, 1.2f, C_NAVY);
	P.shootAnim = 6;
	P.shotsFired++;
}

static int count_shots(ShotType t) { int n = 0; for (int i = 0; i < MAX_SHOTS; i++) n += g_shots[i].active && g_shots[i].type == t; return n; }

void weapon_update(int held, int released) {
	int w = P.weapon;
	float mul = weapon_dmg_mul(w);
	int delay = g_weaponDefs[w].fireDelay;
	if (P.fireTimer > 0) P.fireTimer--;
	float mx, my; muzzle(&mx, &my);
	float ax = P.aimX, ay = P.aimY;

	if (w == 3) { /* Ink Bomb: charge while held, fire on release */
		if (held) {
			P.charge++;
			if (P.charge == 40) { audio_sfx(SFX_CHARGE, 0.6f); part_spawn(PT_RING, mx, my, 0, 0, 14, 10, C_MUSTARD); }
			if (P.charge > 40 && (P.charge & 7) == 0) part_spawn(PT_SPARK, mx + frange(-6, 6), my + frange(-6, 6), 0, -0.5f, 10, 1.2f, C_MUSTARD);
		}
		if (released && P.fireTimer <= 0) {
			int full = P.charge >= 40;
			Shot* s = shot_spawn(SH_BOMB, mx, my, ax * (full ? 6.5f : 8.0f), ay * (full ? 6.5f : 8.0f), (full ? 30.0f : 4.0f) * mul);
			if (s) { s->r = full ? 9 : 3.5f; s->charge = full ? 1.0f : 0.0f; s->life = 70; if (full) { s->pierce = 0; } }
			audio_sfx(full ? SFX_BIGSHOT : SFX_SHOT, full ? 0.8f : 0.4f);
			fire_flash(mx, my);
			P.fireTimer = full ? 20 : delay;
			if (full) cam_shake(1.5f);
			P.charge = 0;
		}
		if (!held) P.charge = 0;
		return;
	}
	if (!held || P.fireTimer > 0) return;
	P.fireTimer = delay;
	switch (w) {
	case 0: {
		float off = (P.shotsFired & 1) ? 1.5f : -1.5f;
		Shot* s = shot_spawn(SH_QUILL, mx - ay * off, my + ax * off, ax * 9.5f, ay * 9.5f, g_weaponDefs[0].dmg * mul);
		if (s) { s->r = 3.5f; s->life = 55; }
		audio_sfx(SFX_SHOT, 0.35f);
	} break;
	case 1: {
		float base = atan2f(ay, ax);
		static const float spr[4] = { -0.30f, -0.10f, 0.10f, 0.30f };
		for (int k = 0; k < 4; k++) {
			float a = base + spr[k] + frange(-0.04f, 0.04f);
			Shot* s = shot_spawn(SH_SPLAT, mx, my, cosf(a) * 7.2f, sinf(a) * 7.2f, g_weaponDefs[1].dmg * mul);
			if (s) { s->r = 3; s->life = 15 + irand(3); }
		}
		audio_sfx(SFX_SPREAD, 0.4f);
	} break;
	case 2: {
		if (count_shots(SH_NIB) >= 3) { P.fireTimer = 2; return; }
		Shot* s = shot_spawn(SH_NIB, mx, my, ax * 7.5f, ay * 7.5f, g_weaponDefs[2].dmg * mul);
		if (s) { s->r = 6; s->life = 100; s->pierce = 1; s->hitEvery = 7; }
		audio_sfx(SFX_NIB, 0.4f);
	} break;
	}
	fire_flash(mx, my);
}

void weapon_fire_ex(void) {
	int w = P.weapon;
	float mul = weapon_dmg_mul(w);
	float mx, my; muzzle(&mx, &my);
	float ax = P.aimX, ay = P.aimY;
	Shot* s = NULL;
	switch (w) {
	case 0: s = shot_spawn(SH_EX_QUILL, mx, my, ax * 7, ay * 7, 7 * mul); if (s) { s->r = 9; s->pierce = 1; s->hitEvery = 6; s->life = 80; } break;
	case 1: s = shot_spawn(SH_EX_SPLAT, mx, my, ax * 6, ay * 6, 12 * mul); if (s) { s->r = 9; s->life = 34; } break;
	case 2: s = shot_spawn(SH_EX_NIB, mx, my, ax * 8, ay * 8, 5 * mul); if (s) { s->r = 12; s->pierce = 1; s->hitEvery = 5; s->life = 130; } break;
	case 3: s = shot_spawn(SH_EX_BOMB, mx, my, ax * 4.5f, ay * 4.5f, 40 * mul); if (s) { s->r = 12; s->life = 100; } break;
	}
	audio_sfx(SFX_EX, 0.8f);
	cam_shake(3);
	part_burst(PT_INK, mx, my, 10, 3, 2, C_NAVY);
	part_spawn(PT_RING, mx, my, 0, 0, 14, 18, C_INK);
	/* recoil */
	P.body.vx -= ax * 2.5f;
}

void weapon_fire_super(void) {
	float face = (float)P.facing;
	Shot* s = shot_spawn(SH_SUPER, P.body.x + face * 30, P.body.y - 50, face * 3.4f, 0, 12);
	if (s) { s->r = 46; s->pierce = 1; s->hitEvery = 4; s->life = 150; }
	audio_sfx(SFX_SUPER, 1.0f);
	cam_shake(6);
	part_burst(PT_INK, P.body.x, P.body.y - 20, 24, 4, 2.5f, C_NAVY);
	part_text(P.body.x, P.body.y - 60, "INK TSUNAMI!", C_MUSTARD);
	G.stats.supers++;
}

void weapon_draw_icon(int w, float x, float y, float s) {
	ink_push(); ink_translate(x, y); ink_scale(s, s);
	switch (w) {
	case 0:
		ink_ellipse(-3, 0, 8, 3.5f, C_NAVY, 1.2f); ink_ellipse(3, 0, 4.5f, 4.5f, C_BLUE, 1.0f); ink_dot(2, -1.5f, 1.4f, C_WHITE); break;
	case 1:
		for (int k = 0; k < 4; k++) { float a = -0.5f + k * 0.33f; ink_circle(cosf(a) * 8 - 3, sinf(a) * 8, 3, C_NAVY, 1.0f); }
		break;
	case 2: ink_tri(-8, -6, 9, 0, -8, 6, C_MUSTARD, 1.3f); ink_line(-4, 0, 6, 0, 1, C_INK); ink_dot(-4, 0, 1.6f, C_INK); break;
	case 3: ink_circle(0, 1, 7, C_NAVY, 1.4f); ink_shine(-2.5f, -2, 2); ink_rect(-1.5f, -9, 3, 4, C_MUSTARD, 1); break;
	}
	ink_pop();
}
