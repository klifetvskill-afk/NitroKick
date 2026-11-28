/* player.c - Player Controller (state machine) and Nibs' animation */
#include "player.h"
#include "game.h"
#include "projectile.h"
#include "particles.h"
#include "weapons.h"
#include "audio.h"
#include "save.h"

Player P;

#define RUN_SPEED   2.25f
#define JUMP_VEL    -6.5f
#define DJUMP_VEL   -5.7f
#define DASH_SPEED  5.4f
#define DASH_TIME   13
#define MAX_FALL    7.0f
#define STAND_H     26.0f
#define DUCK_H      15.0f

void player_reset(float x, float y, int fullHp) {
	int weapon = P.weapon;
	float energy = P.energy;
	memset(&P, 0, sizeof(P));
	P.body.x = x; P.body.y = y; P.body.w = 12; P.body.h = STAND_H; P.body.ground = -1;
	P.facing = 1; P.aimX = 1; P.aimY = 0;
	P.maxHp = 3 + (charm_on(CHARM_HEART) ? 1 : 0);
	P.hp = P.maxHp;
	P.weapon = (weapon >= 0 && (weapon == g_save.equip[0] || weapon == g_save.equip[1])) ? weapon : g_save.equip[0];
	P.energy = fullHp ? 0 : energy;
	P.airDash = 1;
	P.state = PS_INTRO; P.stateTimer = 50;
	P.lastSafeX = x; P.lastSafeY = y;
}

float player_cx(void) { return P.body.x; }
float player_cy(void) { return P.body.y - P.body.h * 0.5f; }
int player_weapon_owned(int w) { return g_save.weaponOwned[w]; }

int player_vulnerable(void) {
	if (P.state == PS_DASH && charm_on(CHARM_VANISH)) return 0; /* the dash itself is NOT invincible without the charm */
	if (P.superInvis > 0) return 0;
	return P.invuln <= 0 && P.state != PS_SUPER && P.state != PS_DEAD && P.state != PS_WIN && P.state != PS_EX;
}

void player_add_energy(float e) {
	float before = P.energy;
	P.energy = clampf(P.energy + e, 0, ENERGY_MAX);
	if ((int)(before / ENERGY_CARD) < (int)(P.energy / ENERGY_CARD)) audio_sfx(SFX_SWITCH, 0.35f);
}

static void set_state(PlayerState s, int t) { P.state = s; P.stateTimer = t; }

void player_hurt(int fromX) {
	if (!player_vulnerable()) return;
	P.hp--;
	G.stats.hitsTaken++;
	hitstop(5);
	cam_shake(5);
	part_burst(PT_STAR, player_cx(), player_cy(), 6, 3, 4, C_MUSTARD);
	part_burst(PT_INK, player_cx(), player_cy(), 10, 3, 2, C_NAVY);
	if (P.hp <= 0) {
		P.hp = 0;
		set_state(PS_DEAD, 0);
		P.deathTimer = 0;
		P.body.vx = 0; P.body.vy = -2;
		audio_sfx(SFX_DEATH, 1.0f);
		return;
	}
	audio_sfx(SFX_HURT, 0.9f);
	set_state(PS_HURT, 22);
	P.invuln = 110;
	P.body.vy = -3.6f;
	P.body.vx = (P.body.x < fromX ? -1.6f : 1.6f);
	P.charge = 0;
}

/* nearest parryable bullet within the parry reach, or NULL */
static Bullet* parry_target(float reach) {
	float px = player_cx(), py = player_cy();
	Bullet* best = NULL; float bd = 1e9f;
	for (int i = 0; i < MAX_BULLETS; i++) {
		Bullet* b = &g_bullets[i];
		if (!b->active || !(b->flags & BF_PARRY)) continue;
		float d = dist2f(px, py, b->x, b->y), r = reach + b->r;
		if (d < r * r && d < bd) { bd = d; best = b; }
	}
	return best;
}

void player_try_parry(void) {
	if (P.state != PS_PARRY || P.parryWindow <= 0) return;
	Bullet* b = parry_target(charm_on(CHARM_ROSE) ? 24 : 15);
	if (!b) return;
	bullet_kill(b, 0);
	part_burst(PT_STAR, b->x, b->y, 8, 3.5f, 4, C_PINK);
	part_spawn(PT_RING, b->x, b->y, 0, 0, 16, 20, C_PINK);
	part_text(b->x, b->y - 16, "PARRY!", C_PINK);
	audio_sfx(SFX_PARRY, 1.0f);
	hitstop(7);
	P.body.vy = -6.0f;
	P.energy = clampf(P.energy + ENERGY_CARD, 0, ENERGY_MAX);
	G.stats.parries++;
	P.jumpsLeft = 1; P.airDash = 1;
	P.invuln = P.invuln > 20 ? P.invuln : 20;
	set_state(PS_AIR, 0);
}

static void update_aim(int dx, int up, int down, int onGround, int locked) {
	float ax = (float)P.facing, ay = 0;
	if (locked) {
		int dy = down - up;
		if (dx || dy) { ax = (float)dx; ay = (float)dy; }
	} else if (up) {
		if (dx) { ax = (float)dx; ay = -1; } else { ax = 0; ay = -1; }
	} else if (down && !onGround) {
		if (dx) { ax = (float)dx; ay = 1; } else { ax = 0; ay = 1; }
	}
	float l = sqrtf(ax * ax + ay * ay);
	P.aimX = ax / l; P.aimY = ay / l;
}

static void land_fx(void) {
	P.squash = 1.0f;
	part_spawn(PT_DUST, P.body.x - 5, P.body.y - 1, -0.8f, -0.2f, 18, 3, C_SEPIA);
	part_spawn(PT_DUST, P.body.x + 5, P.body.y - 1, 0.8f, -0.2f, 18, 3, C_SEPIA);
	audio_sfx(SFX_LAND, 0.35f);
}

void player_update(void) {
	Body* b = &P.body;
	P.anim += 1;
	if (P.invuln > 0) P.invuln--;
	if (P.dashCooldown > 0) P.dashCooldown--;
	if (P.shootAnim > 0) P.shootAnim--;
	if (P.parryWindow > 0) P.parryWindow--;
	if (P.spawnFlash > 0) P.spawnFlash--;
	if (P.swapFlash > 0) P.swapFlash--;
	if (P.superInvis > 0) P.superInvis--;
	if (charm_on(CHARM_INKWELL) && P.state != PS_DEAD && P.state != PS_INTRO && P.state != PS_WIN) P.energy = clampf(P.energy + 0.22f, 0, ENERGY_MAX);
	P.squash *= 0.82f;

	int dx = g_in.right - g_in.left;
	int up = g_in.up, down = g_in.down;
	int wasGround = b->onGround;

	switch (P.state) {
	case PS_DEAD:
		P.deathTimer++;
		b->y -= 0.9f; b->x += sinf(P.deathTimer * 0.08f) * 0.6f;
		if (P.deathTimer % 6 == 0) part_spawn(PT_INK, b->x + frange(-5, 5), b->y, 0, 1, 20, 1.5f, C_NAVY);
		if (P.deathTimer == 110) game_player_died();
		return;
	case PS_WIN:
		b->vx = approachf(b->vx, 0, 0.3f);
		b->vy = clampf(b->vy + g_world.gravity, -10, MAX_FALL);
		body_move(b);
		return;
	case PS_INTRO:
		b->vy = clampf(b->vy + g_world.gravity, -10, MAX_FALL);
		body_move(b);
		if (--P.stateTimer <= 0) set_state(PS_IDLE, 0);
		return;
	default: break;
	}

	/* ---------- state specific movement ---------- */
	int canAct = (P.state == PS_IDLE || P.state == PS_RUN || P.state == PS_AIR || P.state == PS_DUCK || P.state == PS_PARRY);
	int locked = canAct && act_held(ACT_LOCK) && b->onGround;
	P.locked = locked;

	if (P.state == PS_HURT) {
		b->vx = approachf(b->vx, 0, 0.08f);
		b->vy = clampf(b->vy + g_world.gravity, -10, MAX_FALL);
		if (--P.stateTimer <= 0) set_state(b->onGround ? PS_IDLE : PS_AIR, 0);
	} else if (P.state == PS_DASH) {
		b->vx = P.facing * DASH_SPEED;
		b->vy = 0;
		if ((P.stateTimer & 1) == 0) part_spawn(PT_SPEEDLINE, b->x - P.facing * 8, b->y - frange(4, 22), P.facing * 2.0f, 0, 12, 1, C_INK);
		if (--P.stateTimer <= 0) { set_state(b->onGround ? PS_IDLE : PS_AIR, 0); b->vx = P.facing * RUN_SPEED; P.dashCooldown = 10; }
		/* dash can be cancelled into a jump on the ground */
		if (b->onGround && act_pressed(ACT_JUMP)) { set_state(PS_AIR, 0); b->vy = JUMP_VEL; b->onGround = 0; audio_sfx(SFX_JUMP, 0.4f); }
	} else if (P.state == PS_EX || P.state == PS_SUPER) {
		b->vx = approachf(b->vx, 0, 0.4f);
		b->vy = P.state == PS_EX ? 0 : clampf(b->vy + g_world.gravity, -10, MAX_FALL);
		if (P.state == PS_EX && P.stateTimer == 14) weapon_fire_ex();
		if (P.state == PS_SUPER && P.stateTimer == 30) weapon_fire_super();
		if (--P.stateTimer <= 0) { set_state(b->onGround ? PS_IDLE : PS_AIR, 0); if (P.state == PS_IDLE) {} P.invuln = P.invuln > 12 ? P.invuln : 12; }
	} else {
		/* --- normal control --- */
		if (dx && !locked) P.facing = dx;
		if (locked && dx) P.facing = dx;
		int ducking = b->onGround && down && !locked && !up;
		float speed = RUN_SPEED * (charm_on(CHARM_SWIFT) ? 1.12f : 1.0f);
		float target = (locked || ducking) ? 0 : dx * speed;
		b->vx = approachf(b->vx, target, b->onGround ? 0.55f : 0.42f);

		/* jump buffer + coyote */
		if (act_pressed(ACT_JUMP)) P.jumpBuffer = 7;
		else if (P.jumpBuffer > 0) P.jumpBuffer--;
		if (b->onGround) { P.coyote = 6; P.jumpsLeft = charm_on(CHARM_SPRING) ? 1 : 0; P.airDash = 1; }
		else if (P.coyote > 0) P.coyote--;

		if (P.jumpBuffer > 0 && (b->onGround || P.coyote > 0)) {
			int onOneWay = b->onGround && b->ground >= 0 && (g_world.s[b->ground].flags & SF_ONEWAY);
			if (down && onOneWay) { b->dropThrough = 12; b->onGround = 0; b->y += 2; }
			else { b->vy = JUMP_VEL; audio_sfx(SFX_JUMP, 0.4f); part_spawn(PT_DUST, b->x, b->y - 1, 0, -0.3f, 14, 3, C_SEPIA); }
			b->onGround = 0; P.coyote = 0; P.jumpBuffer = 0;
			set_state(PS_AIR, 0);
		} else if (act_pressed(ACT_JUMP) && !b->onGround && P.coyote <= 0 && P.state != PS_PARRY) {
			/* in the air: parry has priority if something pink is near */
			Bullet* near = parry_target(30);
			if (near || !P.jumpsLeft) {
				set_state(PS_PARRY, 0); P.parryWindow = charm_on(CHARM_ROSE) ? 20 : 14; audio_sfx(SFX_WHOOSH, 0.3f);
			} else {
				P.jumpsLeft--; b->vy = DJUMP_VEL; audio_sfx(SFX_DJUMP, 0.45f);
				part_spawn(PT_RING, b->x, b->y, 0, 0, 14, 10, C_CREAM);
			}
			P.jumpBuffer = 0;
		}
		/* variable jump height */
		float grav = g_world.gravity * ((act_held(ACT_JUMP) && b->vy < 0) ? 0.72f : 1.18f);
		b->vy = clampf(b->vy + grav, -10, MAX_FALL);

		/* dash */
		if (act_pressed(ACT_DASH) && P.dashCooldown <= 0 && (b->onGround || P.airDash)) {
			if (dx) P.facing = dx;
			if (!b->onGround) P.airDash = 0;
			set_state(PS_DASH, DASH_TIME);
			audio_sfx(SFX_DASH, 0.5f);
			part_spawn(PT_SMOKE, b->x, b->y - 10, -P.facing * 1.0f, 0, 18, 5, C_CREAM);
			P.charge = 0;
		}
		/* special: EX or super */
		/* EX button: a full meter (5 cards) unleashes the equipped super art */
		else if (act_pressed(ACT_EX)) {
			if (P.energy >= ENERGY_MAX) { P.energy = 0; set_state(PS_SUPER, 50); P.invuln = 60; hitstop(4); }
			else if (P.energy >= ENERGY_CARD) { P.energy -= ENERGY_CARD; set_state(PS_EX, 22); }
		}
		/* swap between the two equipped shots */
		if (act_pressed(ACT_SWITCH) && g_save.equip[1] >= 0) {
			P.weapon = (P.weapon == g_save.equip[0]) ? g_save.equip[1] : g_save.equip[0];
			P.charge = 0; P.swapFlash = 20;
			audio_sfx(SFX_SWITCH, 0.5f);
		}
		if (P.state == PS_IDLE || P.state == PS_RUN || P.state == PS_DUCK) {
			if (!b->onGround) set_state(PS_AIR, 0);
			else if (ducking) P.state = PS_DUCK;
			else P.state = fabsf(b->vx) > 0.3f ? PS_RUN : PS_IDLE;
		}
		update_aim(dx, up, down, b->onGround, locked);
		if (ducking) { P.aimX = (float)P.facing; P.aimY = 0; }
		if (P.state != PS_DASH && P.state != PS_EX && P.state != PS_SUPER)
			weapon_update(act_held(ACT_SHOOT), act_released(ACT_SHOOT));
	}

	/* hitbox height */
	float wantH = (P.state == PS_DUCK) ? DUCK_H : STAND_H;
	if (P.state == PS_DASH && !b->onGround) wantH = 18;
	if (wantH > b->h && b->onGround) {
		/* stand up only if there is room */
		if (!world_point_solid(b->x, b->y - wantH)) b->h = wantH;
	} else b->h = wantH;

	body_move(b);

	if (!wasGround && b->onGround) {
		land_fx();
		if (P.state == PS_AIR || P.state == PS_PARRY) set_state(PS_IDLE, 0);
	}
	if (b->onGround && b->ground >= 0) {
		Solid* g = &g_world.s[b->ground];
		if (!(g->flags & (SF_MOVING | SF_CRUMBLE | SF_ONEWAY)) && b->x > g->x + 14 && b->x < g->x + g->w - 14) { P.lastSafeX = b->x; P.lastSafeY = b->y; }
	}
	if (P.state == PS_RUN && ((int)P.anim % 10) == 0) part_spawn(PT_DUST, b->x - P.facing * 4, b->y - 1, -P.facing * 0.4f, -0.2f, 14, 2, C_SEPIA);

	/* ---------- damage ---------- */
	player_try_parry();
	float hx = b->x - 4.5f, hy = b->y - b->h + 3, hw = 9, hh = b->h - 4;
	if (b->y > g_world.killY - 14) {
		/* fell into a pit: lose a heart and get flung back up out of it */
		int vuln = P.invuln; P.invuln = 0;
		player_hurt((int)b->x);
		if (P.state != PS_DEAD) {
			b->y = g_world.killY - 14; b->vy = -10.5f;
			b->vx = (P.lastSafeX < b->x ? -1.0f : 1.0f) * 2.2f;
			P.spawnFlash = 20; P.jumpsLeft = charm_on(CHARM_SPRING) ? 1 : 0; P.airDash = 1;
			part_burst(PT_INK, b->x, b->y, 14, 4, 2, C_NAVY);
			set_state(PS_HURT, 16);
		} else { P.invuln = vuln; b->y = g_world.killY; }
		return;
	}
	if (world_touch_flags(hx, hy, hw, hh, SF_HAZARD) >= 0) player_hurt((int)(b->x - P.facing * 10));
	if (!player_vulnerable()) return;
	for (int i = 0; i < MAX_BULLETS; i++) {
		Bullet* bl = &g_bullets[i];
		if (!bl->active || (bl->flags & BF_FAKE)) continue;
		if (!circle_aabb(bl->x, bl->y, bl->r * 0.85f, hx, hy, hw, hh)) continue;
		player_hurt((int)bl->x);
		if (bl->kind != BK_FOAM && bl->kind != BK_SPORE && bl->kind != BK_GEAR) bullet_kill(bl, 1);
		return;
	}
	for (int i = 0; i < g_hzCount; i++) {
		Hazard* z = &g_hz[i];
		int o = z->circle ? circle_aabb(z->x, z->y, z->r, hx, hy, hw, hh) : aabb_overlap(hx, hy, hw, hh, z->x, z->y, z->w, z->h);
		if (o) { player_hurt((int)(z->circle ? z->x : z->x + z->w * 0.5f)); return; }
	}
}

/* ------------------------------------------------------------------ */
/* Drawing: Nibs - ink-drop head, pie eyes, red bow tie, rubber hose limbs */
static void draw_body(float t, int state, float aimX, float aimY) {
	int run = state == PS_RUN, air = state == PS_AIR || state == PS_PARRY || state == PS_HURT;
	int duck = state == PS_DUCK, dash = state == PS_DASH;
	float bob = run ? fabsf(sinf(t * 0.32f)) * -2.0f : sinf(t * 0.08f) * 0.6f;
	float headY = -27 + bob + (duck ? 9 : 0);
	float hipY = -10 + (duck ? 4 : 0) + bob * 0.5f;

	/* legs */
	float lp = sinf(t * 0.32f);
	float f1x, f1y, f2x, f2y;
	if (run) { f1x = lp * 6; f1y = -fmaxf(0, -cosf(t * 0.32f)) * 4; f2x = -lp * 6; f2y = -fmaxf(0, cosf(t * 0.32f)) * 4; }
	else if (air) { f1x = 4; f1y = -6; f2x = -3; f2y = -3; }
	else if (duck) { f1x = 6; f1y = 0; f2x = -6; f2y = 0; }
	else if (dash) { f1x = -9; f1y = -8; f2x = -12; f2y = -4; }
	else { f1x = 3; f2x = -3; f1y = f2y = 0; }
	ink_hose(-2, hipY, -2 + f2x * 0.5f, hipY + 5, f2x - 1, f2y - 2, 2.2f, C_INK, 0);
	ink_ellipse(f2x + 1, f2y - 1.5f, 4, 2.4f, C_BROWN, 1.0f);
	ink_hose(2, hipY, 2 + f1x * 0.5f, hipY + 5, f1x + 1, f1y - 2, 2.2f, C_INK, 0);
	ink_ellipse(f1x + 3, f1y - 1.5f, 4, 2.4f, C_BROWN, 1.0f);

	/* torso: navy suit with red shorts */
	ink_ellipse(0, hipY - 3, 5.5f, 6, C_NAVY, 1.2f);
	ink_ellipse(0, hipY + 0.5f, 5.2f, 3.2f, C_RED, 0.8f);
	ink_dot(-2, hipY + 0.5f, 0.9f, C_WHITE); ink_dot(2, hipY + 0.5f, 0.9f, C_WHITE);

	/* back arm (swinging) */
	float sh = hipY - 6;
	float swing = run ? -lp * 5 : (air ? -4 : 0);
	ink_hose(-2, sh, -5, sh + 4, -4 + swing, sh + 8, 2.2f, C_INK, 0);
	ink_glove(-4 + swing, sh + 8.5f, 2.6f, 0.4f);

	/* head (ink drop) */
	float tilt = dash ? 0.25f : 0;
	ink_push(); ink_translate(0, headY); ink_rotate(tilt);
	ink_tri(-6.5f, -4, 0, -19, 6.5f, -4, C_NAVY, 1.4f);
	ink_circle(0, 0, 9.5f, C_NAVY, 1.5f);
	ink_shine(-4, -5, 2.5f);
	ink_ellipse(-2.2f, -12, 1.2f, 3, col_alpha(C_WHITE, 0.6f), 0);
	/* face */
	ink_ellipse(2.5f, 1.5f, 6.8f, 6.2f, C_CREAM, 0.9f);
	float lid = ((int)t % 180) < 6 ? 1.0f : 0.0f;
	if (state == PS_HURT) {
		ink_line(0, -2, 3, 1, 1.2f, C_INK); ink_line(3, -2, 0, 1, 1.2f, C_INK);
		ink_line(5, -2, 8, 1, 1.2f, C_INK); ink_line(8, -2, 5, 1, 1.2f, C_INK);
		ink_ellipse(4, 5, 2, 1.5f, C_INK, 0);
	} else {
		ink_eye(1.3f, -0.5f, 2.1f, 3.2f, aimX, aimY, lid);
		ink_eye(6.0f, -0.5f, 2.1f, 3.2f, aimX, aimY, lid);
		/* smile */
		ink_hose(1.5f, 4, 4, 6.5f, 7, 4, 1.1f, C_INK, 0);
		ink_dot(8.6f, 2.5f, 1.3f, col_alpha(C_RED, 0.5f)); /* cheek */
	}
	ink_pop();
	/* bow tie */
	float by = headY + 9;
	ink_tri(0, by, -4.5f, by - 3, -4.5f, by + 3, C_RED, 1.0f);
	ink_tri(0, by, 4.5f, by - 3, 4.5f, by + 3, C_RED, 1.0f);
	ink_dot(0, by, 1.4f, C_RED);

	/* front (gun) arm points along aim */
	float ax = aimX, ay = aimY;
	float hx = 2 + ax * 9, hy = sh + 1 + ay * 9;
	if (dash) { hx = 7; hy = sh + 3; }
	ink_hose(2, sh, 2 + ax * 4 - ay * 2, sh + 3 + ay * 4, hx, hy, 2.2f, C_INK, 0);
	ink_glove(hx, hy, 2.8f, atan2f(ay, ax));
	if (P.shootAnim > 3) ink_dot(hx + ax * 5, hy + ay * 5, 2.5f, col_alpha(C_WHITE, 0.9f));
	if (P.weapon == 3 && P.charge > 0) {
		float c = clampf(P.charge / 40.0f, 0, 1);
		ink_circle(hx + ax * 5, hy + ay * 5, 1.5f + c * 4, col_alpha(C_NAVY, 0.9f), 0.8f);
		if (c >= 1) ink_ring(hx + ax * 5, hy + ay * 5, 7 + sinf(t * 0.5f), 1, C_MUSTARD);
	}
}

void player_draw(void) {
	Body* b = &P.body;
	if (P.state == PS_DEAD) {
		/* ink ghost floats upward with little wings */
		float k = clampf(P.deathTimer / 30.0f, 0, 1);
		ink_push(); ink_translate(b->x, b->y - 20);
		float fl = sinf(P.deathTimer * 0.25f) * 5;
		ink_tri(-5, 0, -16, -6 - fl, -9, 5, col_alpha(C_WHITE, 0.8f * k), 1.0f);
		ink_tri(5, 0, 16, -6 - fl, 9, 5, col_alpha(C_WHITE, 0.8f * k), 1.0f);
		ink_tri(-6, -4, 0, -20, 6, -4, col_alpha(C_WHITE, 0.85f), 1.2f);
		ink_circle(0, 0, 9, col_alpha(C_WHITE, 0.85f), 1.3f);
		ink_ellipse(0, 12, 5, 7, col_alpha(C_WHITE, 0.6f), 0);
		ink_line(-4, -1, -1, 2, 1.2f, C_INK); ink_line(-1, -1, -4, 2, 1.2f, C_INK);
		ink_line(1, -1, 4, 2, 1.2f, C_INK); ink_line(4, -1, 1, 2, 1.2f, C_INK);
		ink_ring(0, -24, 6, 1.2f, C_MUSTARD);
		ink_pop();
		return;
	}
	if (P.state == PS_DASH && charm_on(CHARM_VANISH)) {
		/* Vanishing Ink: the dash turns Nibs into a puff of ink smoke */
		if ((P.stateTimer & 1) == 0) part_spawn(PT_SMOKE, b->x + frange(-4, 4), b->y - frange(4, 22), -P.facing * 0.5f, -0.2f, 16, 4, C_NAVY);
		return;
	}
	if (P.superInvis > 0) {
		if ((G.frame & 3) == 0) part_spawn(PT_SPARK, b->x + frange(-8, 8), b->y - frange(0, 28), 0, -0.6f, 14, 1.2f, C_PINK);
		if ((G.frame >> 1) & 1) return;
	}
	if (P.invuln > 0 && P.superInvis <= 0 && P.state != PS_SUPER && P.state != PS_EX && ((P.invuln / 3) & 1)) return;
	float gy = world_ground_below(b->x, b->y - 2);
	if (gy < b->y + 120) ink_shadow(b->x, gy, 9 - clampf((gy - b->y) / 20, 0, 5));

	ink_push();
	ink_translate(b->x, b->y);
	float sq = P.squash;
	float sx = 1 + sq * 0.28f, sy = 1 - sq * 0.28f;
	if (P.state == PS_AIR && b->vy < -2) { sx = 0.9f; sy = 1.1f; }
	if (P.state == PS_DASH) { sx = 1.25f; sy = 0.85f; }
	ink_scale(sx * P.facing, sy);
	float aimX = P.aimX * P.facing, aimY = P.aimY;
	if (P.state == PS_PARRY) {
		ink_translate(0, -15);
		ink_rotate(P.anim * 0.55f);
		ink_translate(0, 15);
	}
	draw_body(P.anim, P.state, aimX, aimY);
	ink_pop();
	if (P.state == PS_PARRY && P.parryWindow > 0) ink_ring(b->x, b->y - 15, 16, 1.2f, col_alpha(C_PINK, 0.7f));
	if (P.state == PS_EX || P.state == PS_SUPER) ink_ring(b->x, b->y - 15, 14 + P.stateTimer * 0.6f, 1.5f, col_alpha(C_MUSTARD, 0.8f));
	if (P.spawnFlash > 0) part_spawn(PT_SPARK, b->x + frange(-8, 8), b->y - frange(0, 26), 0, -1, 8, 1, C_WHITE);
}
