/* worldmap.h - overworld map: three islands of nodes (levels, bosses, shop) */
#ifndef INK_WORLDMAP_H
#define INK_WORLDMAP_H

void map_init(void);
void map_enter(void);
void map_update(void);
void map_draw_top(void);
void map_draw_bottom(void);
int map_area_unlocked(int area);

#endif
