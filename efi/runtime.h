// Offline projection on the loader's private descriptor copy only.
// XNU's efi_efiboot_virtual_to_physical keeps just the low 30 bits for
// converted configuration pointers. Do not silently truncate those addresses.
#define XNU_BASE 0xffffff8000000000ULL
typedef enum {RT_OK,RT_LAYOUT,RT_ALIAS,RT_COVERAGE} RuntimeStatus;
static RuntimeStatus project_runtime(B *data,U bytes,U stride,U system,U services,U config,U count){
 if(stride<40||stride>4096||(stride&7)||!bytes||bytes>BLADE_MAP_CAP||bytes%stride||
    !system||!services||!config||!count||count>4096)return RT_LAYOUT;
 U ptr[]={system,services,config},len[]={sizeof(System),136,count*sizeof(Config)};
 D covered=0,code=0;
 for(D k=0;k<3;k++)if(ptr[k]>~(U)0-len[k])return RT_LAYOUT;
 for(U p=0;p<bytes;p+=stride){
   B *d=data+p;
   U start=acpi_le(d+8,8),pages=acpi_le(d+24,8);
   if((start&4095)||!pages||pages>((~(U)0-start)>>12))return RT_LAYOUT;
   U end=start+(pages<<12);
   if(!(acpi_le(d+32,8)>>63))continue;
   U type=acpi_le(d,4);
   if(!start||acpi_le(d+16,8)||end>(1ULL<<39)-4096||pages>0xffffffffULL||
      (start<BLADE_SURVEY_END&&end>0x100000))return RT_LAYOUT;
   if(type==5)code=1;
   for(U j=0;j<bytes;j+=stride){
     if(j==p)continue;
     const B *other=data+j;
     U a=acpi_le(other+8,8),n=acpi_le(other+24,8);
     if(n>((~(U)0-a)>>12)||(a<end&&start<a+(n<<12)))return RT_LAYOUT;
   }
   for(D k=0;k<3;k++){
     if(ptr[k]<start||ptr[k]+len[k]>end)continue;
     if(type!=6)return RT_COVERAGE;
     if(k==2&&ptr[k]+len[k]>(1ULL<<30))return RT_ALIAS;
     covered|=1U<<k;
   }
 }
 if(covered!=7||!code)return RT_COVERAGE;
 // Preserve ordering, extended descriptor fields and every non-runtime entry.
 for(U p=0;p<bytes;p+=stride){
   B *d=data+p;
   if(!(acpi_le(d+32,8)>>63))continue;
   U va=XNU_BASE|acpi_le(d+8,8);
   for(D j=0;j<8;j++)d[16+j]=(B)(va>>(8*j));
 }
 return RT_OK;
}
