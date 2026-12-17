// Read-only Blade ACPI 2+ survey. Use byte loads for packed firmware fields.
static U acpi_le(const B *b,D n){
 U v=0;
 while(n)v=(v<<8)|b[--n];
 return v;
}
static D system_crc_value(const System *st){
 const B *b=(const B*)st;
 D crc=~0U;
 for(D i=0;i<sizeof(*st);i++){
   if(i<16||i>=20)crc^=b[i];
   for(D j=0;j<8;j++)crc=(crc>>1)^(0xedb88320U&-(crc&1));
 }
 return ~crc;
}
static int system_crc(const System *st){
 const B *b=(const B*)st;
 return st->header[0]==0x5453595320494249ULL&&acpi_le(b+12,4)==sizeof(*st)&&
        system_crc_value(st)==acpi_le(b+16,4);
}
typedef struct {const B *data;U bytes,stride;} AcpiMap;
static const B *acpi_range(const AcpiMap *map,U address,U size){
 if(address<4096||address>=(1ULL<<47)||!size||size>(1ULL<<47)-address)return 0;
 if(!map->bytes||map->stride<40||map->stride>4096||map->bytes%map->stride)return 0;
 for(U i=0;i<map->bytes;i+=map->stride){
   const B *d=map->data+i;
   U type=acpi_le(d,4),base=acpi_le(d+8,8),pages=acpi_le(d+24,8);
   if(type!=9&&type!=10)continue; // ACPI reclaim or ACPI NVS
   if((base&4095)||pages>((~(U)0-base)>>12)||address<base)continue;
   if(address+size<=base+(pages<<12))return (const B*)address;
 }
 return 0;
}
static int acpi_sum(const B *data,U n){
 B sum=0;
 for(U i=0;i<n;i++)sum+=data[i];
 return !sum;
}
static const B *acpi_sdt(const AcpiMap *m,U address,D sig,D *length){
 const B *p=acpi_range(m,address,36);
 if(!p||acpi_le(p,4)!=sig)return 0;
 D n=acpi_le(p+4,4);
 if(n<36||n>1048576||!acpi_range(m,address,n)||!acpi_sum(p,n))return 0;
 *length=n;
 return p;
}
static D blade_processors(const AcpiMap *m,U address){
 const B *r=acpi_range(m,address,36);
 if(!r||acpi_le(r,8)!=0x2052545020445352ULL||r[15]<2||acpi_le(r+20,4)!=36||
    !acpi_sum(r,20)||!acpi_sum(r,36))return 0;
 D n=0,size=0;
 const B *x=acpi_sdt(m,acpi_le(r+24,8),0x54445358,&n); // XSDT
 if(!x||(n-36)%8||n>36+512*8)return 0;
 const B *table=0;
 for(D p=36;p<n;p+=8){
   U addr=acpi_le(x+p,8);
   const B *sig=acpi_range(m,addr,4);
   if(!sig||acpi_le(sig,4)!=0x43495041)continue; // APIC
   if(table||!(table=acpi_sdt(m,addr,0x43495041,&size)))return 0;
 }
 if(!table||size<44)return 0;
 D count=0,seen[8]={0};
 for(D p=44;p<size;){
   if(size-p<2)return 0;
   D len=table[p+1];
   if(len<2||len>size-p)return 0;
   if(table[p]==0){ // pinned acpi_count_enabled_logical_processors counts LAPIC only
     if(len!=8)return 0;
     if(table[p+4]&1){
       D id=table[p+3],mask=1U<<(id&31);
       if(seen[id>>5]&mask)return 0;
       seen[id>>5]|=mask;
       count++;
     }
   }
   p+=len;
 }
 return count;
}
