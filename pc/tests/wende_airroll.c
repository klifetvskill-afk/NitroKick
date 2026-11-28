#include "game.h"
#include <stdio.h>
int main(){ MatchSetup s={0,1,0,3,{0}}; Game g; game_init(&g,&s); g.ncars=1; g.state=ST_PLAY; Car*c=&g.cars[0];
 c->pos=v2(0,10); c->grounded=0; c->jumps=2; c->vel=v2(0,0); int f0=c->face;
 // L halten 0.5s -> Air Roll
 for(int f=0;f<30;f++){ c->in.lHeld=1; game_update(&g,1/60.f); c->pos=v2(0,10); c->vel=v2(0,0);} printf("L gehalten 0.5s: face %d->%d roll=%.2f\n",f0,c->face,c->rollAngle);
 c->in.lHeld=0; for(int f=0;f<20;f++){ game_update(&g,1/60.f); c->pos=v2(0,10); c->vel=v2(0,0);} 
 // R antippen -> 180 Grad
 float a0=c->ang*57.3f; c->in.rHeld=1; game_update(&g,1/60.f); game_update(&g,1/60.f); c->in.rHeld=0; game_update(&g,1/60.f);
 printf("R angetippt: Winkel %.0f -> %.0f (turnAnim=%.2f)\n",a0,c->ang*57.3f,c->turnAnim);
 // Boden: fahren nach rechts, dann L antippen
 c->pos=v2(0,CAR_HH); c->ang=0; c->face=1; c->grounded=1; c->vel=v2(14,0); c->in.lHeld=1; game_update(&g,1/60.f); c->in.lHeld=0; game_update(&g,1/60.f);
 printf("Boden-Wende: vel.x %.1f, Nase %.0f Grad\n",c->vel.x,c->ang*57.3f);
 // nach Landung Stick links -> sofort links
 c->pos=v2(0,CAR_HH+0.02f); c->ang=0; c->face=1; c->grounded=1; c->vel=v2(14,0);
 for(int f=0;f<6;f++){ c->in.sx=-1; game_update(&g,1/60.f);} printf("Stick links bei Tempo 14 rechts: nach 0.1s vel.x=%.1f Nase %.0f\n",c->vel.x,c->ang*57.3f);
}
