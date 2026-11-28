// Prozedurale Figuren (Gelenkmodelle) und Objektmodelle
#pragma once
#include "mesh.h"

enum { HM_HERO, HM_HUSK, HM_ARCHER, HM_KNIGHT, HM_QUEEN, HM_COLOSSUS, HM_MIRA, HM_MERCHANT, HM_SPIRIT, HM_COUNT };
enum { QM_HOUND, QM_STAG, QM_COUNT };

typedef struct {
	float bob, lean, twist, headP;
	float armL[3], armR[3];   // Nicken, Seitwaerts (Rollen), Gieren an der Schulter
	float legL, legR, kneeL, kneeR;
	float wpn, shd;           // Klinge / Schild relativ zur Hand
	float cape;
	int hideWeapon, bowL;
} Pose;

// Objektmodelle
enum {
	OM_CHEST, OM_LID, OM_DOOR, OM_BOSSDOOR, OM_GATE, OM_SEALGATE, OM_CRACK, OM_BLOCK, OM_CRYSTAL, OM_EYE, OM_PLATE,
	OM_SHRINE, OM_POT, OM_HOOKPOST, OM_BRAZIER, OM_ARROW, OM_BOMB, OM_SEAL, OM_FLAME, OM_ORB, OM_RING, OM_PORTAL,
	OM_SKY, OM_SUN, OM_HOOK, OM_SHADOW, OM_KEY, OM_DROP, OM_MIRROR, OM_COUNT
};
extern Mesh g_om[OM_COUNT];

void models_init(void);
// Zeichnet eine Figur; tip/base: Weltposition von Klingenspitze und -ansatz (optional)
void hum_draw(int model, const Pose* ps, V3 pos, float yaw, float scale, unsigned tint, float alpha, V3* tip, V3* base);
void quad_draw(int model, float phase, float headP, float lean, V3 pos, float yaw, float scale, unsigned tint, float alpha, V3* headPos);
void pose_idle(Pose* ps, float t);
void pose_walk(Pose* ps, float phase, float amt);
