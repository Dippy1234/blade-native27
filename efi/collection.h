#include "rehearsal.h"
// Private page-aligned flat research image. SHA-256 input is always a
// multiple of 64 bytes, so padding occupies exactly one additional block.
static D rotate(D x,D n){return (x>>n)|(x<<(32-n));}
#include "sha_fast.h"
static int matches_build(const B *data,U size){
 if(size!=BLADE_SIZE||(size&4095))return 0;
 D v[8];
 for(D i=0;i<8;i++)v[i]=sha_initial[i];
 U pos=0;
 if(sha_has()){sha_fast(v,data,size/64);pos=size;}                   // the padding below is one block in the plain way
 for(;pos<=size;pos+=64){
   D w[64];
   for(D i=0;i<16;i++){
     if(pos==size)w[i]=i==0?0x80000000U:i==15?(D)(size*8):0;
     else{
       const B *p=data+pos+4*i;
       w[i]=((D)p[0]<<24)|((D)p[1]<<16)|((D)p[2]<<8)|p[3];
     }
   }
   for(D i=16;i<64;i++){
     D a=w[i-15],b=w[i-2];
     w[i]=w[i-16]+(rotate(a,7)^rotate(a,18)^(a>>3))+w[i-7]+(rotate(b,17)^rotate(b,19)^(b>>10));
   }
   D a=v[0],b=v[1],c=v[2],d=v[3],e=v[4],f=v[5],g=v[6],h=v[7];
   for(D i=0;i<64;i++){
     D t=h+(rotate(e,6)^rotate(e,11)^rotate(e,25))+((e&f)^(~e&g))+sha_round[i]+w[i];
     D u=(rotate(a,2)^rotate(a,13)^rotate(a,22))+((a&b)^(a&c)^(b&c));
     h=g;g=f;f=e;e=d+t;d=c;c=b;b=a;a=t+u;
   }
   v[0]+=a;v[1]+=b;v[2]+=c;v[3]+=d;v[4]+=e;v[5]+=f;v[6]+=g;v[7]+=h;
 }
 for(D i=0;i<8;i++)if(v[i]!=blade_digest[i])return 0;
 return 1;
}
// Only the loaded image's volume is used. Keep the snapshot in LoaderData
// and discard it before returning. Never parse a second copy from disk.
static const W *stage_collection(Services *s,File *f,U target){
 U (*pages)(D,D,U,U*)=s->slot[2];
 U (*free_pages)(U,U)=s->slot[3];
 const U count=(BLADE_SURVEY_END-0x100000)/4096;
 U address=target;
 U n=0;
 if(f->seek(f,~(U)0)||f->getpos(f,&n)||n!=BLADE_SIZE)return L"Collection size mismatch";
 U (*alloc)(D,U,void**)=s->slot[5];
 U (*release)(void*)=s->slot[6];
 void *buf=0;
 // AllocateAddress, EfiLoaderData. Never touch unclaimed physical memory.
 int fixed=pages(2,2,count,&address)==0;
 if(fixed){
   if(address!=target){
     if(free_pages(address,count))return L"Page release failed";
     return L"Unexpected allocation address";
   }
   buf=(void*)address;
 }else if(alloc(2,n,&buf)||!buf)return L"Collection allocation failed";
 const W *msg=L"Collection read failed";
 for(U p=0;p<n;){
   U chunk=n-p>1048576?1048576:n-p;
   if(!read_at(f,p,(B*)buf+p,chunk))goto done;
   p+=chunk;
 }
 if(!matches_build(buf,n))msg=L"Digest mismatch";
 else msg=fixed?rehearse(s,buf):L"SHA-256 matched, fixed range unavailable";
done:
#ifdef BLADE_COLLECTION_ENTRY
 if(fixed&&collection_pending==buf)return msg;
#endif
 if(fixed){
   if(free_pages(address,count))return L"Page release failed";
 }else if(release(buf))return L"Pool release failed";
 return msg;
}
