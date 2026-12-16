#include <assert.h>
#define BLADE_SURVEY_END 0x104000
#include "../efi/main.c"
int main(void){
 U first;
 U map[12]={7,0x102000,0,2,0,0,7,0x100000,0,2,0,0};
 #define CHECK() available((const B*)map,sizeof(map),48,0x100000,BLADE_SURVEY_END,&first)
 assert(CHECK()==1);
 map[0]=6;assert(CHECK()==0&&first==0x102000);map[0]=7;
 map[4]=1ULL<<63;assert(CHECK()==0&&first==0x102000);map[4]=0;
 map[9]=1;assert(CHECK()==0&&first==0x101000);
 map[9]=3;assert(CHECK()==-1);
 map[9]=~(U)0;assert(CHECK()==-1);
 map[9]=2;map[1]++;assert(CHECK()==-1);
}
