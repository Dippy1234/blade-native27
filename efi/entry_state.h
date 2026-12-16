// Report prerequisites for the isolated transition object, never change registers.
static const W compatible[]=L"paging flags compatible, transition untested";
static const W *entry_state(U cr0,U cr4,D ext){
 if((cr0&0x80000001ULL)!=0x80000001ULL||!(cr4&32))return L"paging state unexpected";
 if(cr4&(1ULL<<12))return L"5-level paging active";
 if(cr4&(1ULL<<17))return L"PCID active";
 if(cr4&(1ULL<<23))return L"CET active";
 if(!(ext&(1U<<20)))return L"NX unavailable";
 return compatible;
}
static const W *survey_cpu(void){
 W cs;
 __asm__ volatile("mov %%cs,%0":"=r"(cs));
 if(cs&3)return L"privileged state unavailable";
 U cr0,cr4;
 __asm__ volatile("mov %%cr0,%0":"=r"(cr0));
 __asm__ volatile("mov %%cr4,%0":"=r"(cr4));
 D a,b,c,d;
 __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x80000000U),"c"(0));
 if(a<0x80000001U)return L"extended CPUID unavailable";
 __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x80000001U),"c"(0));
 return entry_state(cr0,cr4,d);
}
