#pragma once
typedef struct {uint8_t *data; uint32_t n,limit;} Tree;
static int append(Tree *t,const void *p,uint32_t n){
 if(t->n>t->limit||n>t->limit-t->n)return 0;
 for(uint32_t i=0;i<n;i++)t->data[t->n++]=((const uint8_t*)p)[i];
 return 1;
}
static int prop(Tree *t,const char *key,const void *p,uint32_t n){
 uint32_t pad=0,i=0;
 while(i<32&&key[i])i++;
 if(!i||i==32||!append(t,key,i))return 0;
 for(;i<32;i++)if(!append(t,&pad,1))return 0;
 return append(t,&n,4)&&append(t,p,n)&&append(t,&pad,(-n)&3);
}
static int node(Tree *t,const char *name,uint32_t props,uint32_t children){
 uint32_t n=0;
 while(name[n])n++;
 return append(t,&props,4)&&append(t,&children,4)&&prop(t,"name",name,n+1);
}
static int clock_tree(Tree *t,uint64_t hz){
 return hz==38400000&&node(t,"efi",1,1)&&node(t,"platform",2,0)&&prop(t,"ARTFrequency",&hz,sizeof(hz));
}
static inline int diagnostic_tree(Tree *t,const uint8_t *seed,uint64_t hz){
 if(!seed||t->n)return 0;
 uint8_t any=0;
 for(unsigned i=0;i<64;i++)any|=seed[i];
 return any&&node(t,"/",2,2)&&prop(t,"compatible","ACPI",5)&&node(t,"chosen",2,1)&&
        prop(t,"random-seed",seed,64)&&node(t,"memory-map",1,0)&&clock_tree(t,hz);
}
