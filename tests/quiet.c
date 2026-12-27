// efi/quiet.h with pretend firmware: the logo in the middle of a black screen, no text without "-v".
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "../efi/types.h"
static Console *con;
#include "../efi/quiet.h"
enum { WIDE=2400, HIGH=1600 };
static D screen[WIDE*HIGH];static int printed;static Options options;
static U say(void *c,const W *s){printed++;return 0;}
static U handle(void *h,Guid *id,void **out){*out=&options;return 0;}
static U blt(Gop *g,const void *from,D how,U a,U b,U x,U y,U w,U h,U stride){
    assert(x+w<=WIDE&&y+h<=HIGH);
    for(U j=0;j<h;j++)for(U i=0;i<w;i++)screen[(y+j)*WIDE+x+i]=how==2?((const D*)from)[j*w+i]:*(const D*)from;
    return 0;
}
int main(int n,char **v){
    static Services s;static Console c={.print=say};con=&c;s.slot[16]=handle;
    assert(!wants_text(&s,0));
    static W text[]=L"-v",other[]=L"-x";
    options.options=text;options.size=sizeof(text);assert(wants_text(&s,0));
    options.size=2;assert(!wants_text(&s,0));options.options=other;options.size=sizeof(other);assert(!wants_text(&s,0));
    puts16(L"x");assert(printed==1);diagnose=0;puts16(L"x");assert(printed==1);
    Info i={.width=WIDE,.height=HIGH,.stride=WIDE,.format=1};Mode m={.info=&i};Gop g={.blt=blt,.mode=&m};
    memset(screen,0x55,sizeof(screen));logo(&g);
    int x0=WIDE,x1=0,y0=HIGH,y1=0;
    for(int y=0;y<HIGH;y++)for(int x=0;x<WIDE;x++)if(screen[y*WIDE+x]>0x101010){if(x<x0)x0=x;if(x>x1)x1=x;if(y<y0)y0=y;if(y>y1)y1=y;}
    assert(x0>=1200-LOGO_W/2&&x1<1200+LOGO_W/2&&y0>=800-LOGO_H/2&&y1<800+LOGO_H/2&&x1-x0>LOGO_W/2&&y1-y0>LOGO_H/2&&!screen[0]);
    if(n>1){FILE *f=fopen(v[1],"wb");fprintf(f,"P6 %d %d 255\n",WIDE,HIGH);for(int k=0;k<WIDE*HIGH;k++){fputc(screen[k]>>16,f);fputc(screen[k]>>8,f);fputc(screen[k],f);}fclose(f);}
    const char *in[]={"-v a=1 validation_disables=0x279a0 b=2","-v a=1 validation_disables=0x279a0","-v a=1 xvalidation_disables=1 b","","-v validation_disables= c"};
    for(int k=0;k<5;k++){                                   /* Diagnose Mode: that one option gone, the others untouched, the length the same */
        char b[99],want[99];strcpy(b,in[k]);strcpy(want,in[k]);char *w=strstr(want," validation_disables=");
        if(w)for(w++;*w&&*w!=' ';w++)*w=' ';
        with_checks(b);assert(!strcmp(b,want)&&strlen(b)==strlen(in[k]));
    }
    puts("ok");
}
