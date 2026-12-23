// rootprobe/gpu/panel.h with a made-up panel.
#include <stdio.h>
#include "../rootprobe/gpu/panel.h"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)
static void seal(uint8_t *b){uint8_t s=0;for(int i=0;i<127;i++)s=(uint8_t)(s+b[i]);b[127]=(uint8_t)-s;}
int main(void){
	uint8_t e[EDID_BLOCK]={0,255,255,255,255,255,255,0};e[18]=1;
	for(int i=12;i<18;i++)e[i]=9;for(int i=25;i<35;i++)e[i]=(uint8_t)i;
	e[54]=1;e[55]=2;e[57]=0xff;e[75]=0xff;e[80]='S';e[93]=0xfd;e[95]=48;seal(e);
	CHECK(edid_ok(e));e[20]^=1;CHECK(!edid_ok(e));e[20]^=1;
	edid_nameless(e);
	for(int i=12;i<18;i++)CHECK(!e[i]);
	CHECK(!e[80]&&e[25]==25&&e[34]==34&&e[54]==1&&e[57]==0xff&&e[95]==48);      // a timing and the range stay
	puts("OK");return 0;}
