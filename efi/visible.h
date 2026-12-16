// UEFI console protocols. Use firmware Blt even on systems without a linear framebuffer.
typedef struct { W scan,unicode; } SurveyKey;
typedef struct { void *reset; U (*read)(void *,SurveyKey *); void *ready; } SurveyInput;
typedef struct { B blue,green,red,reserved; } Pixel;
typedef U (*SurveyBlt)(Gop *,Pixel *,D,U,U,U,U,U,U,U);
static void banner(Gop *g){
 if(!g||!g->blt||!g->mode||!g->mode->info)return;
 Info *info=g->mode->info;
 U w=info->width,h=info->height,unit=w/64;
 if(unit>h/40)unit=h/40;
 if(!unit)return;
 U x=(w-47*unit)/2,y=h*2/3;
 Pixel dark={36,20,8,0},cyan={255,233,48,0},green={112,236,51,0};
 SurveyBlt fill=g->blt;
 if(fill(g,&dark,0,0,0,x-2*unit,y-2*unit,51*unit,11*unit,0))return;
 static const B rows[8][7]={ // BLADE 27
  {30,17,17,30,17,17,30},{16,16,16,16,16,16,31},
  {14,17,17,31,17,17,17},{30,17,17,17,17,17,30},
  {31,16,16,30,16,16,31},{0},
  {14,17,1,2,4,8,31},{31,1,2,4,8,8,8}
 };
 for(U i=0;i<8;i++)for(U r=0;r<7;r++){
  B bits=rows[i][r];
  for(U c=0;c<5;){
   if(!(bits&(16>>c))){c++;continue;}
   U start=c++;
   while(c<5&&(bits&(16>>c)))c++;
   if(fill(g,i<5?&cyan:&green,0,0,0,x+(6*i+start)*unit,y+r*unit,
           (c-start)*unit,unit,0))return;
  }
 }
}
static void visible_wait(System *st,Gop *g){
 U (*stall)(U)=st->boot->slot[28];
 SurveyInput *input=st->in;
#ifdef BLADE_PREFLIGHT
 puts16(L"\r\nBLADE 27 - Preflight complete. XNU not started. Esc to return.\r\n");
#else
 puts16(L"\r\nBLADE 27 - EFI diagnostic loaded. Esc to return.\r\n");
#endif
 if(!stall)return;
 banner(g);
 for(D tick=0;tick<300;tick++){
  if(tick%10==0){
   puts16(L"\rReturning in ");number(30-tick/10,10);puts16(L" seconds  ");
  }
  if(stall(100000))break;
  SurveyKey key={0};
  if(tick>=19&&input&&input->read&&!input->read(input,&key)
     &&(key.scan==0x17||key.unicode==27))break;
 }
}
