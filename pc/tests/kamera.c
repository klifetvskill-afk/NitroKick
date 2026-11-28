#include "scene.h"
#include <stdio.h>
void soft_clear(unsigned rgb); void soft_save(const char* path);
int main(int c,char**v){ scene_init(); MatchSetup s={0,1,1,3,{0}}; Game g; game_init(&g,&s); scene_set_map(0); g.state=ST_PLAY;
 float xs[3][3]={{-3,3,0},{-20,22,5},{-30,-26,-28}}; char p[300];
 for(int k=0;k<3;k++){ g.cars[0].pos=v2(xs[k][0],CAR_HH); g.cars[1].pos=v2(xs[k][1],CAR_HH); g.cars[1].ang=PI; g.cars[1].face=-1; g.ball.pos=v2(xs[k][2],BALL_R+ (k==1?6:0));
  Camera cam={0}; scene_camera_reset(&cam,&g); for(int f=0;f<200;f++) scene_camera_update(&cam,&g,1/60.f);
  printf("Abstand Autos %.0f -> Zoom-Distanz %.1f, Kamera x=%.1f y=%.1f\n",fabsf(xs[k][1]-xs[k][0]),cam.dist,cam.x,cam.y);
  soft_clear(g.map.sky); scene_draw_game(&g,&cam); snprintf(p,300,"%s/cam%d.ppm",v[1],k); soft_save(p);} }
