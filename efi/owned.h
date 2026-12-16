static int loader_pages_owned(const B *map,U n,U stride,D version,U cap,U limit){
 if(limit<=0x100000||(limit&4095)||version!=1||stride<40||stride>4096||(stride&7)||!n||n>cap||n%stride)return 0;
 // Consume unsorted descriptors covering the fixed reservation exactly once.
 U covered=0;
 for(U p=0;p<n;p+=stride){
   const B *d=map+p;
   U a=*(const U*)(d+8),pages=*(const U*)(d+24);
   if((a&4095)||!pages||pages>((~(U)0-a)>>12))return 0;
   U b=a+(pages<<12);
   if(a>=limit||b<=0x100000)continue;
   if(*(const D*)d!=2||(*(const U*)(d+32)>>63))return 0;
   for(U j=0;j<p;j+=stride){
     const B *prev=map+j;
     U start=*(const U*)(prev+8),end=start+(*(const U*)(prev+24)<<12);
     if(start<b&&a<end)return 0;
   }
   covered+=(b>limit?limit:b)-(a<0x100000?0x100000:a);
 }
 return covered==limit-0x100000;
}
