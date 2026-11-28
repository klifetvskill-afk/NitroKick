/* enemy.c - level enemies and mini-bosses (AI state machines + drawing) */
#include "enemy.h"
#include "game.h"
#include "player.h"
#include "projectile.h"
#include "particles.h"
#include "audio.h"
#include "level.h"
#include "boss.h"

Enemy g_en[MAX_ENEMIES];

static const float s_hp[EN_COUNT] = { 8, 14, 6, 5, 12, 24, 10, 14, 9999, 300, 340, 380 };
static const float s_size[EN_COUNT][2] = {
	{ 14, 14 }, { 18, 18 }, { 14, 12 }, { 16, 9 }, { 16, 18 }, { 20, 26 }, { 18, 12 }, { 14, 24 }, { 18, 6 },
	{ 70, 80 }, { 60, 60 }, { 60, 90 }
};
static const char* s_names[EN_COUNT] = { "Acorn", "Puffshroom", "Wasp", "Rat", "Lamp Ghost", "Chimney", "Wax Drone", "Candle", "Steam Vent", "Old Stumpy", "Alley Accordion", "Wick Golem" };

const char* enemy_name(EnemyType t) { return s_names[t]; }
int enemy_is_miniboss(EnemyType t) { return t >= EN_MB_STUMP; }

void enemy_clear(void) { memset(g_en, 0, sizeof(g_en)); }

int enemy_spawn(EnemyType t, float x, float y) {
	for (int i = 0; i < MAX_ENEMIES; i++) {
		Enemy* e = &g_en[i];
		if (e->active) continue;
		memset(e, 0, sizeof(*e));
		e->active = 1; e->type = t;
		e->body.x = e->hx = x; e->body.y = e->hy = y;
		e->body.w = s_size[t][0]; e->body.h = s_size[t][1]; e->body.ground = -1;
		e->hp = e->maxHp = s_hp[t] * (enemy_is_miniboss(t) ? diff_mul(0.8f, 1, 1.2f) : 1);
		e->facing = -1;
		e->timer = irand(60);
		return i;
	}
	return -1;
}

static void kill_enemy(Enemy* e) {
	e->active = 0;
	float cx = e->body.x, cy = e->body.y - e->body.h * 0.5f;
	part_burst(PT_SMOKE, cx, cy, enemy_is_miniboss(e->type) ? 18 : 6, 2, 6, C_CREAM);
	part_burst(PT_STAR, cx, cy, 4, 3, 4, C_MUSTARD);
	part_burst(PT_DEBRIS, cx, cy, 5, 3, 4, C_BROWN);
	audio_sfx(SFX_EXPLODE, 0.5f);
	if (enemy_is_miniboss(e->type)) { level_miniboss_defeated(); cam_shake(8); audio_sfx(SFX_KNOCKOUT, 0.9f); }
}

void enemy_damage(int idx, float dmg, float x, float y) {
	if (idx < 0 || idx >= MAX_ENEMIES) return;
	Enemy* e = &g_en[idx];
	if (!e->active || e->type == EN_VENT) return;
	e->hp -= dmg; e->flash = 1;
	player_add_energy(dmg * 0.6f);
	G.stats.damageDealt += dmg;
	if (e->hp <= 0) kill_enemy(e);
}

static float dirTo(Enemy* e) { return player_cx() < e->body.x ? -1.0f : 1.0f; }
static float cy(Enemy* e) { return e->body.y - e->body.h * 0.5f; }

static void walker(Enemy* e, float speed) {
	Body* b = &e->body;
	b->vx = e->facing * speed;
	b->vy = clampf(b->vy + g_world.gravity, -10, 7);
	body_move(b);
	/* turn around at walls and ledges */
	float ahead = b->x + e->facing * (b->w * 0.5f + 2);
	if (b->hitWall || (b->onGround && !world_point_solid(ahead, b->y + 4))) e->facing = -e->facing;
}

static void update_mb(Enemy* e) {
	Body* b = &e->body;
	e->timer++;
	float x = b->x, y = cy(e);
	switch (e->type) {
	case EN_MB_STUMP: /* rooted: acorn volleys, root waves, pink leaves */
		if (e->timer % (int)diff_mul(110, 90, 70) == 30) {
			for (int k = 0; k < 3; k++) { Bullet* bl = bullet_spawn(BK_ACORN, x - 20, y - 30, -frange(1.5f, 3.5f), -frange(4, 6), BF_GRAVITY | BF_FLOORKILL | (k == 1 ? BF_PARRY : 0)); if (bl) { bl->r = 5; bl->vrot = 0.2f; } }
			audio_sfx(SFX_SPREAD, 0.5f);
		}
		if (e->timer % 200 == 120) { e->state = 1; e->p[0] = x - 40; }
		if (e->state == 1) {
			e->p[0] -= 3.2f;
			hz_rect(e->p[0] - 8, b->y - 22, 16, 22);
			if ((e->timer & 3) == 0) part_spawn(PT_DEBRIS, e->p[0], b->y - 4, frange(-1, 1), -2, 20, 4, C_BROWN);
			if (e->p[0] < G.camX - 20) e->state = 0;
		}
		if (e->timer % 70 == 0) { Bullet* bl = bullet_spawn(BK_SEED, G.camX + frange(40, 300), G.camY - 10, 0, 1, BF_FLOORKILL | ((e->timer % 140 == 0) ? BF_PARRY : 0)); if (bl) bl->r = 5; }
		break;
	case EN_MB_CAT: /* accordion notes in waves, jump across the alley */
		b->vy = clampf(b->vy + g_world.gravity, -10, 7);
		if (e->state == 0) {
			b->vx = 0;
			if (e->timer % (int)diff_mul(50, 40, 30) == 0) {
				Bullet* bl = bullet_spawn(BK_NOTE, x + e->facing * 20, y - 10, e->facing * 2.2f, 0, ((e->timer / 40) % 4 == 3) ? BF_PARRY : 0);
				if (bl) { bl->r = 5; bl->ay = 0; bl->p[1] = frand() * 6; }
				audio_sfx(SFX_BELL, 0.25f);
			}
			if (e->timer % 180 == 170) { e->state = 1; e->p[1] = 0; b->vy = -7.5f; float tx = clampf(player_cx(), level_lock_left() + 40, level_lock_left() + 360); b->vx = (tx - x) / 44.0f; audio_sfx(SFX_JUMP, 0.6f); }
			e->facing = (int)dirTo(e);
		} else if (++e->p[1] > 6 && b->onGround) {
			e->state = 0; cam_shake(5); audio_sfx(SFX_EXPLODE, 0.6f);
			for (int k = -1; k <= 1; k += 2) { Bullet* bl = bullet_spawn(BK_BALL, x, b->y - 6, k * 2.8f, 0, 0); if (bl) { bl->r = 6; bl->color = C_SEPIA; bl->life = 120; } }
		}
		body_move(b);
		/* notes wiggle */
		for (int i = 0; i < MAX_BULLETS; i++) { Bullet* bl = &g_bullets[i]; if (bl->active && bl->kind == BK_NOTE) bl->vy = cosf(bl->t * 0.12f + bl->p[1]) * 1.4f; }
		break;
	case EN_MB_GOLEM: /* flame lobs from the wick, arm slam, wax rain */
		if (e->timer % (int)diff_mul(100, 80, 64) == 20) {
			Bullet* bl = bullet_spawn(BK_FLAME, x, b->y - b->h - 10, (player_cx() - x) / 50.0f, -5, BF_GRAVITY | BF_FLOORKILL | ((e->timer / 80) % 3 == 2 ? BF_PARRY : 0));
			if (bl) bl->r = 6;
			audio_sfx(SFX_WHOOSH, 0.5f);
		}
		if (e->timer % 220 == 100) { e->state = 1; e->p[0] = 0; }
		if (e->state == 1) {
			e->p[0]++;
			if (e->p[0] < 40) { if ((int)e->p[0] == 1) { boss_warn(x - 120, b->y - 30, 90, 30, 40); } }
			else if (e->p[0] < 60) hz_rect(x - 120, b->y - 30, 90, 30);
			else e->state = 0;
			if ((int)e->p[0] == 40) { cam_shake(6); audio_sfx(SFX_EXPLODE, 0.8f); }
		}
		if (e->timer % 50 == 25) { Bullet* bl = bullet_spawn(BK_WAX, G.camX + frange(20, 300), G.camY - 10, 0, 1, BF_GRAVITY | BF_FLOORKILL); if (bl) bl->r = 5; }
		break;
	default: break;
	}
}

void enemy_update(void) {
	float cr = G.camX + TOP_W + 30;
	for (int i = 0; i < MAX_ENEMIES; i++) {
		Enemy* e = &g_en[i];
		if (!e->active) continue;
		Body* b = &e->body;
		if (!e->awake) {
			if (b->x < cr && b->x > G.camX - 60 && (!enemy_is_miniboss(e->type) || level_miniboss_active())) e->awake = 1;
			else continue;
		}
		e->t++;
		e->flash *= 0.8f;
		float x = b->x, y = cy(e);
		switch (e->type) {
		case EN_ACORN: walker(e, 0.8f); break;
		case EN_RAT:
			if (e->state == 0) { e->facing = (int)dirTo(e); e->state = 1; }
			walker(e, 2.3f);
			if (b->x < G.camX - 80) e->active = 0;
			break;
		case EN_CANDLE:
			if (++e->timer % 150 < 40) {
				b->vx = 0; b->vy = clampf(b->vy + g_world.gravity, -10, 7); body_move(b);
				e->facing = (int)dirTo(e);
				if (e->timer % 150 == 30) { Bullet* bl = bullet_spawn(BK_FLAME, x + e->facing * 8, y - 8, e->facing * 2.6f, 0, (e->timer / 150) % 3 == 1 ? BF_PARRY : 0); if (bl) bl->r = 4; }
			} else walker(e, 0.7f);
			break;
		case EN_MUSHROOM:
			b->vy = clampf(b->vy + g_world.gravity, -10, 7); b->vx = 0;
			if (++e->timer % 100 == 0 && b->onGround) b->vy = -5;
			if (e->timer % 100 == 18) {
				for (int k = -1; k <= 1; k++) { Bullet* bl = bullet_spawn(BK_SPORE, x, y - 8, k * 1.2f + dirTo(e) * 0.6f, -3.5f, BF_GRAVITY | BF_FLOORKILL | (k == 0 && irand(3) == 0 ? BF_PARRY : 0)); if (bl) { bl->r = 4; bl->p[0] = 5; bl->life = 200; } }
				audio_sfx(SFX_POP, 0.3f);
			}
			body_move(b);
			break;
		case EN_WASP:
			e->timer++;
			if (e->state == 0) {
				b->x = approachf(b->x, player_cx() + 60 * -dirTo(e), 1.0f);
				b->y = e->hy + sinf(e->t * 0.08f) * 18;
				if (e->timer > 120 && fabsf(b->x - player_cx()) < 120) { e->state = 1; e->timer = 0; e->p[0] = (player_cx() - b->x) / 40; e->p[1] = (player_cy() + 8 - b->y) / 40; }
			} else {
				if (e->timer < 15) { b->x += sinf(e->timer * 2.0f) * 1.5f; }
				else if (e->timer < 55) { b->x += e->p[0]; b->y += e->p[1]; }
				else { b->y = approachf(b->y, e->hy, 1.5f); if (e->timer > 90) { e->state = 0; e->timer = 0; } }
			}
			e->facing = (int)dirTo(e);
			break;
		case EN_LAMPGHOST:
			b->x = e->hx + sinf(e->t * 0.02f) * 30; b->y = e->hy + sinf(e->t * 0.05f) * 8;
			if (++e->timer % 120 == 0) { Bullet* bl = bullet_aimed(BK_FLAME, x, y, 2.2f, (e->timer / 120) % 2 ? BF_PARRY : 0); if (bl) bl->r = 5; audio_sfx(SFX_WHOOSH, 0.3f); }
			break;
		case EN_CHIMNEY:
			if (++e->timer % 110 == 0 && fabsf(x - player_cx()) < 260) {
				float t = 55, tx = player_cx();
				Bullet* bl = bullet_spawn(BK_BRICK, x, b->y - b->h, (tx - x) / t, -5.5f, BF_GRAVITY | BF_FLOORKILL | ((e->timer / 110) % 3 == 2 ? BF_PARRY : 0));
				if (bl) { bl->r = 5; bl->vrot = 0.2f; }
				part_burst(PT_SMOKE, x, b->y - b->h, 3, 1, 5, C_GREY);
			}
			break;
		case EN_WAXDRONE:
			b->x += e->facing * 1.2f;
			if (fabsf(b->x - e->hx) > 90) e->facing = -e->facing;
			b->y = e->hy + sinf(e->t * 0.1f) * 4;
			if (++e->timer % 50 == 0 && fabsf(b->x - player_cx()) < 50) { Bullet* bl = bullet_spawn(BK_WAX, x, y + 6, 0, 1, BF_GRAVITY | BF_FLOORKILL); if (bl) bl->r = 4; }
			break;
		case EN_VENT: {
			int c = (e->t + (int)e->hx) % 150;
			e->state = c > 100 ? 2 : (c > 70 ? 1 : 0);
			if (e->state == 1 && (e->t & 3) == 0) part_spawn(PT_SMOKE, x + frange(-5, 5), b->y - 4, 0, -0.5f, 20, 3, C_WHITE);
			if (e->state == 2) { hz_rect(x - 8, b->y - 70, 16, 70); if ((e->t & 1) == 0) part_spawn(PT_SMOKE, x + frange(-6, 6), b->y - frange(0, 60), 0, -2, 18, 5, C_WHITE); }
		} break;
		default: update_mb(e); break;
		}
		if (!e->active) continue;
		x = b->x; y = cy(e);
		if (e->type != EN_VENT) {
			hurt_rect(x - b->w * 0.5f, b->y - b->h, b->w, b->h, OWN_ENEMY, i);
			/* body contact damage (slightly smaller box) */
			hz_rect(x - b->w * 0.35f, b->y - b->h * 0.85f, b->w * 0.7f, b->h * 0.8f);
		}
		if (b->y > g_world.killY + 40) e->active = 0;
	}
}

/* ---------------- drawing ---------------- */
static void draw_one(Enemy* e) {
	Body* b = &e->body;
	float x = b->x, y = b->y, t = ink_anim_time((float)e->t);
	float f = clampf(e->flash, 0, 1) * 0.6f;
	float bb = beat_hop();
	ink_push(); ink_translate(x, y);
	ink_scale(1 + bb * 0.05f, 1 - bb * 0.06f);  /* rubber hose bounce in time with the music */
	if (e->type < EN_MB_STUMP && e->type != EN_VENT && e->type != EN_CHIMNEY) ink_scale((float)-e->facing, 1);
	switch (e->type) {
	case EN_ACORN: {
		float w = sinf(t * 0.3f) * 3;
		ink_limb(-3, -3, -3 + w, 0, 2, 2, C_INK, 0); ink_limb(3, -3, 3 - w, 0, 2, 2, C_INK, 0);
		ink_ellipse(0, -8, 7, 7, col_mix(HEXC(0xa86b32), C_WHITE, f), 1.3f);
		ink_ellipse(0, -13, 8, 4, HEXC(0x6b4a24), 1.2f);
		ink_limb(0, -17, 2, -20, 1.5f, 1.5f, C_BROWN, 0);
		ink_eye(-3, -8, 2, 2.5f, -1, 0, 0.3f); ink_eye(1.5f, -8, 2, 2.5f, -1, 0, 0.3f);
	} break;
	case EN_MUSHROOM: {
		float sq = b->onGround ? 1 : 1.1f;
		ink_scale(1 / sq, sq);
		ink_ellipse(0, -6, 6, 6, C_CREAM, 1.3f);
		ink_ellipse(0, -13, 11, 7, col_mix(C_RED, C_WHITE, f), 1.5f);
		ink_dot(-4, -15, 2, C_WHITE); ink_dot(4, -14, 1.6f, C_WHITE); ink_dot(0, -18, 1.4f, C_WHITE);
		ink_eye(-2, -6, 1.6f, 2.2f, -1, 0, 0.5f); ink_eye(2, -6, 1.6f, 2.2f, -1, 0, 0.5f);
	} break;
	case EN_WASP: {
		float fla = sinf(t * 0.9f) * 4;
		ink_ellipse(2, -14 - fla, 4, 6, col_alpha(C_WHITE, 0.7f), 1);
		ink_ellipse(5, -6, 7, 5, col_mix(C_MUSTARD, C_WHITE, f), 1.3f);
		ink_line(3, -10, 3, -2, 2, C_INK); ink_line(7, -10, 7, -2, 2, C_INK);
		ink_tri(11, -7, 15, -6, 11, -5, C_INK, 0);
		ink_circle(-4, -7, 4, C_MUSTARD, 1.2f);
		ink_eye(-5, -8, 1.8f, 2.2f, -1, 0, 0.4f);
	} break;
	case EN_RAT: {
		float w = sinf(t * 0.6f) * 2;
		ink_hose(7, -4, 14, -10, 18, -4, 1.2f, HEXC(0xc99a8a), 0);
		ink_ellipse(0, -5, 9, 5, col_mix(C_GREY, C_WHITE, f), 1.3f);
		ink_circle(-8, -6, 4, C_GREY, 1.2f);
		ink_circle(-6, -10, 2.2f, HEXC(0xc99a8a), 0.8f);
		ink_dot(-12, -6, 1.2f, C_PINK);
		ink_dot(-9, -7, 1, C_INK);
		ink_limb(-4, -1, -4 + w, 0, 1.5f, 1.5f, C_INK, 0); ink_limb(4, -1, 4 - w, 0, 1.5f, 1.5f, C_INK, 0);
	} break;
	case EN_LAMPGHOST: {
		ink_ellipse(0, -9, 8, 10, col_alpha(col_mix(C_CREAM, C_WHITE, f), 0.85f), 1.3f);
		ink_tri(-8, -6, 0, 6 + sinf(t * 0.2f) * 3, 8, -6, col_alpha(C_CREAM, 0.85f), 0);
		ink_rect(-4, -24, 8, 6, C_INK, 1);
		ink_dot(0, -12, 3, col_alpha(C_ORANGE, 0.8f));
		ink_dot(-3, -9, 1.2f, C_INK); ink_dot(3, -9, 1.2f, C_INK);
	} break;
	case EN_CHIMNEY:
		ink_rect(-10, -26, 20, 26, col_mix(HEXC(0xa24f36), C_WHITE, f), 1.5f);
		ink_rect(-12, -30, 24, 6, C_INK, 1);
		ink_line(-10, -18, 10, -18, 1, col_alpha(C_INK, 0.5f)); ink_line(-10, -9, 10, -9, 1, col_alpha(C_INK, 0.5f));
		ink_eye(-4, -14, 2.4f, 3, dirTo(e), 0, (e->timer % 110) > 90 ? 0 : 0.5f); ink_eye(4, -14, 2.4f, 3, dirTo(e), 0, (e->timer % 110) > 90 ? 0 : 0.5f);
		break;
	case EN_WAXDRONE:
		ink_ellipse(0, -6, 9, 6, col_mix(HEXC(0xf3e2b3), C_WHITE, f), 1.3f);
		ink_line(-10, -12, 10, -12, 1.5f, C_INK);
		ink_ellipse(sinf(t * 1.2f) * 8, -13, 6, 1.5f, C_GREY, 0.8f);
		ink_eye(0, -6, 2.5f, 3, 0, 1, 0.2f);
		ink_ellipse(0, 1, 2, 3, HEXC(0xf3e2b3), 0.8f);
		break;
	case EN_CANDLE: {
		float w = sinf(t * 0.3f) * 2;
		ink_limb(-3, -3, -3 + w, 0, 2, 2, C_INK, 0); ink_limb(3, -3, 3 - w, 0, 2, 2, C_INK, 0);
		ink_rect(-6, -22, 12, 20, col_mix(C_CREAM, C_WHITE, f), 1.3f);
		ink_ellipse(-3, -21, 2, 4, C_CREAM, 0.8f);
		ink_limb(0, -22, 0, -26, 1, 1, C_INK, 0);
		ink_ellipse(0, -29, 2.5f, 4 + sinf(t * 0.5f), C_ORANGE, 0.8f);
		ink_eye(-2.5f, -15, 1.8f, 2.4f, -1, 0, 0.3f); ink_eye(2, -15, 1.8f, 2.4f, -1, 0, 0.3f);
	} break;
	case EN_VENT:
		ink_rect(-10, -5, 20, 5, C_GREY, 1.3f);
		for (int k = -1; k <= 1; k++) ink_line(k * 5.0f, -4, k * 5.0f, -1, 1, C_INK);
		if (e->state == 1) ink_text(0, -20, 10, C_RED, ALIGN_CENTER, "!");
		if (e->state == 2) for (int k = 0; k < 5; k++) ink_dot(sinf(t * 0.3f + k) * 4, -k * 14 - 6, 7 + k, col_alpha(C_WHITE, 0.7f));
		break;
	case EN_MB_STUMP: {
		uint32_t bark = col_mix(HEXC(0x6b4a2c), C_WHITE, f);
		ink_rect(-34, -70, 68, 70, bark, 2);
		ink_ellipse(0, -70, 34, 8, HEXC(0xc9a26a), 2);
		ink_ring(0, -70, 20, 1, col_alpha(C_INK, 0.5f)); ink_ring(0, -70, 10, 1, col_alpha(C_INK, 0.5f));
		for (int k = -1; k <= 1; k += 2) ink_hose(k * 30, -6, k * 44, -2, k * 50, 0, 6, bark, 1.5f);
		ink_hose(30, -40, 50, -60, 46, -80, 5, bark, 1.5f);
		ink_ellipse(46, -84, 12, 8, C_GREEN, 1.5f);
		ink_eye(-12, -44, 6, 7, -1, 0.3f, 0.35f); ink_eye(10, -44, 6, 7, -1, 0.3f, 0.35f);
		ink_limb(-20, -54, -6, -50, 3, 2, C_INK, 0); ink_limb(4, -50, 18, -54, 2, 3, C_INK, 0);
		ink_ellipse(-2, -24, 14, 6 + (e->timer % 90 > 20 && e->timer % 90 < 40 ? 4 : 0), C_INK, 0);
	} break;
	case EN_MB_CAT: {
		ink_scale((float)e->facing, 1);
		uint32_t fur = col_mix(HEXC(0x4a4a5a), C_WHITE, f);
		ink_ellipse(0, -24, 24, 22, fur, 2);
		ink_ellipse(0, -18, 14, 12, C_CREAM, 1);
		/* accordion */
		float sq = sinf(e->t * 0.15f) * 4;
		ink_rect(-26, -32, 12, 22, C_RED, 1.5f);
		for (int k = 0; k < 4; k++) ink_rect(-14 + k * (5 + sq * 0.3f), -30, 4 + sq * 0.3f, 18, k % 2 ? C_CREAM : C_INK, 0.8f);
		ink_rect(8 + sq, -32, 12, 22, C_RED, 1.5f);
		ink_circle(0, -52, 16, fur, 2);
		ink_tri(-14, -60, -10, -76, -3, -64, fur, 1.5f); ink_tri(14, -60, 10, -76, 3, -64, fur, 1.5f);
		ink_ellipse(0, -46, 8, 5, C_CREAM, 1);
		ink_eye(-6, -55, 3.5f, 4.5f, 1, 0, 0.5f); ink_eye(6, -55, 3.5f, 4.5f, 1, 0, 0.5f);
		ink_dot(0, -48, 2, C_PINK);
		for (int k = -1; k <= 1; k += 2) { ink_line(k * 4.0f, -47, k * 16.0f, -49, 0.8f, C_INK); ink_line(k * 4.0f, -46, k * 16.0f, -44, 0.8f, C_INK); }
		ink_ellipse(-12, -2, 8, 4, fur, 1.3f); ink_ellipse(12, -2, 8, 4, fur, 1.3f);
		ink_hose(20, -10, 36, -14, 32, -34, 4, fur, 1.3f);
	} break;
	case EN_MB_GOLEM: {
		uint32_t wax = col_mix(HEXC(0xe9d9a8), C_WHITE, f);
		ink_ellipse(0, -36, 28, 36, wax, 2);
		for (int k = 0; k < 5; k++) ink_ellipse(-20 + k * 10, -66 + (k % 2) * 6, 4, 10, wax, 1.2f);
		ink_limb(0, -72, 0, -84, 2, 2, C_INK, 0);
		ink_ellipse(0, -92, 5, 9 + sinf(e->t * 0.4f) * 2, C_ORANGE, 1.2f);
		ink_ellipse(0, -90, 2.5f, 5, C_MUSTARD, 0);
		ink_eye(-9, -44, 5, 6, -1, 0, 0.3f); ink_eye(9, -44, 5, 6, -1, 0, 0.3f);
		ink_ellipse(0, -28, 9, 4, C_INK, 0);
		float slam = e->state == 1 ? clampf(e->p[0] / 40, 0, 1) : 0;
		float ax = -30 - slam * 50, ay = -40 + slam * 34;
		ink_limb(-22, -40, ax, ay, 10, 14, wax, 1.6f);
		ink_limb(22, -40, 34, -16, 10, 12, wax, 1.6f);
	} break;
	default: break;
	}
	ink_pop();
}

void enemy_draw(void) {
	for (int i = 0; i < MAX_ENEMIES; i++) if (g_en[i].active && (g_en[i].awake || g_en[i].body.x < G.camX + TOP_W + 60)) draw_one(&g_en[i]);
}
