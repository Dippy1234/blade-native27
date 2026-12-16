// Host harness. The EFI parser only reads ranges from a regular research file.
#include <stdio.h>
#include <sys/stat.h>
#include <assert.h>
#define BLADE_PREFLIGHT
#include "../efi/main.c"
static FILE *src;
static U seek_file(File *f,U off){(void)f;return fseek(src,(long)off,SEEK_SET)!=0;}
static U read_file(File *f,U *size,void *p){
 (void)f;*size=fread(p,1,*size,src);return ferror(src)!=0;
}
int main(void){
 struct stat st;
 src=fopen("build/iig-research/kernel.layout-probe","rb");
 assert(src&&fstat(fileno(src),&st)==0&&S_ISREG(st.st_mode));
 File input={.seek=seek_file,.read=read_file};
 Layout result;
 assert(kernel_layout(&input,st.st_size,0,&result));
 printf("%llx %llu %llu %u\n",result.entry,result.entry_file,result.zero_bytes,result.ranges);
 assert(!kernel_layout(&input,st.st_size-4096,0,&result));
 return fclose(src);
}
