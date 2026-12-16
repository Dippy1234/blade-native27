        // Standalone probe has no KC and does not enable serial I/O.
        extern void blade_checkpoint(const boot_args *, uint64_t);
        if (kernelBootArgs->deviceTreeP != kernelBootArgs->MemoryMap + 256*1024 ||
            !kernelBootArgs->deviceTreeLength || kernelBootArgs->deviceTreeLength > 4096)
            for (;;) __asm__ volatile("cli; hlt");
        kernelBootArgs = (boot_args *)ml_static_ptovirt(boot_args_start);
        PE_init_platform(FALSE, kernelBootArgs);
        if (!blade_tree_ok()) for (;;) __asm__ volatile("cli; hlt");
        blade_checkpoint((const boot_args *)boot_args_start, (uint64_t)physfree);
        for (;;) __asm__ volatile("cli; hlt");
