/* player.c - Player Controller (state machine) and Nibs' animation */
#include "player.h"
#include "game.h"
#include "projectile.h"
#include "particles.h"
#include "weapons.h"
#include "audio.h"
#include "save.h"

Player P;

/* Movement tuned to the classic run & gun feel, expressed in character
 * heights (Nibs ~30 px): instant ground & air control (no acceleration),
 * ~4.3 heights/s run, held jump ~2.4 heights with apex after ~0.42 s,
 * tap jump ~1 height, slightly heavier fall, fixed-distance dash (~2.7 heights)
 * that freezes height in the air. */
#define RUN_SPEED   2.15f
#define JUMP_VEL    -5.76f
#define DJUMP_VEL   -5.0f
#define GRAV_RISE   0.23f   /* while rising and jump held */
#define GRAV_FALL   0.30f   /* falling */
#define JUMP_CUT    -1.4f   /* releasing jump clamps upward speed to this */
#define DASH_SPEED  4.7f
#define DASH_TIME   17
#define MAX_FALL    6.6f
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
	P.body.vy = JUMP_VEL; /* parry bounce = a full jump */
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
		b->vy = clampf(b->vy + GRAV_FALL, -10, MAX_FALL);
		body_move(b);
		return;
	case PS_INTRO:
		b->vy = clampf(b->vy + GRAV_FALL, -10, MAX_FALL);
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
		b->vy = clampf(b->vy + GRAV_FALL, -10, MAX_FALL);
		if (--P.stateTimer <= 0) set_state(b->onGround ? PS_IDLE : PS_AIR, 0);
	} else if (P.state == PS_DASH) {
		b->vx = P.facing * DASH_SPEED;
		b->vy = 0;
		if ((P.stateTimer & 1) == 0) part_spawn(PT_SPEEDLINE, b->x - P.facing * 8, b->y - frange(4, 22), P.facing * 2.0f, 0, 12, 1, C_INK);
		if (--P.stateTimer <= 0) { set_state(b->onGround ? PS_IDLE : PS_AIR, 0); b->vx = 0; b->vy = 0; P.dashCooldown = 8; }
		/* dash can be cancelled into a jump on the ground */
		if (b->onGround && act_pressed(ACT_JUMP)) { set_state(PS_AIR, 0); b->vy = JUMP_VEL; b->onGround = 0; audio_sfx(SFX_JUMP, 0.4f); }
	} else if (P.state == PS_EX || P.state == PS_SUPER) {
		b->vx = approachf(b->vx, 0, 0.4f);
		b->vy = P.state == PS_EX ? 0 : clampf(b->vy + GRAV_FALL, -10, MAX_FALL);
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
		b->vx = target; /* instant start/stop, full air control */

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
		if (b->vy < 0 && !act_held(ACT_JUMP) && b->vy < JUMP_CUT && P.state != PS_HURT) b->vy = JUMP_CUT; /* short hop */
		float grav = b->vy < 0 ? GRAV_RISE : GRAV_FALL;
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
/* Drawing: Nibs - ink-drop head, pie eyes, red bow tie, rubber hose limbs.
 * Animation follows the classic principles: rhythmic idle bounce, anticipation,
 * squash & stretch, overlapping action (head lags behind the body), smear
 * copies on fast moves, and 24 drawings per second. */
typedef struct {
	float lean;          /* whole body rotation */
	float headLag;       /* head offset (follow-through) */
	float hipY, headY;
	float f1x, f1y, f2x, f2y; /* feet */
	float handBx, handBy;     /* back hand */
	float tuck;          /* 0..1 legs pulled in */
	int hurt;
} Pose;

static void make_pose(Pose* q, float t, int state, const Body* b) {
	memset(q, 0, sizeof(*q));
	q->hipY = -10; q->headY = -27;
	float beat = beat_bounce();
	switch (state) {
	case PS_RUN: {
		float c = t * 0.36f, s1 = sinf(c), c1 = cosf(c);
		q->lean = 0.18f;
		float hop = fabsf(s1) * -2.6f;
		q->hipY += hop; q->headY += hop * 1.3f;
		q->headLag = -c1 * 0.8f;
		/* big cartoon strides: front foot reaches far, back foot kicks up */
		q->f1x = s1 * 8; q->f1y = -fmaxf(0, -c1) * 7;
		q->f2x = -s1 * 8; q->f2y = -fmaxf(0, c1) * 7;
		q->handBx = -4 - s1 * 7; q->handBy = -14 + fabsf(c1) * 3;
	} break;
	case PS_AIR: case PS_PARRY: {
		float vy = b->vy;
		if (vy < -1.5f) { /* rising: stretched, legs trailing */
			q->f1x = 2; q->f1y = 2; q->f2x = -3; q->f2y = 3; q->handBx = -6; q->handBy = -24; q->headY -= 2;
		} else { /* apex / falling: knees tucked, arms out */
			q->tuck = clampf((vy + 1.5f) / 4.0f, 0, 1);
			q->f1x = 5; q->f1y = -7 * q->tuck - 1; q->f2x = -4; q->f2y = -5 * q->tuck;
			q->handBx = -9; q->handBy = -20 - q->tuck * 3;
		}
		q->lean = clampf(b->vx * 0.05f, -0.15f, 0.15f);
		q->headLag = clampf(vy * 0.4f, -2, 2);
	} break;
	case PS_DUCK:
		q->hipY = -6; q->headY = -17 + beat * 0.6f; q->lean = 0.3f;
		q->f1x = 7; q->f2x = -7; q->handBx = -6; q->handBy = -6;
		break;
	case PS_DASH:
		q->lean = 0.35f; q->hipY = -12; q->headY = -26;
		q->f1x = -10; q->f1y = -8; q->f2x = -14; q->f2y = -3;
		q->handBx = -14; q->handBy = -18; q->headLag = -3;
		break;
	case PS_HURT:
		q->hurt = 1; q->lean = -0.35f; q->headLag = 2;
		q->f1x = 6; q->f1y = -6; q->f2x = -6; q->f2y = -2; q->handBx = -10; q->handBy = -26;
		break;
	case PS_EX: case PS_SUPER: {
		/* wind-up then punch forward */
		float k = P.stateTimer > 14 ? -1 : 1;
		q->lean = k * 0.25f; q->f1x = 7; q->f2x = -7; q->handBx = -8; q->handBy = -16;
		q->hipY = -9; q->headY = -26;
	} break;
	default: { /* idle: rubber hose bounce on the beat, head lags behind */
		float bb = beat_hop();
		q->hipY = -10 + bb * 1.2f; q->headY = -27 + bb * 2.0f;
		q->headLag = beat * 0.6f;
		q->f1x = 4; q->f2x = -4;
		q->handBx = -6 + beat * 1.5f; q->handBy = -12 - bb * 1.5f;
	} break;
	}
}

/* ---- Nibs, drawn with smooth splines (head ~55% of the height, pear body,
 *      rubber-hose limbs, oversized shoes) ---- */
static void draw_shoe(float x, float y, int front) {
	uint32_t c = front ? HEXC(0x6a3a24) : HEXC(0x4a2818);
	float shoe[12] = { x - 4.5f, y - 2.6f, x + 1.5f, y - 4.2f, x + 6.2f, y - 2.2f, x + 6.8f, y + 0.6f, x + 1, y + 1.3f, x - 4.8f, y + 0.9f };
	ink_blob(shoe, 6, c, 1.0f);
	ink_line(x - 4.2f, y + 0.9f, x + 6.4f, y + 0.7f, 1.1f, C_INK);           /* sole */
	ink_dot(x + 3.2f, y - 2.2f, 1.1f, col_alpha(C_WHITE, 0.55f));
}

static void draw_head(float t, int state, float aimX, float aimY, const Pose* q) {
	float sw = sinf(t * 0.12f) * 1.4f - q->headLag * 0.7f;
	/* ink-drop head with a curled tip */
	float head[24] = { 0, 10.8f, 7.6f, 8.2f, 10.8f, 1.2f, 9.6f, -6.2f, 5.6f, -12.4f, 3.0f + sw * 0.4f, -18.0f,
		sw + 1.5f, -23.5f, sw - 1.8f, -21.0f, -2.6f + sw * 0.3f, -16.0f, -6.6f, -10.8f, -10.4f, -3.6f, -9.0f, 6.0f };
	ink_blob(head, 12, C_NAVY, 1.7f);
	/* golden nib cap on the tip with slit and breather hole */
	float nib[12] = { -1.6f + sw * 0.45f, -15.6f, 3.6f + sw * 0.45f, -16.2f, sw + 2.4f, -21.2f, sw + 1.2f, -23.6f, sw - 1.6f, -21.4f, -2.4f + sw * 0.4f, -18.0f };
	ink_blob(nib, 6, C_MUSTARD, 0.9f);
	float slit[6] = { 1.0f + sw * 0.5f, -16.2f, 1.4f + sw * 0.8f, -19.0f, sw + 1.3f, -22.4f };
	ink_curve(slit, 3, 0.7f, 1, 0.4f);
	ink_dot(1.0f + sw * 0.5f, -16.8f, 0.8f, C_INK);
	/* glossy reflection on the ink */
	float gl[8] = { -7.4f, 1.0f, -8.0f, -4.0f, -5.6f, -8.6f, -3.2f, -11.0f };
	ink_curve(gl, 4, 2.0f, 1, 1); /* dark core first */
	ink_set_shading(0);
	ink_tube(gl, 4, 1.6f, col_alpha(C_WHITE, 0.7f), 0);
	ink_set_shading(1);
	/* face plate (3/4 view, turned to the right) */
	float face[16] = { -1.4f, -3.8f, 3.8f, -7.2f, 9.2f, -5.4f, 10.6f, 1.4f, 7.8f, 7.6f, 2.4f, 8.8f, -1.6f, 6.0f, -3.0f, 1.0f };
	ink_blob(face, 8, C_CREAM, 1.0f);
	ink_dot(9.0f, 3.4f, 1.6f, col_alpha(C_RED, 0.35f));
	float lid = ((int)t % 170) < 7 ? 1.0f : 0.0f;
	if (q->hurt) {
		ink_line(0.4f, -3, 3.6f, 0.6f, 1.3f, C_INK); ink_line(3.6f, -3, 0.4f, 0.6f, 1.3f, C_INK);
		ink_line(5.2f, -3, 8.4f, 0.6f, 1.3f, C_INK); ink_line(8.4f, -3, 5.2f, 0.6f, 1.3f, C_INK);
		float m[10] = { 2.0f, 4.4f, 4.6f, 3.4f, 6.8f, 4.6f, 6.0f, 7.4f, 3.0f, 7.4f };
		ink_blob(m, 5, C_INK, 0); ink_dot(4.6f, 6.6f, 1.2f, C_PINK);
		for (int k = 0; k < 3; k++) { float a2 = t * 0.2f + k * 2.1f; ink_star(cosf(a2) * 11, -17 + sinf(a2) * 3, 2.3f, a2, C_MUSTARD, 0.8f); }
		return;
	}
	int fierce = state == PS_EX || state == PS_SUPER || state == PS_DASH || P.shootAnim > 3;
	float squint = fierce ? 0.32f : 0;
	ink_eye(2.0f, -0.6f, 2.4f, 3.6f, aimX, aimY, lid > 0 ? lid : squint);
	ink_eye(6.9f, -0.6f, 2.3f, 3.5f, aimX, aimY, lid > 0 ? lid : squint);
	if (fierce) {
		float b1[6] = { -0.4f, -6.0f, 2.2f, -5.4f, 4.2f, -3.8f }, b2[6] = { 5.0f, -3.8f, 7.0f, -5.4f, 9.4f, -5.8f };
		ink_curve(b1, 3, 1.4f, 0.6f, 1.2f); ink_curve(b2, 3, 1.4f, 1.2f, 0.6f);
	} else {
		float up = state == PS_AIR ? -0.9f : beat_hop() * -0.5f;
		float b1[6] = { 0.0f, -5.4f + up, 2.2f, -6.6f + up, 4.0f, -5.6f + up }, b2[6] = { 5.2f, -5.6f + up, 7.0f, -6.6f + up, 8.8f, -5.2f + up };
		ink_curve(b1, 3, 1.1f, 1, 1); ink_curve(b2, 3, 1.1f, 1, 1);
	}
	ink_dot(4.6f, 2.6f, 0.9f, col_alpha(C_INK, 0.6f));
	if (fierce || (state == PS_AIR && q->tuck < 0.3f)) {
		float mo[12] = { 1.8f, 4.4f, 4.6f, 3.8f, 7.6f, 4.2f, 7.0f, 7.2f, 4.6f, 8.4f, 2.4f, 7.0f };
		ink_blob(mo, 6, HEXC(0x3a0f12), 0.8f);
		float tg[8] = { 3.2f, 7.2f, 4.6f, 6.0f, 6.4f, 6.8f, 5.0f, 8.0f };
		ink_blob(tg, 4, C_PINK, 0);
		ink_rect(2.6f, 4.2f, 4.2f, 1.0f, C_CREAM, 0);
	} else {
		float sm[8] = { 1.0f, 4.0f, 3.2f, 6.8f, 6.0f, 7.0f, 8.4f, 3.8f };
		ink_curve(sm, 4, 1.4f, 0.6f, 0.9f);
		float dm[6] = { 7.8f, 3.0f, 8.6f, 3.6f, 8.6f, 4.8f };
		ink_curve(dm, 3, 0.8f, 1, 1);
	}
}

static void draw_body(float t, int state, float aimX, float aimY, const Pose* q) {
	float hipY = q->hipY, headY = q->headY;
	float sh = hipY - 6.5f;
	/* back leg (rubber hose) + shoe */
	{ float L[6] = { -2, hipY + 1, -2 + q->f2x * 0.4f - q->tuck * 5, hipY + 6 - q->tuck * 4, q->f2x - 1, q->f2y - 2 }; ink_tube(L, 3, 2.6f, C_INK, 0); }
	draw_shoe(q->f2x + 0.5f, q->f2y, 0);
	/* back arm */
	{ float A2[6] = { -2.5f, sh, -6, sh + 3, q->handBx, sh + q->handBy * 0.35f + 4 }; ink_tube(A2, 3, 2.4f, C_INK, 0); }
	ink_glove(q->handBx, sh + q->handBy * 0.35f + 4.5f, 2.9f, 0.4f);
	/* pear-shaped body: navy jacket over red shorts */
	float shorts[12] = { -5.6f, hipY - 2.4f, 5.6f, hipY - 2.4f, 6.4f, hipY + 1.6f, 3.6f, hipY + 4.6f, -3.6f, hipY + 4.6f, -6.4f, hipY + 1.6f };
	ink_blob(shorts, 6, C_RED, 1.1f);
	float jacket[14] = { -3.6f, hipY - 11.6f, 3.6f, hipY - 11.6f, 6.2f, hipY - 6.0f, 6.4f, hipY - 1.0f, 0.0f, hipY + 0.6f, -6.4f, hipY - 1.0f, -6.2f, hipY - 6.0f };
	ink_blob(jacket, 7, C_NAVY, 1.3f);
	{ float seam[6] = { 1.0f, hipY - 10.6f, 1.8f, hipY - 6, 1.0f, hipY - 0.8f }; ink_curve(seam, 3, 0.7f, 1, 1); }
	ink_dot(2.6f, hipY - 7.0f, 0.95f, C_MUSTARD); ink_dot(2.8f, hipY - 3.8f, 0.95f, C_MUSTARD);
	ink_dot(-2.4f, hipY + 2.0f, 0.85f, C_CREAM); ink_dot(2.4f, hipY + 2.0f, 0.85f, C_CREAM);
	/* front leg + shoe */
	{ float L[6] = { 2, hipY + 1, 2 + q->f1x * 0.4f + q->tuck * 3, hipY + 6 - q->tuck * 5, q->f1x + 1, q->f1y - 2 }; ink_tube(L, 3, 2.6f, C_INK, 0); }
	draw_shoe(q->f1x + 2.5f, q->f1y, 1);

	/* head with follow-through */
	ink_push(); ink_translate(q->headLag, headY); ink_rotate(q->lean * 0.4f + (state == PS_DASH ? 0.15f : 0));
	draw_head(t, state, aimX, aimY, q);
	ink_pop();
	/* bow tie */
	float by = headY + 9.6f, flap = sinf(t * 0.3f) * (state == PS_RUN || state == PS_DASH ? 1.3f : 0.3f);
	float bl[8] = { 0, by, -5.6f, by - 3.6f - flap, -6.2f, by + 0.2f - flap, -5.2f, by + 3.4f - flap };
	float br[8] = { 0, by, 5.6f, by - 3.6f + flap, 6.2f, by + 0.2f + flap, 5.2f, by + 3.4f + flap };
	ink_blob(bl, 4, C_RED, 1.0f); ink_blob(br, 4, C_RED, 1.0f);
	ink_dot(-3.6f, by - 0.4f - flap, 0.8f, C_CREAM); ink_dot(3.6f, by - 0.4f + flap, 0.8f, C_CREAM);
	ink_circle(0, by, 1.7f, col_mix(C_RED, C_INK, 0.25f), 0.7f);

	/* gun arm: points along the aim, kicks back on every shot */
	float ax = aimX, ay = aimY;
	float recoil = P.shootAnim > 3 ? -2.2f : 0;
	float hx = 2 + ax * (9.5f + recoil), hy = sh + 1 + ay * (9.5f + recoil);
	if (state == PS_DASH) { hx = 8; hy = sh + 2; }
	if (state == PS_HURT) { hx = 8; hy = sh - 8; }
	{ float A2[6] = { 2.5f, sh, 2 + ax * 4 - ay * 2.5f, sh + 3 + ay * 4, hx, hy }; ink_tube(A2, 3, 2.4f, C_INK, 0); }
	ink_glove(hx, hy, 3.1f, atan2f(ay, ax));
	if (P.shootAnim > 3) { ink_star(hx + ax * 6.5f, hy + ay * 6.5f, 4.6f, t * 0.5f, C_CREAM, 0.8f); ink_dot(hx + ax * 6.5f, hy + ay * 6.5f, 1.8f, C_WHITE); }
	if (P.weapon == 3 && P.charge > 0) {
		float c = clampf(P.charge / 40.0f, 0, 1);
		ink_circle(hx + ax * 5, hy + ay * 5, 1.5f + c * 4, col_alpha(C_NAVY, 0.9f), 0.8f);
		if (c >= 1) ink_ring(hx + ax * 5, hy + ay * 5, 7 + sinf(t * 0.5f), 1, C_MUSTARD);
	}
}

static void draw_nibs_at(float x, float y, float t, float alpha) {
	Body* b = &P.body;
	Pose q; make_pose(&q, t, P.state, b);
	ink_set_alpha(alpha);
	ink_push();
	ink_translate(x, y);
	/* squash & stretch */
	float sq = P.squash;
	float sx = 1 + sq * 0.32f, sy = 1 - sq * 0.3f;
	if (P.state == PS_AIR && b->vy < -2) { sx = 0.86f; sy = 1.16f; }
	if (P.state == PS_AIR && q.tuck > 0.5f) { sx = 1.05f; sy = 0.95f; }
	if (P.state == PS_DASH) { sx = 1.3f; sy = 0.82f; }
	if (P.state == PS_IDLE || P.state == PS_INTRO || P.state == PS_WIN) { float bb = beat_hop(); sx += bb * 0.04f; sy -= bb * 0.05f; }
	ink_scale(sx * P.facing * 1.12f, sy * 1.12f);
	ink_rotate(q.lean);
	float aimX = P.aimX * P.facing, aimY = P.aimY;
	if (P.state == PS_PARRY) { ink_translate(0, -15); ink_rotate(t * 0.55f); ink_translate(0, 15); }
	if (P.state == PS_WIN) { aimX = 0; aimY = -1; }
	draw_body(t, P.state, aimX, aimY, &q);
	ink_pop();
	ink_set_alpha(1);
}

void player_draw(void) {
	Body* b = &P.body;
	float t = ink_anim_time(P.anim);
	if (P.state == PS_DEAD) {
		/* ink ghost floats upward with little wings and a halo */
		float k = clampf(P.deathTimer / 30.0f, 0, 1);
		ink_push(); ink_translate(b->x + sinf(t * 0.08f) * 3, b->y - 20);
		float fl = sinf(t * 0.25f) * 5;
		ink_tri(-5, 0, -16, -6 - fl, -9, 5, col_alpha(C_WHITE, 0.8f * k), 1.0f);
		ink_tri(5, 0, 16, -6 - fl, 9, 5, col_alpha(C_WHITE, 0.8f * k), 1.0f);
		ink_tri(-6, -4, 0, -20, 6, -4, col_alpha(C_WHITE, 0.85f), 1.2f);
		ink_circle(0, 0, 9, col_alpha(C_WHITE, 0.85f), 1.3f);
		ink_hose(-4, 8, 0, 14 + fl * 0.4f, 3, 20, 4, col_alpha(C_WHITE, 0.6f), 0);
		ink_line(-4, -1, -1, 2, 1.2f, C_INK); ink_line(-1, -1, -4, 2, 1.2f, C_INK);
		ink_line(1, -1, 4, 2, 1.2f, C_INK); ink_line(4, -1, 1, 2, 1.2f, C_INK);
		ink_ring(0, -24, 6, 1.4f, C_MUSTARD);
		ink_pop();
		return;
	}
	if (P.state == PS_DASH && charm_on(CHARM_VANISH)) {
		/* Vanishing Ink: the dash turns Nibs into a puff of ink smoke */
		if ((P.stateTimer & 1) == 0) part_spawn(PT_SMOKE, b->x + frange(-4, 4), b->y - frange(4, 22), -P.facing * 0.5f, -0.2f, 16, 4, C_NAVY);
		return;
	}
	float alpha = 1;
	if (P.superInvis > 0) {
		if ((G.frame & 3) == 0) part_spawn(PT_SPARK, b->x + frange(-8, 8), b->y - frange(0, 28), 0, -0.6f, 14, 1.2f, C_PINK);
		alpha = 0.35f + 0.2f * sinf(t * 0.4f);
	}
	if (P.invuln > 0 && P.superInvis <= 0 && P.state != PS_SUPER && P.state != PS_EX && ((P.invuln / 3) & 1)) return;
	float gy = world_ground_below(b->x, b->y - 2);
	if (gy < b->y + 120) ink_shadow(b->x, gy, 9 - clampf((gy - b->y) / 20, 0, 5));
	/* smear multiples behind fast moves */
	if (P.state == PS_DASH) {
		draw_nibs_at(b->x - P.facing * 16, b->y, t, 0.18f * alpha);
		draw_nibs_at(b->x - P.facing * 8, b->y, t, 0.35f * alpha);
	}
	draw_nibs_at(b->x, b->y, t, alpha);
	if (P.state == PS_PARRY && P.parryWindow > 0) {
		ink_ring(b->x, b->y - 15, 16, 1.4f, col_alpha(C_PINK, 0.8f));
		if ((G.frame & 1) == 0) part_spawn(PT_SPARK, b->x + frange(-12, 12), b->y - 15 + frange(-12, 12), 0, 0, 8, 1.2f, C_PINK);
	}
	if (P.state == PS_EX || P.state == PS_SUPER) ink_ring(b->x, b->y - 15, 14 + P.stateTimer * 0.6f, 1.6f, col_alpha(C_MUSTARD, 0.8f));
	if (P.spawnFlash > 0) part_spawn(PT_SPARK, b->x + frange(-8, 8), b->y - frange(0, 26), 0, -1, 8, 1, C_WHITE);
}
