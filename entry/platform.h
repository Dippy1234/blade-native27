// One additional page after the fixed map buffer, kept separate from the EFI stack.
typedef struct Rng {void *info; U (*get)(struct Rng*,Guid*,U,B*);} Rng;

static void wipe_seed_page(volatile B *p){
    for(D i=0;i<4096;i++)p[i]=0;
}

static int prepare_platform(Services *s,boot_args *args,U hz){
    Guid id={0x3152bca5,0xeade,0x433d,{0x86,0x2e,0xc0,0x1c,0xdc,0x29,0x1f,0x44}};
    U (*locate)(Guid*,void*,void**)=s->slot[37];
    Rng *rng=0;
    B seed[64]={0};
    Tree tree={(B*)(args+1)+256*1024,0,4096,0,0};
    if(hz!=38400000 || !locate || locate(&id,0,(void**)&rng) || !rng || !rng->get)return 0;
    int ok=!rng->get(rng,0,sizeof(seed),seed) && diagnostic_tree(&tree,seed,hz);
    for(D i=0;i<sizeof(seed);i++)((volatile B*)seed)[i]=0;
    if(!ok){
        wipe_seed_page(tree.data);
        return 0;
    }
    args->deviceTreeP=args->kaddr+args->ksize-4096;
    args->deviceTreeLength=tree.n;
    return 1;
}
