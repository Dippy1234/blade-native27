// Read-only Intel kernel layout probe. Embedded offsets refer to the whole fileset.
static U pair64(const D *p){return (U)p[0]|((U)p[1]<<32);}
static int label16(const D *p,const char *s){
 const B *b=(const B*)p;
 for(D i=0;i<16;i++){
   if(*s){if(b[i]!=(B)*s++)return 0;}
   else if(b[i])return 0;
 }
 return !*s;
}
typedef struct {U first,last;} Span;
typedef struct {U entry,entry_file,zero_bytes,header_va;D ranges;} Layout;
static int kernel_layout(File *f,U size,U off,Layout *result){
 D h[8];
 if(off>size||size-off<32||!read_at(f,off,h,32)||h[0]!=0xfeedfacf||
    h[1]!=0x01000007||h[3]!=2||!h[4]||h[4]>4096||h[5]>(16U<<20)||
    h[5]>size-off-32)return 0;
 // kernel_mach_header_is_in_fileset() selects the fileset rebase path.
 if(off&&!(h[6]&0x80000000U))return 0;
 U header_va=0;
 U pos=off+32,end=pos+h[5],rip=0,start=0,limit=0,file=0,zero=0;
 Span spans[64];
 D used=0,hib=0;
 for(D i=0;i<h[4];i++){
   D cmd[18];
   if(end-pos<8||!read_at(f,pos,cmd,8))return 0;
   D len=cmd[1];
   if(len<8||(len&7)||len>end-pos)return 0;
   if(!i&&cmd[0]!=25)return 0;
   if(cmd[0]==5){ // LC_UNIXTHREAD, x86_THREAD_STATE64
     D pc[2];
     if(rip||len!=184||!read_at(f,pos,cmd,16)||cmd[2]!=4||cmd[3]!=42||
        !read_at(f,pos+144,pc,8)||!(rip=pair64(pc)))return 0;
   }else if(cmd[0]==25){
     if(len<72||!read_at(f,pos,cmd,72)||72ULL+80ULL*cmd[16]!=len)return 0;
     U va=pair64(cmd+6),vs=pair64(cmd+8),p=pair64(cmd+10),n=pair64(cmd+12);
     if(p>size||n>size-p||vs>~(U)0-va)return 0;
     if(!i){
       if(!label16(cmd+2,"__TEXT")||p!=off||!va||n<end-off)return 0;
       header_va=va;
     }
     if(!vs&&label16(cmd+2,"__CTF")){pos+=len;continue;}
     if(n>vs||vs>~(U)0-zero)return 0;
     if(vs){
       if(used>=64)return 0;
       for(D j=0;j<used;j++)if(va<spans[j].last&&spans[j].first<va+vs)return 0;
       spans[used].first=va;spans[used++].last=va+vs;
       zero+=vs-n;
     }
     if(label16(cmd+2,"__HIB")){
       if(hib++||!n||cmd[16]>256)return 0;
       for(D j=0;j<cmd[16];j++){
         D sec[20];
         if(!read_at(f,pos+72+80ULL*j,sec,80))return 0;
         if(!label16(sec,"__text"))continue;
         U addr=pair64(sec+8),bytes=pair64(sec+10);
         if(limit||!label16(sec+4,"__HIB")||!bytes||addr<va||addr-va>=n||
            bytes>n-(addr-va)||sec[12]!=p+(addr-va)||sec[12]<end||(sec[16]&255))return 0;
         start=addr;limit=addr+bytes;file=sec[12];
       }
     }
   }
   pos+=len;
 }
 if(pos!=end||!rip||rip<start||rip>=limit)return 0;
 result->header_va=header_va;result->entry=rip;result->entry_file=file+(rip-start);
 result->zero_bytes=zero;result->ranges=used;
 return 1;
}
