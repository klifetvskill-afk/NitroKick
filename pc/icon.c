// Rendert das HOME-Menue-Icon (Auto + Ball), Hintergrund wird in Python ergaenzt
#include "../source/scene.h"
#include <stdio.h>
void soft_clear(unsigned rgb); void soft_save(const char* path);
void scene_draw_icon(const CarStyle* st, int team);
int main(int argc, char** argv) {
	scene_init();
	CarStyle st = { 0, 0, 0, 3, 0, 1 };
	soft_clear(0xFF00FF);
	scene_draw_icon(&st, 0);
	soft_save(argc > 1 ? argv[1] : "icon.ppm");
	return 0;
}
