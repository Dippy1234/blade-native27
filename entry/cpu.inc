// Included in the private diagnostic copy of i386_init.c only.
extern void hi64_sysenter(void);
extern void hi64_syscall(void);
__attribute__((noinline)) int blade_cpu_ready(void)
{
#if CONFIG_CPU_COUNTERS
    cpc_early_init();
#endif
    first_avail=(vm_offset_t)ID_MAP_VTOP(physfree);
    cpu_data_t *cdp=cpu_data_alloc(TRUE);
    if(!cdp || cdp!=cpu_datap(0) || cdp->cpu_this!=cdp ||
       cdp->cpu_number!=0 || !cdp->cpu_processor || !cdp->cpu_int_stack_top)return 0;
    cpu_desc_init(cdp);
    cpu_desc_index_t *idx=&cdp->cpu_desc_index;
    if((uintptr_t)idx->cdi_gdtu.ptr!=DBLMAP((uintptr_t)idx->cdi_gdtb.ptr) ||
       (uintptr_t)idx->cdi_idtu.ptr!=DBLMAP((uintptr_t)idx->cdi_idtb.ptr) ||
       (uintptr_t)idx->cdi_ktssu!=DBLMAP((uintptr_t)idx->cdi_ktssb) ||
       idx->cdi_sstku!=DBLMAP(idx->cdi_sstkb))return 0;
    cpu_desc_load(cdp);
    x86_64_desc_register_t gdtr,idtr;
    uint16_t ldt,tr;
    __asm__ volatile("sgdt %0; sidt %1; sldt %2; str %3"
        : "=m"(gdtr),"=m"(idtr),"=r"(ldt),"=r"(tr) :: "memory");
    if(gdtr.ptr!=idx->cdi_gdtu.ptr || gdtr.size!=sizeof(struct real_descriptor)*GDTSZ-1 ||
       idtr.ptr!=idx->cdi_idtu.ptr || idtr.size!=4096 || ldt!=KERNEL_LDT || tr!=KERNEL_TSS ||
       rdmsr64(MSR_IA32_GS_BASE)!=(uintptr_t)cdp ||
       rdmsr64(MSR_IA32_KERNEL_GS_BASE)!=(uintptr_t)cdp || current_cpu_datap()!=cdp)return 0;
    cpu_syscall_init(cdp);
    return rdmsr64(MSR_IA32_SYSENTER_CS)==SYSENTER_CS &&
        rdmsr64(MSR_IA32_SYSENTER_EIP)==DBLMAP((uintptr_t)hi64_sysenter) &&
        rdmsr64(MSR_IA32_SYSENTER_ESP)==idx->cdi_sstku &&
        (rdmsr64(MSR_IA32_EFER)&MSR_IA32_EFER_SCE) &&
        rdmsr64(MSR_IA32_LSTAR)==DBLMAP((uintptr_t)hi64_syscall) &&
        rdmsr64(MSR_IA32_STAR)==(((uint64_t)USER_CS<<48)|((uint64_t)KERNEL64_CS<<32)) &&
        rdmsr64(MSR_IA32_FMASK)==(EFL_DF|EFL_IF|EFL_TF|EFL_NT);
}
