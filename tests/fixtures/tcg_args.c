#include <stdio.h>
#include "../../efi/types.h"
#include "../../entry/early_gates.h"
#include "../../entry/banner.h"
#include <pexpert/i386/boot.h>

enum { WIDTH=2560, HEIGHT=1440, BANNER_ROWS=40 };
static _Alignas(4096) B scratch[8192];
static boot_args args;
static unsigned expected[WIDTH*BANNER_ROWS];

int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *video=fopen(argv[1],"wb");
    if(!video)return 1;
    banner(expected,WIDTH);
    if(fwrite(expected,sizeof(expected),1,video)!=1 || fclose(video))return 1;

    args.Revision=kBootArgsRevision1;
    args.Version=kBootArgsVersion;
    args.efiMode=kBootArgsEfiMode64;
    args.kaddr=0x200000;
    args.ksize=SCRATCH+sizeof(scratch)+sizeof(args)-args.kaddr;
    args.Video.v_display=GRAPHICS_MODE;
    args.Video.v_baseAddr=FRAMEBUFFER;
    args.Video.v_width=WIDTH;
    args.Video.v_height=HEIGHT;
    args.Video.v_rowBytes=WIDTH*sizeof(unsigned);
    args.Video.v_depth=32;

    return !early_gates(scratch,SCRATCH,STUB+BLADE_STOP_OFFSET,8) ||
           fwrite(scratch,sizeof(scratch),1,stdout)!=1 ||
           fwrite(&args,sizeof(args),1,stdout)!=1 || fflush(stdout);
}
