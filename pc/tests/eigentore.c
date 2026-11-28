#include "game.h"
#include <stdio.h>
int main(){ int shown=0; int modes[3]={0}; int wrongs=0, n=0; for(int m=0;m<5 && shown<400;m++) for(int ts=1;ts<=3;ts++){ MatchSetup s={m,ts,2,3,{0}}; Game g; game_init(&g,&s); g.cars[0].human=0;
 char last[256]=""; int lastMode=0, lastWrong=0; float lastBy=0;
 while(g.state!=ST_END){ V2 bv=g.ball.vel; game_update(&g,1/60.f);
  if(g.events&(EV_HIT|EV_BIGHIT)){ int lt=g.ball.lastTouch; if(lt>=0){ Car*c=&g.cars[lt]; float att=c->team==0?1:-1; lastMode=c->botMode; lastWrong=(c->pos.x-g.ball.pos.x)*att>0; lastBy=g.ball.pos.y;
    snprintf(last,256,"mode=%d wrong=%d car=(%.1f,%.1f) gr=%d dodge=%.2f aerial=%.2f ball=(%.1f,%.1f) vor=(%.1f,%.1f) nach=(%.1f,%.1f)",c->botMode,lastWrong,c->pos.x,c->pos.y,c->grounded,c->dodgeTimer,c->botAerial,g.ball.pos.x,g.ball.pos.y,bv.x,bv.y,g.ball.vel.x,g.ball.vel.y);} }
  if(g.events&EV_GOAL){ int lt=g.ball.lastTouch; if(lt>=0&&g.cars[lt].team!=g.lastGoalTeam){ n++; modes[lastMode]++; wrongs+=lastWrong; if(shown<8){printf("%s\n",last);shown++;} } } } }
 printf("Eigentore=%d nach Modus: Angriff=%d Unterst=%d Torwart=%d, von falscher Seite=%d\n",n,modes[0],modes[1],modes[2],wrongs); }
