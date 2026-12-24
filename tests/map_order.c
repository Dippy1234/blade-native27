// entry/boot_exit.h with a pretend firmware that lists its memory in no order: macOS must get it rising, each area whole.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
#include "../efi/types.h"
#include "../efi/owned.h"
typedef struct { U MemoryMap; D MemoryMapSize, MemoryMapDescriptorSize, MemoryMapDescriptorVersion; } boot_args;
static int check_translation(B *m,U n,U s,U a,U b){return 1;}
#include "../entry/boot_exit.h"
enum { STRIDE=48, MAX=300 };
typedef struct { D type,pad; U start,virt,pages,attr,spare; } Area;
static Area fw[MAX],kept[MAX];static int areas,finished,stale;
static U get_map(U *n,B *b,U *key,U *stride,D *version){memcpy(b,fw,areas*STRIDE);*n=areas*STRIDE;*key=7;*stride=STRIDE;*version=1;return 0;}
static U finish(void *image,U key){finished++;assert(key==7);if(stale){stale=0;return INVALID_KEY;}return 0;}
// As XNU hands out pages: area after area as listed; its own check is that the page numbers rise.
static int rises(const Area *a,int n){U last=0;for(int i=0;i<n;i++){if(a[i].type!=7)continue;if(last&&a[i].start/4096<=last)return 0;last=a[i].start/4096+a[i].pages-1;}return 1;}
static int by_start(const void *a,const void *b){U x=((Area*)a)->start,y=((Area*)b)->start;return x<y?-1:x>y;}
int main(void){
    static _Alignas(4096) B room[sizeof(boot_args)+4096+BLADE_MAP_CAPACITY];
    static Services s;s.slot[4]=get_map;s.slot[26]=finish;
    int wrong_before=0;srand(1);
    for(int run=0;run<200;run++){
        areas=0;
        fw[areas++]=(Area){7,0,0x1000,0,0x9f,15,0};
        fw[areas++]=(Area){2,0,0x100000,0,0x10000,15,0};          // our own, from 1 MiB to 0x10100000
        U at=0x10100000;
        int n=3+rand()%(MAX-4);
        while(areas<n){U pages=1+rand()%500;fw[areas++]=(Area){rand()%3?7:4,0,at,0,pages,15,(U)areas};at+=(pages+rand()%3)*4096;}
        fw[areas++]=(Area){7,0,0x100000000ULL,0,0x380000,15,0};    // above 4 GiB
        if(run){for(int i=areas-1;i>0;i--){int j=rand()%(i+1);Area t=fw[i];fw[i]=fw[j];fw[j]=t;}}
        else{Area low=fw[2];memmove(fw+2,fw+3,(areas-3)*STRIDE);fw[areas-1]=low;fw[areas-1].type=7;}      // the crash of 23 December: one low area listed last
        wrong_before+=!rises(fw,areas);memcpy(kept,fw,sizeof(fw));qsort(kept,areas,STRIDE,by_start);
        stale=run&1;finished=0;memset(room,0,sizeof(room));
        assert(leave_firmware(&s,0,(boot_args*)room,0x100000,0x10000000,0x200000,0x8000000,1)==EXITED&&finished==1+(run&1));
        boot_args *a=(boot_args*)room;Area *got=(Area*)(room+sizeof(boot_args)+4096);
        assert(a->MemoryMapSize==areas*STRIDE&&a->MemoryMapDescriptorSize==STRIDE&&rises(got,areas)&&!memcmp(got,kept,areas*STRIDE));
        if(!run)assert(wrong_before==1);
    }
    assert(wrong_before>150);puts("ok");
}
