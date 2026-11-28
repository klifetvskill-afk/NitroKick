// Test: Flips in alle 8 Richtungen
#include "game.h"
#include <stdio.h>
int main(){ float d[8][2]={{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1},{0,-1},{1,-1}}; int ok=0;
 for(int k=0;k<8;k++){ MatchSetup s={0,1,0,3,{0}}; Game g; game_init(&g,&s); g.ncars=1; g.state=ST_PLAY; Car*c=&g.cars[0];
  c->pos=v2(0,10); c->ang=0; c->face=1; c->grounded=0; c->jumps=1; c->jumpTimer=0.2f; c->vel=v2(0,0);
  c->in.sx=d[k][0]*0.8f; c->in.sy=d[k][1]*0.8f; c->in.jumpPressed=1; game_update(&g,1/60.f);
  float spun=0; for(int f=0;f<40;f++){ c->in.sx=c->in.sy=0; float a=c->ang; game_update(&g,1/60.f); spun+=wrapAngle(c->ang-a);} 
  int flip = c->dodgeTimer<=0 && fabsf(spun)>5.5f;
  printf("Stick (%+.0f,%+.0f): Flip=%d Drehung=%+.0f Grad, Schub=(%+.1f,%+.1f)\n",d[k][0],d[k][1],flip,spun*57.3f,c->vel.x,c->vel.y); ok+=flip; }
 printf("%d/8 Richtungen flippen\n",ok); return ok!=8; }
