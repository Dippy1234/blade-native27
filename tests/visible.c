#include <assert.h>
#define BLADE_VISIBLE
#include "../efi/main.c"
static int ticks,fills,escape,fail,prints;
static U pause_mock(U delay){
 assert(delay==100000);
 ticks++;
 return fail;
}
static U keys(void *input,SurveyKey *k){
 assert(input&&ticks>=20);
 k->unicode=13;
 if(escape)k->scan=0x17;
 return 0;
}
static U output(void *out,const W *s){
 assert(out&&s);
 prints++;
 return 0;
}
static U draw(Gop *g,Pixel *p,D op,U sx,U sy,U x,U y,U w,U h,U delta){
 Info *info=g->mode->info;
 assert(p&&!op&&!sx&&!sy&&!delta&&w&&h);
 assert(x+w<=info->width&&y+h<=info->height);
 fills++;
 return fail;
}
int main(void){
 Services s={0};
 s.slot[28]=pause_mock;
 Console c={0,output};
 con=&c;
 SurveyInput in={0,keys,0};
 System st={.boot=&s,.in=&in};
 Info info={.width=1920,.height=1080};
 Mode m={.info=&info};
 Gop g={.mode=&m,.blt=draw};
 visible_wait(&st,&g);
 assert(ticks==300&&fills>50&&prints>=90);
 ticks=fills=0;
 escape=1;
 visible_wait(&st,0);
 assert(ticks==20&&!fills);
 st.in=0;
 ticks=0;
 info.width=63;
 visible_wait(&st,&g);
 assert(ticks==300&&!fills);
 info.width=64;
 info.height=40;
 banner(&g);
 assert(fills>50);
 ticks=fills=0;
 fail=1;
 visible_wait(&st,&g);
 assert(ticks==1&&fills==1);
 return 0;
}
