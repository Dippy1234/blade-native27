// The loader on the laptop's own drive: the Apple logo and no text, as on a Mac. "-v" in the load options, which the start-up menu's
// "Diagnose Mode" gives (efi/picker.c), shows every line as before, here and in the kernel. OpenCore hands the same word to Apple's loader.
// logo_art.h is Apple's own start-up logo, taken from this Mac when the loader is built (tools/logo_art.py); it stays in build/: not ours to publish.
#include "logo_art.h"
static int diagnose=1;
static void puts16(const W *s){ if(diagnose)con->print(con,s); }
typedef struct { D revision; void *parent,*system,*device,*path,*reserved; D size; W *options; } Options;
_Static_assert(__builtin_offsetof(Options,options)==56,"LoadedImage.LoadOptions");
static int wants_text(Services *s,void *image){
 U (*handle)(void*,Guid*,void**)=s->slot[16];
 Guid loaded={0x5b1b31a1,0x9562,0x11d2,{0x8e,0x3f,0,0xa0,0xc9,0x69,0x72,0x3b}};
 Options *o=0;
 if(handle(image,&loaded,(void**)&o)||!o||!o->options||o->size>4096)return 0;
 for(U i=0;i+1<o->size/2;i++)if(o->options[i]=='-'&&o->options[i+1]=='v')return 1;
 return 0;
}
static void logo(Gop *g){
 typedef U (*Blt)(Gop*,const void*,D,U,U,U,U,U,U,U);
 if(!g||!g->blt||!g->mode||!g->mode->info)return;
 static const D black=0;
 Blt blt=(Blt)g->blt;
 U w=g->mode->info->width,h=g->mode->info->height;
 if(blt(g,&black,0,0,0,0,0,w,h,0)||w<LOGO_W||h<LOGO_H)return;
 blt(g,logo_px,2,0,0,(w-LOGO_W)/2,(h-LOGO_H)/2,LOGO_W,LOGO_H,0);
}
// Diagnose Mode starts the kernel with all of XNU's own checks, as before 26 December: the option that switches them off for speed (tools/trial_stage.py) is taken out of its options.
static void with_checks(volatile char *line){
 static const char word[]=" validation_disables=";
 for(unsigned i=0;line[i];i++){
  unsigned k=0;
  while(word[k]&&line[i+k]==word[k])k++;
  if(word[k])continue;
  for(i++;line[i]&&line[i]!=' ';i++)line[i]=' ';
  return;
 }
}
