// Scratch page 0 contains IDT, IDTR (+512), GDTR (+528) and GDT (+1024).
// Page 1 is a separate stack until XNU selects its own low_eintstack.
#define BLADE_STUB_BYTES 168
#define BLADE_STOP_OFFSET 160
static int early_gates(B *base,D physical,D handler,W cs){
    // Keep the current 64-bit code selector valid on both sides of LGDT.
    if(!cs || (cs&7) || cs>=2048 || cs==16 || cs==0x50)return 0;
    // Legacy vector v occupies slot v. IA-32e v uses slots 2v and 2v+1.
    // These selections do not overlap. The upper half must stay zero.
    static const B vectors[]={2,8,13,14,18};
    U *slots=(U*)base;
    U gate=(handler&65535U)|((U)(handler>>16)<<48)|(0x8eULL<<40);
    for(U i=0;i<64;i++)slots[i]=0;
    for(U i=0;i<sizeof(vectors);i++){
        D v=vectors[i];
        slots[v]=gate|(0x50ULL<<16);
        slots[2*v]=gate|((U)cs<<16);
    }
    U *gdt=(U*)(base+1024);
    gdt[1]=0x00af9b000000ffffULL;
    gdt[cs/8]=gdt[1];
    gdt[2]=0x00cf93000000ffffULL;
    gdt[10]=0x00cf9b000000ffffULL;
    base[512]=255;
    base[513]=1;
    base[528]=255;
    base[529]=7;
    for(U i=0;i<8;i++){
        base[514+i]=(B)((U)physical>>(8*i));
        base[530+i]=(B)(((U)physical+1024)>>(8*i));
    }
    return 1;
}
