// Erzeugt Screenshots aller Bildschirme (oben 3D + 2D, unten 2D)
#include "../source/ui.h"
#include "../source/scene.h"
#include <stdio.h>
#include <string.h>
extern FILE* g_uilog;
void soft_clear(unsigned rgb); void soft_save(const char* path);
void ui_debug_step_match(int frames); void ui_debug_set_result(int win); void ui_debug_force_goal(int team, int shot);
enum { APP_TITLE, APP_SETUP, APP_GARAGE, APP_HELP, APP_MATCH, APP_PAUSE, APP_RESULT, APP_PROFILE };
static void shot(const char* dir, const char* name) {
	char p[512];
	soft_clear(ui_top_clear_color());
	ui_draw_top3d();
	snprintf(p, sizeof p, "%s/%s_top.ppm", dir, name); soft_save(p);
	snprintf(p, sizeof p, "%s/%s_top.txt", dir, name); g_uilog = fopen(p, "w"); ui_draw_top2d(); fclose(g_uilog);
	snprintf(p, sizeof p, "%s/%s_bot.txt", dir, name); g_uilog = fopen(p, "w"); ui_draw_bottom(); fclose(g_uilog);
	g_uilog = NULL;
}
int main(int argc, char** argv) {
	const char* dir = argc > 1 ? argv[1] : ".";
	scene_init();
	ui_init(NULL, NULL);
	UiInput none; memset(&none, 0, sizeof none);
	for (int i = 0; i < 120; i++) ui_update(&none, 1.0f / 60);
	ui_debug_screen(APP_TITLE, 1.3f); shot(dir, "01_titel");
	ui_debug_screen(APP_SETUP, 1.3f); ui_update(&none, 0); ui_debug_screen(APP_SETUP, 1.3f); shot(dir, "02_setup");
	ui_debug_screen(APP_GARAGE, 2.0f); shot(dir, "03_garage");
	ui_debug_screen(APP_PROFILE, 1.3f); shot(dir, "04_profil");
	ui_debug_screen(APP_HELP, 1.3f); shot(dir, "05_steuerung");
	ui_debug_screen(APP_MATCH, 1.0f); ui_debug_step_match(60 * 3 + 120); shot(dir, "06_spiel");
	ui_debug_force_goal(0, 2); ui_debug_step_match(20); ui_debug_force_goal(0, 2); shot(dir, "07_tor");
	ui_debug_screen(APP_PAUSE, 1.0f); shot(dir, "08_pause");
	ui_debug_set_result(1); ui_debug_screen(APP_RESULT, 1.0f); shot(dir, "09_ergebnis");
	return 0;
}
