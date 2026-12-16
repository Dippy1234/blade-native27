// Inspect the current map without claiming pages. Firmware maps need not be sorted.
static int available(const B *map,U bytes,U stride,U lo,U hi,U *first){
 static B seen[8192]; // one bit per page below 256 MiB
 if(stride<40||(stride&7)||bytes%stride||!bytes||lo>=hi||hi>(256ULL<<20)||
    ((lo|hi)&4095))return -1;
 for(U j=lo>>15;j<((hi+32767)>>15);j++)seen[j]=0;
 *first=hi;
 for(U i=0;i<bytes;i+=stride){
   const B *d=map+i;
   U base=*(const U*)(d+8),pages=*(const U*)(d+24);
   if((base&4095)||!pages||pages>((~(U)0-base)>>12))return -1;
   U end=base+(pages<<12);
   if(base<lo)base=lo;
   if(end>hi)end=hi;
   if(base>=end)continue;
   int usable=*(const D*)d==7&&!(*(const U*)(d+32)>>63);
   if(!usable&&base<*first)*first=base;
   for(U j=base>>12;j<(end>>12);j++){
     B mask=(B)(1U<<(j&7));
     if(seen[j>>3]&mask)return -1;
     seen[j>>3]|=mask;
   }
 }
 for(U j=lo>>12;j<(*first>>12);j++){
   if(!(seen[j>>3]&(1U<<(j&7)))){*first=j<<12;break;}
 }
 return *first==hi;
}
