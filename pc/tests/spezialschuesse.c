#include "game.h"
#include <stdio.h>
static const char* nm[]={"keiner","PURPLE","GOLD","KRITISCH","PINCH"};
static void setup(Game*g){ MatchSetup s={0,1,0,3,{0}}; game_init(g,&s); g->ncars=1; g->state=ST_PLAY; }
int main(){ Game g; Car*c;
 // Gold: Ball direkt hinter dem Heck, Auto steht, dann springen
 setup(&g); c=&g.cars[0]; c->pos=v2(0,CAR_HH); c->ang=0; c->face=1; g.ball.pos=v2(-CAR_HL-1.3f,BALL_R); g.ball.vel=v2(2.0f,0);
 game_update(&g,1/60.f); c->in.jumpPressed=1; game_update(&g,1/60.f);
 printf("Gold-Test:   Schuss=%s  Ballspeed=%.1f vel=(%.1f,%.1f)\n",nm[g.ball.shot],v2len(g.ball.vel),g.ball.vel.x,g.ball.vel.y);
 // Purple: Auto liegt mit Unterseite auf dem Ball (in der Luft), springen
 setup(&g); c=&g.cars[0]; g.ball.pos=v2(0,6); g.ball.vel=v2(0,0); c->pos=v2(0,6+BALL_R+CAR_HH-0.05f); c->ang=0; c->face=1; c->grounded=0; c->jumps=1; c->flipReset=1; c->vel=v2(0,-1);
 game_update(&g,1/60.f); c->in.jumpPressed=1; game_update(&g,1/60.f);
 printf("Purple-Test: Schuss=%s  Ballspeed=%.1f vel=(%.1f,%.1f)\n",nm[g.ball.shot],v2len(g.ball.vel),g.ball.vel.x,g.ball.vel.y);
 // Kritisch: Flip direkt in den Ball
 setup(&g); c=&g.cars[0]; c->pos=v2(0,2.5f); c->grounded=0; c->jumps=1; c->jumpTimer=0.1f; c->vel=v2(12,0); g.ball.pos=v2(3.0f,2.2f); g.ball.vel=v2(0,0);
 c->in.jumpPressed=1; c->in.sx=1; int best=0; float bs=0;
 for(int f=0;f<20;f++){ game_update(&g,1/60.f); c->in.jumpPressed=0; if(g.ball.shot){best=g.ball.shot; bs=v2len(g.ball.vel);} }
 printf("Krit-Test:   Schuss=%s  Ballspeed=%.1f\n",nm[best],bs);
 // Pinch: Auto faellt schnell auf Ball am Boden
 setup(&g); c=&g.cars[0]; g.ball.pos=v2(0,BALL_R); g.ball.vel=v2(0,0); c->pos=v2(-0.8f,BALL_R*2+CAR_HH+0.3f); c->grounded=0; c->jumps=2; c->vel=v2(10,-14);
 best=0; for(int f=0;f<20;f++){ game_update(&g,1/60.f); if(g.ball.shot==SHOT_PINCH){best=4;bs=v2len(g.ball.vel);break;} }
 printf("Pinch-Test:  Schuss=%s  Ballspeed=%.1f\n",nm[best],bs);
}
