// Photos with HDR data open as normal ones, on a screen without HDR. Preview (ARM only) asks ImageIO for HDR whenever the photo has it, without looking at
// the screen: 8 to 10 s for 50 megapixels, 1 s without (STATUS.md, 2026-12-23). In the program's own table of addresses "decode to HDR" is pointed at
// "decode to SDR", in this process's memory only. `defaults write -g BladePhotoHDR -bool YES` leaves it as it was.
#pragma once
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <dlfcn.h>
#include <mach-o/loader.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <stdlib.h>
#include <string.h>

// Every pointer in the data segments of that image that holds `from` becomes `to`. Returns how many.
static int bladeRepoint(const struct mach_header_64 *h, uint64_t size, uint64_t from, uint64_t to) {
    int changed = 0; uint64_t text = 0, load = (uint64_t)h; const char *end = (const char *)(h + 1) + h->sizeofcmds;
    if (sizeof(*h) + h->sizeofcmds > size) return 0;
    for (int pass = 0; pass < 2; pass++) {
        const char *at = (const char *)(h + 1);
        for (uint32_t i = 0; i < h->ncmds && at + sizeof(struct load_command) <= end; i++) {
            const struct load_command *c = (const struct load_command *)at;
            if (c->cmdsize < sizeof(*c) || at + c->cmdsize > end) return changed;
            if (c->cmd == LC_SEGMENT_64 && c->cmdsize >= sizeof(struct segment_command_64)) {
                const struct segment_command_64 *s = (const struct segment_command_64 *)c; const struct section_64 *x = (const struct section_64 *)(s + 1);
                if (!pass && !strcmp(s->segname, SEG_TEXT)) text = s->vmaddr;
                for (uint32_t k = 0; pass && k < s->nsects && (const char *)(x + k + 1) <= at + c->cmdsize; k++) {
                    if ((x[k].flags & SECTION_TYPE) != S_NON_LAZY_SYMBOL_POINTERS && strcmp(x[k].sectname, "__got") && strcmp(x[k].sectname, "__auth_got")) continue;
                    const uint64_t begin = x[k].addr - text + load;
                    for (uint64_t p = begin; p + 8 <= begin + x[k].size; p += 8) {
                        uint64_t value = 0; mach_vm_size_t got = 0;
                        if (mach_vm_read_overwrite(mach_task_self(), p, 8, (mach_vm_address_t)&value, &got) || got != 8 || value != from) continue;
                        const mach_vm_address_t page = p & ~(uint64_t)vm_page_mask; mach_vm_size_t n = vm_page_size; vm_region_basic_info_data_64_t was;
                        mach_vm_address_t where = page; mach_msg_type_number_t words = VM_REGION_BASIC_INFO_COUNT_64; mach_port_t none = MACH_PORT_NULL;
                        if (mach_vm_region(mach_task_self(), &where, &n, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&was, &words, &none)) continue;
                        if (mach_vm_protect(mach_task_self(), page, vm_page_size, 0, VM_PROT_READ | VM_PROT_WRITE | VM_PROT_COPY)) continue;
                        *(volatile uint64_t *)p = to; changed++;
                        mach_vm_protect(mach_task_self(), page, vm_page_size, 0, was.protection);
                    }
                }
            }
            at += c->cmdsize;
        }
    }
    return changed;
}

// Only for programs in this list: others may want HDR for a file, not for the screen.
static int bladePhotosForThisScreen(void) {
    const char *name = getprogname();
    if (!name || strcmp(name, "Preview")) return -1;
    Boolean there = false;
    if (CFPreferencesGetAppBooleanValue(CFSTR("BladePhotoHDR"), kCFPreferencesAnyApplication, &there) && there) return -2;
    void *imageio = dlopen("/System/Library/Frameworks/ImageIO.framework/ImageIO", RTLD_LAZY);
    const uint64_t hdr = imageio ? (uint64_t)dlsym(imageio, "kCGImageSourceDecodeToHDR") : 0, sdr = imageio ? (uint64_t)dlsym(imageio, "kCGImageSourceDecodeToSDR") : 0;
    if (!hdr || !sdr) return -3;
    int changed = 0; mach_vm_address_t at = 0; mach_vm_size_t size = 0; natural_t depth = 0;
    // The ARM program is mapped by the translator, dyld does not list it: look for it in the address space.
    for (;; at += size) {
        vm_region_submap_info_data_64_t info; mach_msg_type_number_t n = VM_REGION_SUBMAP_INFO_COUNT_64;
        if (mach_vm_region_recurse(mach_task_self(), &at, &size, &depth, (vm_region_recurse_info_t)&info, &n)) break;
        if (info.is_submap) { if (at >= 0x7ff800000000ull) continue; depth++; size = 0; continue; }
        struct mach_header_64 h; mach_vm_size_t got = 0;
        if (!(info.protection & VM_PROT_READ) || size < sizeof(h)) continue;
        if (mach_vm_read_overwrite(mach_task_self(), at, sizeof(h), (mach_vm_address_t)&h, &got) || got != sizeof(h)) continue;
        if (h.magic == MH_MAGIC_64 && h.filetype == MH_EXECUTE && h.sizeofcmds < 1 << 20) changed += bladeRepoint((const struct mach_header_64 *)at, size, hdr, sdr);
    }
    return changed;
}
