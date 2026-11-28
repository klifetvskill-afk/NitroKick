#include "game.h"
#include <stdio.h>
int main(){ float angs[5]={PI,PI/2,-PI/2,2.5f,-2.8f}; int faces[5]={1,1,-1,-1,1}; int ok=0;
 for(int k=0;k<5;k++){ MatchSetup s={0,1,0,3,{0}}; Game g; game_init(&g,&s); g.ncars=1; g.state=ST_PLAY; Car*c=&g.cars[0];
  c->pos=v2(0,7); c->ang=angs[k]; c->face=faces[k]; c->grounded=0; c->jumps=2; c->vel=v2(5,0); c->angVel=0;
  for(int f=0;f<120;f++){ c->in.sx=0; c->in.sy=0; c->in.boost=0; game_update(&g,1/60.f); }
  V2 u=car_up(c); printf("Start %5.0f Grad face %+d -> gelandet=%d up=(%.2f,%.2f) y=%.2f\n",angs[k]*57.3f,faces[k],c->grounded,u.x,u.y,c->pos.y); if(c->grounded&&u.y>0.95f) ok++; }
 // Stick gehalten (kein Assist), Dach voran
 MatchSetup s={0,1,0,3,{0}}; Game g; game_init(&g,&s); g.ncars=1; g.state=ST_PLAY; Car*c=&g.cars[0];
 c->pos=v2(0,7); c->ang=-PI/2; c->face=1; c->grounded=0; c->jumps=2; c->vel=v2(0,-3);
 for(int f=0;f<120;f++){ c->in.sx=0; c->in.sy=-1; game_update(&g,1/60.f);} V2 u=car_up(c);
 printf("Nase nach unten gehalten -> gelandet=%d up=(%.2f,%.2f)\n",c->grounded,u.x,u.y); if(c->grounded&&u.y>0.95f) ok++;
 printf("%d/6 auf den Raedern\n",ok); }
