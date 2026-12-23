#include "deep_idle.h"
#include <stdio.h>
int main(void){static const uint64_t us[]={0,19,20,599,600,1999,2000,4999,5000,1000000};
	for(unsigned l=0;l<7;l++){for(unsigned i=0;i<10;i++)printf("%u",blade_rest_for(l,us[i]*1000));puts("");}
	for(unsigned l=0;l<BLADE_IDLE_LEVELS;l++)printf("%x ",blade_rests[l].hint);puts("");return 0;}
