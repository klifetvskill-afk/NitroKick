/* save.c - Save System implementation */
#include "save.h"
#include "audio.h"
#include "game.h"
#include <string.h>
#include <stddef.h>

SaveData g_save;

static uint32_t checksum(const SaveData* s) {
	const uint8_t* p = (const uint8_t*)s;
	uint32_t h = 2166136261u;
	for (size_t i = 0; i < offsetof(SaveData, checksum); i++) { h ^= p[i]; h *= 16777619u; }
	return h;
}

void save_defaults(void) {
	memset(&g_save, 0, sizeof(g_save));
	g_save.magic = SAVE_MAGIC; g_save.version = SAVE_VERSION;
	for (int i = 0; i < 5; i++) g_save.bossGrade[i] = -1;
	for (int i = 0; i < 3; i++) g_save.levelGrade[i] = -1;
	g_save.weaponOwned[0] = 1;
	for (int i = 0; i < 4; i++) g_save.weaponLevel[i] = 1;
	g_save.equip[0] = 0; g_save.equip[1] = -1;
	g_save.charm = -1; g_save.supersOwned = 1; g_save.super = 0;
	g_save.musicVol = 7; g_save.sfxVol = 8;
	g_save.stereo3d = 1; g_save.grain = 1; g_save.showFps = 0;
	g_save.lastDiff = DIFF_NORMAL;
	input_default_bindings();
	memcpy(g_save.bind, g_bind, sizeof(g_bind));
}

int save_load(void) {
	SaveData tmp;
	int n = plat_read_file("save.bin", &tmp, sizeof(tmp));
	if (n != (int)sizeof(tmp) || tmp.magic != SAVE_MAGIC || tmp.version != SAVE_VERSION || tmp.checksum != checksum(&tmp)) {
		save_defaults();
		save_apply_settings();
		return 0;
	}
	g_save = tmp;
	/* sanity: bindings must be valid buttons */
	for (int a = 0; a < ACT_COUNT; a++) if (g_save.bind[a] == 0) { input_default_bindings(); memcpy(g_save.bind, g_bind, sizeof(g_bind)); break; }
	g_save.weaponOwned[0] = 1;
	g_save.supersOwned |= 1;
	if (g_save.equip[0] < 0 || g_save.equip[0] > 3 || !g_save.weaponOwned[g_save.equip[0]]) g_save.equip[0] = 0;
	if (g_save.equip[1] > 3 || (g_save.equip[1] >= 0 && !g_save.weaponOwned[g_save.equip[1]])) g_save.equip[1] = -1;
	save_apply_settings();
	return 1;
}

int save_write(void) {
	memcpy(g_save.bind, g_bind, sizeof(g_bind));
	g_save.magic = SAVE_MAGIC; g_save.version = SAVE_VERSION;
	g_save.checksum = checksum(&g_save);
	return plat_write_file("save.bin", &g_save, sizeof(g_save)) == (int)sizeof(g_save);
}

void save_apply_settings(void) {
	memcpy(g_bind, g_save.bind, sizeof(g_bind));
	/* secondary shoulder buttons, unless the player bound them elsewhere */
	memset(g_bind2, 0, sizeof(g_bind2));
	g_bind2[ACT_DASH] = BTN_ZL; g_bind2[ACT_LOCK] = BTN_ZR;
	for (int a = 0; a < ACT_COUNT; a++) for (int b = 0; b < ACT_COUNT; b++) if (g_bind2[b] && g_bind[a] == g_bind2[b]) g_bind2[b] = 0;
	audio_set_volume(g_save.musicVol / 10.0f, g_save.sfxVol / 10.0f);
}
