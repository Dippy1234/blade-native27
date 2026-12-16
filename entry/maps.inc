        if (kernelBootArgs->PhysicalMemorySize!=BLADE_INSTALLED ||
            base_free+BLADE_MAP_PAGES*4096ULL>256ULL*1024*1024)
            for (;;) __asm__ volatile("cli; hlt");
        uint64_t random_bits=early_random();
        if (!blade_seed_cleared()) for (;;) __asm__ volatile("cli; hlt");
        uint64_t lo,hi;
        unsigned direct=random_bits&255, mirror=(random_bits>>8)&255;
        physmap_init(direct,&lo,&hi);
        doublemap_init(mirror);
        kernel_segment_command_t *hib=getsegbynamefromheader(&_mh_execute_header,"__HIB");
        kernel_section_t *text=getsectbynamefromheader(&_mh_execute_header,"__HIB","__text");
        if (!hib || !text || hib->vmaddr!=0xffffff8000100000ULL ||
            lo!=KVADDR(509,direct,0,0) || hi-lo!=BLADE_MAPPED ||
            !blade_maps_ok(KPTphys,base_free,(uint64_t)physfree,direct,mirror,
                           hib->vmsize,text->addr-hib->vmaddr,text->size))
            for (;;) __asm__ volatile("cli; hlt");
