#include "game.h"
#include <stdio.h>
// Flip-Reset-Test: Auto faellt mit Raedern voran auf den Ball
int main(){ MatchSetup s={0,1,0,3,{0}}; Game g; game_init(&g,&s); g.ncars=1; g.state=ST_PLAY;
 Car*c=&g.cars[0]; c->pos=v2(0,9); c->ang=0; c->face=1; c->grounded=0; c->jumps=2; c->vel=v2(0,-4);
 g.ball.pos=v2(0,5); g.ball.vel=v2(0,0);
 for(int f=0;f<40;f++){ game_update(&g,1/60.f); if(c->flipReset){printf("Flip-Reset nach %d Frames, jumps=%d\n",f,c->jumps); 
   c->in.jumpPressed=1; c->in.sx=1; game_update(&g,1/60.f); printf("Flip ausgefuehrt: dodge=%.2f jumps=%d\n",c->dodgeTimer,c->jumps); return 0;} }
 printf("kein Flip-Reset\n"); return 1; }
