// The entry build must pass a debug flag that XNU honours, so a panic stays on screen.
#include <assert.h>
#include <string.h>
#include "../efi/handoff.c"
int main(void){
 static uint8_t storage[1024];
 Tree t={storage,600,sizeof(storage)};
 Rehearsal r={.args=0x80000,.map=0x81000,.tree=0x82000,.system=0x90000,.kernel=0x200000,.end=0x1000000,
   .fb=0x4000000000ULL,.fb_size=4ULL*2560*1440,.map_size=144,.stride=48,.version=1,
   .width=2560,.height=1440,.pixels=2560,.format=1};
 static boot_args args;
 assert(make_args(&args,&r,&t));
#ifdef BLADE_STOP_ON_PANIC
 assert(!strcmp(args.CommandLine,"-v debug=0x20000 dart=0 usb-no-rtd3=1"));
 assert(args.flags==kBootArgsFlagCSRActiveConfig&&args.csrActiveConfig==10);
#else
 assert(!strcmp(args.CommandLine,"-v")&&!args.flags&&!args.csrActiveConfig);
#endif
}
