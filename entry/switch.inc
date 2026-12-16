        // The temporary boot IDT stays active. Rebase the future IDT only.
        idt64_remap();
        for (unsigned i=0;i<IDTSZ;i++) {
            uint64_t off=master_idt64[i].offset64-dblmap_base;
            if (off<text->addr-hib->vmaddr || off>=text->addr-hib->vmaddr+text->size)
                for (;;) __asm__ volatile("cli; hlt");
        }
        physmap_base=lo;
        physmap_max=hi;
        blade_checkpoint(kernelBootArgs,base_free);
