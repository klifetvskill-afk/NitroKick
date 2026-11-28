/*
 * ui.h - UI Manager: title screen, HUD (bottom screen), pause, options,
 * control remapping, shop, results, game over, credits. All menus work with
 * D-pad + A/B and with the touch screen.
 */
#ifndef INK_UI_H
#define INK_UI_H

int ui_button(float x, float y, float w, float h, const char* label, int selected); /* returns 1 when tapped */
void ui_paper_bg(void);

void ui_title_update(void);
void ui_title_draw_top(void);
void ui_title_draw_bottom(void);

void ui_hud_draw_bottom(void);
int ui_hud_pause_tapped(void);

void ui_pause_open(void);
void ui_pause_update(void);
void ui_pause_draw_top(void);
void ui_pause_draw_bottom(void);

void ui_options_open(void);
int ui_options_active(void);
void ui_options_update(void);
void ui_options_draw_top(void);
void ui_options_draw_bottom(void);

void ui_shop_update(void);
void ui_shop_draw_top(void);
void ui_shop_draw_bottom(void);

void ui_results_update(void);
void ui_results_draw_top(void);
void ui_results_draw_bottom(void);

void ui_gameover_update(void);
void ui_gameover_draw_top(void);
void ui_gameover_draw_bottom(void);

void ui_credits_update(void);
void ui_credits_draw_top(void);
void ui_credits_draw_bottom(void);

void ui_draw_nibs(float x, float y, float s, int pose);

void ui_equip_open(void);
int ui_equip_active(void);
void ui_equip_update(void);
void ui_equip_draw_top(void);
void ui_equip_draw_bottom(void);

#endif
