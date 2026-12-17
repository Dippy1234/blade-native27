#include <assert.h>
#include <string.h>
#include "../efi/main.c"
#include "../efi/acpi.h"
#include "../efi/acpi_snapshot.h"
static _Alignas(4096) B page[4096];
static void checksum(B *b,D n,D pos){
 B sum=0;
 for(D i=0;i<n;i++)sum+=b[i];
 b[pos]-=sum;
}
static void ptr(B *b,U p){memcpy(b,&p,8);}
int main(void){
 System st={.header={0x5453595320494249ULL,120ULL<<32,0x5148142c}};
 assert(sizeof(st)==120&&system_crc(&st));
 st.count=1;assert(!system_crc(&st));
 B *r=page,*x=page+64,*a=page+256;
 U desc[]={9,(U)page,0,1,0,0};
 AcpiMap map={(const B*)desc,sizeof(desc),48};
 memcpy(r,"RSD PTR ",8);r[15]=2;r[20]=36;ptr(r+24,(U)x);
 checksum(r,20,8);checksum(r,36,32);
 memcpy(x,"XSDT",4);x[4]=44;ptr(x+36,(U)a);checksum(x,44,9);
 memcpy(a,"APIC",4);a[4]=44+16*8;
 for(D i=0;i<16;i++){B *p=a+44+8*i;p[1]=8;p[3]=i;p[4]=1;}
 checksum(a,a[4],9);
 #define COUNT() blade_processors(&map,(U)r)
 assert(COUNT()==16);
 AcpiSnapshot table;
 memset(&table,0xff,sizeof(table));
 assert(make_acpi_snapshot(&table,0x01000c00,&map,(U)r));
 assert(system_crc(&table.header)&&table.header.count==1);
 assert((U)table.header.config==0x01000c00+sizeof(System));
 assert(!table.header.boot&&!table.header.out&&!table.header.runtime&&!table.header.vendor);
 assert((U)table.acpi.table==(U)r&&table.acpi.id.a==0x8868e871);
 assert(!make_acpi_snapshot(&table,0x01000c01,&map,(U)r));
 assert(!make_acpi_snapshot(&table,0x40000000,&map,(U)r));
 r[8]^=1;
 assert(!make_acpi_snapshot(&table,0x01000c00,&map,(U)r));
 r[8]^=1;
 a[48]=0;checksum(a,a[4],9);assert(COUNT()==15);
 a[48]=1;a[47]=1;checksum(a,a[4],9);assert(!COUNT());
 a[47]=0;a[45]=0;checksum(a,a[4],9);assert(!COUNT());
 a[45]=255;checksum(a,a[4],9);assert(!COUNT());
 a[45]=8;checksum(a,a[4],9);assert(COUNT()==16);
 for(D i=0;i<36;i++){r[i]^=1;assert(!COUNT());r[i]^=1;}
 for(D i=0;i<44;i++){x[i]^=1;assert(!COUNT());x[i]^=1;}
 for(D i=0;i<172;i++){a[i]^=1;assert(!COUNT());a[i]^=1;}
 desc[0]=11;assert(!COUNT());desc[0]=10;assert(COUNT()==16);
 assert(!acpi_range(&map,~0ULL-3,8));
 assert(!acpi_range(&map,(U)page+4090,36));
 ptr(x+36,~0ULL);checksum(x,44,9);assert(!COUNT());
}
