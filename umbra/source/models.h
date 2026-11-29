// Prozedurale Figuren (Gelenkmodelle mit Ellbogen/Knien) und Objektmodelle
#pragma once
#include "mesh.h"
#include <stddef.h>

enum { HM_HERO, HM_HUSK, HM_ARCHER, HM_BONE, HM_KNIGHT, HM_QUEEN, HM_COLOSSUS, HM_MIRA, HM_MERCHANT, HM_SPIRIT, HM_COUNT };
enum { QM_HOUND, QM_STAG, QM_COUNT };

typedef struct {
	float bob, lean, roll, twist;     // Becken: Hoehe, Vorneigung, Seitneigung, Drehung
	float chestP, chestT, chestR;     // Oberkoerper relativ zum Becken
	float headP, headY, headR;
	float armL[3], armR[3];           // Schulter: Nicken (negativ = nach vorn/oben), Abspreizen, Ausschwenken
	float elbowL, elbowR;             // Ellbogen (negativ = beugen)
	float legL, legR, legOutL, legOutR; // Huefte (negativ = Bein nach vorn)
	float kneeL, kneeR;               // Knie (positiv = beugen)
	float wpn, wpnRoll, shd;          // Waffe / Schild relativ zur Hand
	float hairX, hairZ, cape;         // Nachschwingen
	float piv, pivZ;                  // Drehpunkt ueber/vor dem Becken (Rolle: Mitte des zusammengerollten Koerpers)
	int hideWeapon, bowL, stowed; // stowed: Schwert in der Scheide, Schild auf dem Ruecken
} Pose;
#define POSE_NF ((int)(offsetof(Pose, hideWeapon) / sizeof(float)))
void pose_base(Pose* ps);
void pose_blend(Pose* cur, const Pose* target, float k);

// Vierbeiner
typedef struct { float phase, speed, headP, headY, lean, roll, crouch, tail, jaw, rear; } QPose;

// Objektmodelle
enum {
	OM_CHEST, OM_LID, OM_DOOR, OM_BOSSDOOR, OM_GATE, OM_SEALGATE, OM_CRACK, OM_BLOCK, OM_CRYSTAL, OM_EYE, OM_PLATE,
	OM_SHRINE, OM_POT, OM_HOOKPOST, OM_BRAZIER, OM_ARROW, OM_BOMB, OM_SEAL, OM_FLAME, OM_ORB, OM_RING, OM_PORTAL,
	OM_SKY, OM_SUN, OM_HOOK, OM_SHADOW, OM_KEY, OM_DROP, OM_MIRROR, OM_SPIKE, OM_LUMI, OM_LUMIWING, OM_COUNT
};
extern Mesh g_om[OM_COUNT];

void models_init(void);
extern V3 g_lodEye; // Kameraposition fuer die Wahl der Detailstufe
extern int g_forceLod; // >= 0: feste Detailstufe
extern int g_heroSword, g_heroShield; // gewaehlte Ausruestung (Modellvariante)
void models_build_objects(void);
void mdl_blade(Mesh* m, float len, float w, unsigned metal, unsigned hilt, int big);
// Zeichnet eine Figur; tip/base: Klingenspitze/-ansatz, head: Kopfmitte (alles optional)
void hum_draw(int model, const Pose* ps, V3 pos, float yaw, float scale, unsigned tint, float alpha, V3* tip, V3* base, V3* head);
void quad_draw(int model, const QPose* q, V3 pos, float yaw, float scale, unsigned tint, float alpha, V3* headPos);
