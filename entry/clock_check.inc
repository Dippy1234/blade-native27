        // Only the Blade ART profile is admitted by this diagnostic.
        uint64_t first=mach_absolute_time(),last=first;
        for(unsigned i=0;i<4096 && last==first;i++){
            __asm__ volatile("pause");
            last=mach_absolute_time();
        }
        uintptr_t sp;
        __asm__ volatile("mov %%rsp,%0":"=r"(sp));
        if (last>first && tscFreq==2304000000ULL && busFreq==tscFreq &&
            tscFCvtt2n==((1000000000ULL<<32)/tscFreq) &&
            tsc_at_boot && tsc_at_boot<rdtsc64() && !early_boot &&
            sp<cpu_datap(0)->cpu_int_stack_top &&
            cpu_datap(0)->cpu_int_stack_top-sp<16384 && blade_clock_fb)
            blade_clock_banner(blade_clock_fb,kernelBootArgs->Video.v_rowBytes/4);
        for (;;) __asm__ volatile("cli; hlt");
