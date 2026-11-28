/*
 * save.h - Save System. Progress is stored as one small binary record with a
 * magic number, version and checksum: sdmc:/3ds/Inkbound/save.bin
 */
#ifndef INK_SAVE_H
#define INK_SAVE_H
#include <stdint.h>
#include "input.h"

#define SAVE_MAGIC 0x4B4E4B49u /* "IKNK" */
#define SAVE_VERSION 5

typedef struct {
	uint32_t magic, version;
	uint8_t bossBeaten[5];     /* bit0 easy, bit1 normal, bit2 expert */
	int8_t bossGrade[5];       /* best grade index (-1 none) */
	uint8_t levelDone[3];
	uint8_t levelCoins[3];     /* bitmask of collected coins per level */
	int8_t levelGrade[3];
	uint16_t coins;            /* spendable currency */
	uint16_t totalCoins;
	uint8_t weaponOwned[4];
	uint8_t weaponLevel[4];    /* 1..3 */
	uint8_t charmsOwned;       /* bit per CHARM_* */
	int8_t charm;              /* equipped charm, -1 none */
	uint8_t supersOwned;       /* bit per SUPER_* */
	uint8_t super;             /* equipped super art */
	int8_t equip[2];           /* equipped shots (equip[1] may be -1) */
	uint8_t musicVol, sfxVol;  /* 0..10 */
	uint8_t stereo3d, grain, showFps;
	uint8_t lastDiff;
	uint8_t mapNode;
	uint8_t mapCoins;          /* hidden coins found on the overworld */
	uint16_t mapX, mapY;       /* player position on the overworld */
	uint8_t npcTalked;
	uint8_t started;
	uint32_t bind[ACT_COUNT];
	uint32_t playFrames;
	uint32_t deaths;
	uint32_t checksum;
} SaveData;

extern SaveData g_save;

void save_defaults(void);
int save_load(void);   /* 1 = loaded, 0 = defaults */
int save_write(void);
void save_apply_settings(void);

/* platform hooks (main_3ds.c / pc) */
int plat_read_file(const char* name, void* buf, int maxLen);
int plat_write_file(const char* name, const void* buf, int len);

#endif
