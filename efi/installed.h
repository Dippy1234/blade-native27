// EFI_SMBIOS_PROTOCOL.GetNext, filtered to Type 17 memory devices.
typedef struct Smbios {
 void *add,*update,*remove;
 U (*next)(struct Smbios*,W*,B*,B**,void**);
} Smbios;
static U installed(Services *s){
 Guid id={0x03583ff6,0xcb36,0x4940,{0x94,0x7e,0xb9,0xb3,0x9f,0x4a,0xfa,0xf7}};
 U (*locate)(Guid*,void*,void**)=s->slot[37];
 Smbios *bios=0;
 if(locate(&id,0,(void**)&bios)||!bios||!bios->next)return 0;
 W handle=0xfffe,seen[128];
 U total=0;
 for(D j=0;j<128;j++){
   B type=17,*r=0;
   U status=bios->next(bios,&handle,&type,&r,0);
   if(status){
     // PI 1.8 specifies INVALID_PARAMETER. EDK II uses NOT_FOUND.
     if(handle==0xfffe&&(status==0x8000000000000002ULL||status==0x800000000000000eULL))return total;
     return 0;
   }
   if(!r||r[0]!=17||r[1]<14||handle>=0xfffe||handle!=(r[2]|r[3]<<8))return 0;
   for(D k=0;k<j;k++)if(seen[k]==handle)return 0;
   seen[j]=handle;
   U size=r[12]|r[13]<<8;
   if(!size)continue;
   if(size==0xffff||size==0x8000)return 0;
   if(size==0x7fff){
     if(r[1]<32||(r[31]&128))return 0;
     size=r[28]|r[29]<<8|r[30]<<16|r[31]<<24;
     if(size<0x7fff)return 0;
     size<<=20;
   }else size=(size&0x7fff)<<((size&0x8000)?10:20);
   total+=size;
   if(total>(2048ULL<<30))return 0;
 }
 return 0;
}
// The computer's own UUID (SMBIOS Type 1, offset 8). Blank identifiers are refused, never replaced.
static inline int system_id(Services *s,B out[16]){
 Guid id={0x03583ff6,0xcb36,0x4940,{0x94,0x7e,0xb9,0xb3,0x9f,0x4a,0xfa,0xf7}};
 U (*locate)(Guid*,void*,void**)=s->slot[37];
 Smbios *bios=0;
 if(locate(&id,0,(void**)&bios)||!bios||!bios->next)return 0;
 W handle=0xfffe;
 B type=1,*r=0,any=0,all=255;
 if(bios->next(bios,&handle,&type,&r,0)||!r||r[0]!=1||r[1]<24)return 0;
 for(D i=0;i<16;i++){out[i]=r[8+i];any|=out[i];all&=out[i];}
 return any&&all!=255;
}
