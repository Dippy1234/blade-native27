        uint64_t base_free=(uint64_t)physfree;
        _Static_assert(NKPT==500 && NPGPTD==4 && KERNEL_PML4_INDEX==511 &&
                       PAGE_SIZE==4096,"unexpected initial table layout");
        if (base_free!=kernelBootArgs->deviceTreeP+4096ULL ||
            base_free+BLADE_PT_BYTES>256ULL*1024*1024)
            for (;;) __asm__ volatile("cli; hlt");
        Idle_PTs_init();
        if ((uintptr_t)ID_MAP_VTOP(KPTphys)!=base_free ||
            IdlePML4!=KPTphys+505*512 ||
            !blade_tables_ok(KPTphys,base_free,(uint64_t)physfree))
            for (;;) __asm__ volatile("cli; hlt");
        blade_checkpoint((const boot_args *)boot_args_start, base_free);
