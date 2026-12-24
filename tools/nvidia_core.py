"""NVIDIA's own kernel core (open-gpu-kernel-modules, MIT) compiled for our kernel, without make: nullmoth's build_rm620.sh, step by step.
nvidia_core.py core|modeset|driver [first N files]      Needs private/src-nv (both source trees). Result: build/nvidia/ogkm/src/nvidia/_out/Darwin_x86_64/libnvkernel.a
Nothing here is loaded or installed. Not published: the build; this script and the patches' origin are."""
import concurrent.futures as cf,os,re,shlex,shutil,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];NM=R/'private/src-nv/nvidia-macos-driver';SRC=R/'private/src-nv/open-gpu-kernel-modules'
W=R/'build/nvidia';T=W/'ogkm';NV=T/'src/nvidia';VERSION='620.70.06'
CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang';TOOLS=Path.home()/'.local/blade-toolchain/bin'

def patched():
    """A copy of NVIDIA's tree with nullmoth's patches and the four places that learn the name of this system."""
    names=sorted(p.name for p in (NM/'kexts/NVRM/patches').glob('*.patch'));mark=T/'.nm-patches'
    if mark.exists() and mark.read_text().split()==names:return
    if T.exists():shutil.rmtree(T)
    shutil.copytree(SRC,T,ignore=shutil.ignore_patterns('.git'))
    for n in names:
        text=(NM/'kexts/NVRM/patches'/n).read_text()
        for root in ('.','src/nvidia-modeset'):
            if subprocess.run(['/usr/bin/patch','-p1','-F0','-s','-C'],cwd=T/root,input=text,text=True,capture_output=True).returncode==0:
                subprocess.run(['/usr/bin/patch','-p1','-F0','-s'],cwd=T/root,input=text,text=True,check=True,capture_output=True);break
        else:raise SystemExit(f'STOPPED: {n} does not fit')
    def edit(rel,old,new):
        p=T/rel;s=p.read_text()
        if s.count(old)!=1:raise SystemExit(f'STOPPED: {rel}: {s.count(old)} places')
        p.write_text(s.replace(old,new))
    edit('src/common/sdk/nvidia/inc/cpuopsys.h','defined(__INTEGRITY) ) && !defined(nvmacosx)','defined(__INTEGRITY) || defined(NV_DARWIN) ) && !defined(nvmacosx)')
    for rel in ('src/common/inc/nvVer.h','src/common/inc/nvUnixVersion.h'):
        edit(rel,'defined(NV_QNX) || defined(NV_INTEGRITY) || \\','defined(NV_QNX) || defined(NV_INTEGRITY) || defined(NV_DARWIN) || \\')
    edit('src/common/inc/nvBldVer.h','#if defined(NV_LINUX) || defined(NV_BSD) || defined(NV_SUNOS)\n','#if defined(NV_LINUX) || defined(NV_BSD) || defined(NV_SUNOS) || defined(NV_DARWIN)\n')
    for p in (T/'src').rglob('*.orig'):p.unlink()
    mark.write_text('\n'.join(names)+'\n');print('patches:',len(names))

def rules(at,*files):
    """The simple assignments of NVIDIA's make files, for x86_64."""
    v={'TARGET_ARCH':'x86_64','SRC_COMMON':'../common','MBEDTLS_VERSION':'3.6.2','VERSION_MK_DIR':'../../'}
    expand=lambda s:re.sub(r'\$\((\w+)\)',lambda m:v.get(m[1],''),s)
    for f in files:
        live=[]
        for line in re.sub(r'\\\n',' ',(at/f).read_text()).split('\n'):
            m=re.match(r'\s*if(n?)eq\s*\((.*?),\s*(.*?)\)\s*$',line)
            if m:live.append((expand(m[2]).strip()==expand(m[3]).strip())!=bool(m[1]));continue
            if re.match(r'\s*ifn?def|\s*ifn?eq',line):live.append(False);continue
            if re.match(r'\s*else\b',line):live[-1]=not live[-1];continue
            if re.match(r'\s*endif\b',line):live.pop();continue
            m=re.match(r'\s*(\w+)\s*(\+=|:=|\?=|=)\s*(.*)$',line)
            if m and all(live) and '$(call' not in m[3] and '$(shell' not in m[3]:
                name,how,value=m[1],m[2],expand(m[3].split(' #')[0]).strip()
                v[name]=(v.get(name,'')+' '+value).strip() if how=='+=' else v.get(name) or value if how=='?=' else value
    return v

def archive(at,name,v,extra,flags,ident,most=0):
    """Compiles all of one part and makes its archive."""
    out=at/'_out/Darwin_x86_64';out.mkdir(parents=True,exist_ok=True);text=out/'g_nvid_string.c';text.write_text(ident)
    # SRCS_CXX: the DisplayPort library
    sources=v['SRCS'].split()+v.get('SRCS_CXX','').split();want=sources[:most] if most else sources+[str(text.relative_to(at))]
    flags=[f for f in flags if f not in('-mcmodel=kernel','-fno-pic')]
    base=['-mmacosx-version-min=15.0','-mkernel','-DNV_DARWIN','-fcf-protection=branch','-fno-jump-tables','-w','-O2','-fno-strict-aliasing',
        '-DNV_X86_64','-DNV_ARCH_BITS=64',f'-DNV_VERSION_STRING="{VERSION}"',f'-ffile-prefix-map={T}=nvidia',*flags]
    objects=[out/(Path(s).stem+'.o') for s in want]
    if len(set(objects))!=len(objects):raise SystemExit('STOPPED: two files of one name')
    print(name+':',len(want),'files');sys.stdout.flush()
    def one(s,o):
        cxx=s.endswith('.cpp')
        r=subprocess.run(['nice','-n','10',CLANG.with_name('mac-clang++') if cxx else CLANG,*base,*(v['CXX_ONLY'] if cxx else ['--std=gnu11']),*extra(s),'-c',s,'-o',o],cwd=at,capture_output=True,text=True)
        return s,r.returncode,r.stderr
    bad=[]
    with cf.ThreadPoolExecutor(6) as e:
        for s,code,err in e.map(one,want,objects):
            if code:bad.append(s);(len(bad)<=6) and print('FAILED',s,*re.findall(r'.*error:.*',err)[:2],sep='\n   ')
    print('failed',len(bad),'of',len(want))
    if bad:raise SystemExit(1)
    if most:return
    lib=out/name;lib.unlink(missing_ok=True);listed=W/(name+'.txt');listed.write_text('\n'.join(map(str,objects))+'\n')
    subprocess.run([TOOLS/'llvm-libtool-darwin','-static','-o',lib,'-filelist',listed],check=True,stderr=subprocess.DEVNULL)
    print(name,lib.stat().st_size>>20,'MB, names of the owner in it:',len(re.findall(os.environ.get('USER','?').encode(),lib.read_bytes())))

def core(most=0):
    v=rules(NV,'srcs.mk','src/libraries/libspdm/nvidia/openspdm.mk','Makefile')
    spdm=set(v['LIBSPDM_SOURCES'].split());more=['-I'+i for i in v['LIBSPDM_INCLUDES'].split()]+['-D'+d for d in shlex.split(v['LIBSPDM_DEFINES'])]
    archive(NV,'libnvkernel.a',v,lambda s:more if s in spdm else [],['-fno-omit-frame-pointer',*shlex.split(v['CFLAGS'])],
        f'const char  NVRM_ID[] = "nvidia id: NVIDIA UNIX Open Kernel Module for x86_64 {VERSION} Release Build (Blade Native 27)";\nconst char *const pNVRM_ID =  NVRM_ID + 11;\n',most)

def modeset(most=0):
    at=T/'src/nvidia-modeset';v=rules(at,'srcs.mk','Makefile');v['CXX_ONLY']=shlex.split(v['CXX_ONLY_CFLAGS'])
    archive(at,'libnvkms.a',v,lambda s:[],shlex.split(v['CFLAGS']),
        f'const char  NV_KMS_ID[] = "nvidia id: NVIDIA UNIX Open Kernel Mode Setting Driver for x86_64 {VERSION} Release Build (Blade Native 27)";\nconst char *const pNV_KMS_ID =  NV_KMS_ID + 11;\n',most)

def careful(to):
    """A copy of nullmoth's driver for the first tries on this laptop: every step of the start goes into our log on the disk and rests three seconds
    before the next, and a start asked for by hand runs in a kernel thread of its own, as their automatic one does."""
    shutil.rmtree(to,ignore_errors=True);shutil.copytree(NM/'kexts/NVRM',to);p=to/'NVRM.cpp';s=p.read_text()
    def once(a,b):
        nonlocal s
        if s.count(a)!=1:raise SystemExit(f'STOPPED: NVRM.cpp: {s.count(a)} places for {a[:60]!r}')
        s=s.replace(a,b)
    once('#define LOG(fmt, ...) do { kprintf("NVRM-xnu: " fmt "\\n", ##__VA_ARGS__); IOLog("NVRM-xnu: " fmt "\\n", ##__VA_ARGS__); } while (0)',
        'extern "C" void blade_say(const char *, ...);\nextern "C" boolean_t ml_get_interrupts_enabled(void);\n#define LOG(fmt, ...) do { blade_say("NVRM-xnu: " fmt "\\n", ##__VA_ARGS__); if (ml_get_interrupts_enabled()) IOLog("NVRM-xnu: " fmt "\\n", ##__VA_ARGS__); } while (0)')
    begin=s.index('IOReturn NVRM::go(uint32_t pass)');end=s.index('bool NVRM::interruptFilter(',begin);part=s[begin:end]
    wait='IOSleep(3000); ' if os.environ.get('BLADE_NVIDIA_STEPS') else ''      # to photograph the step before a crash; in braces, or the pause after "if (!ok)" comes always
    part,n=re.subn(r'(?m)^(\s+(?:if \(!ok\) )?)(LOG\(.*\);)$',lambda m:f'{m[1]}{{ {m[2]} {wait}}}',part)
    if n<12:raise SystemExit(f'STOPPED: only {n} steps found')
    s=s[:begin]+part+s[end:]
    once('    return me->fOwner->go((uint32_t)args->scalarInput[0]);\n',"""    struct Asked { NVRM *who; uint32_t pass; IOReturn answer; IOLock *lock; bool done; } asked = { me->fOwner, (uint32_t)args->scalarInput[0], kIOReturnError, IOLockAlloc(), false };
    thread_t own = THREAD_NULL;
    if (!asked.lock) return kIOReturnNoMemory;
    if (kernel_thread_start([](void *p, wait_result_t) {
            Asked *a = (Asked *)p;
            const IOReturn answer = a->who->go(a->pass);
            IOLockLock(a->lock);
            a->answer = answer;
            a->done = true;
            IOLockWakeup(a->lock, a, true);
            IOLockUnlock(a->lock);
            thread_terminate(current_thread());
        }, &asked, &own) != KERN_SUCCESS) { IOLockFree(asked.lock); return kIOReturnNoResources; }
    thread_deallocate(own);
    IOLockLock(asked.lock);
    while (!asked.done) IOLockSleep(asked.lock, &asked, THREAD_UNINT);
    IOLockUnlock(asked.lock);
    IOLockFree(asked.lock);
    return asked.answer;
""")
    # blade-nv-auto=1: the first program the owner lists starts the chip (metal/nvidia_choice.h), without the administrator. Anyone may then ask for the whole
    # start, 2; the firmware files stay the administrator's. 77 puts the firmware's ACPI tables (not the Windows key's, MSDM) in the registry, 78 takes them away.
    once('    if (!kauth_cred_issuser(kauth_cred_get())) return kIOReturnNotPrivileged;\n',"""    uint32_t bladeAuto = 0;
    if (!PE_parse_boot_argn("blade-nv-auto", &bladeAuto, sizeof(bladeAuto))) bladeAuto = 0;
    if (!kauth_cred_issuser(kauth_cred_get()) && !(bladeAuto == 1 && (args->scalarInput[0] == 2 || args->scalarInput[0] == 77 || args->scalarInput[0] == 78))) return kIOReturnNotPrivileged;
    if (args->scalarInput[0] == 77 || args->scalarInput[0] == 78) {
        IOACPIPlatformDevice *acpi = rtd3Acpi(me->fOwner);
        if (!acpi) return kIOReturnNoDevice;
        for (unsigned i = 0; i < 40; i++) {
            char key[32];
            snprintf(key, sizeof(key), i ? "blade-acpi-SSDT-%u" : "blade-acpi-DSDT", i - 1);
            const OSData *table = args->scalarInput[0] == 77 ? acpi->getACPITableData(i ? "SSDT" : "DSDT", i ? i - 1 : 0) : nullptr;
            if (table) me->fOwner->setProperty(key, const_cast<OSData *>(table)); else me->fOwner->removeProperty(key);
        }
        return kIOReturnSuccess;
    }
""")
    p.write_text(s)
    # After a system sleep IOPCIFamily gives the chip its config space back; after _OFF and _ON nobody does: message interrupts, payload size and the rest
    # stay at their reset values. So it is kept before _OFF and put back after _ON, before the driver's own resume, which then finds what it left.
    s=p.read_text()
    once('        [](void *c) { return nv_rtd3_power_off(rtd3Acpi((NVRM *)c)); },\n        [](void *c) { return nv_rtd3_power_on(rtd3Acpi((NVRM *)c)); },\n',
"""        [](void *c) {
            IOPCIDevice *pci = ((NVRM *)c)->fPCI;
            UInt8 at = 0; pci->findPCICapability(kIOPCICapabilityIDMSI, &at);
            const IOReturn kept = pci->saveDeviceState();
            LOG("RTD3 off: config kept -> 0x%x, message control 0x%04x, command 0x%04x", kept, at ? pci->configRead16(at + 2) : 0, pci->configRead16(4));
            return kept == kIOReturnSuccess ? nv_rtd3_power_off(rtd3Acpi((NVRM *)c)) : 0;
        },
        [](void *c) {
            IOPCIDevice *pci = ((NVRM *)c)->fPCI;
            if (!nv_rtd3_power_on(rtd3Acpi((NVRM *)c))) return 0;
            unsigned ms = 0;
            while (pci->configRead16(0) != 0x10de && ms < 1000) { IOSleep(10); ms += 10; }
            const IOReturn back = pci->restoreDeviceState();
            UInt8 at = 0; pci->findPCICapability(kIOPCICapabilityIDMSI, &at);
            LOG("RTD3 on: on the bus after %u ms, config back -> 0x%x, message control 0x%04x, command 0x%04x", ms, back, at ? pci->configRead16(at + 2) : 0, pci->configRead16(4));
            ((NVRM *)c)->bladeWindowBack();
            return 1;
        },
""")
    p.write_text(s)
    # 2026-12-24: after _ON the window to the chip's memory (BAR1) was 256 MB again instead of 4 GB, and one write at once did not bring it back. The chip runs its
    # own start-up program then: wait for its end (GFW_BOOT, dev_gc6_island.h of NVIDIA's open driver, ga102), then set the size and look, up to 2 s.
    s=p.read_text()
    once('    void rtd3Arm();','    void bladeWindowBack();\n    void rtd3Arm();')
    once('void NVRM::rtd3Arm()\n',"""void NVRM::bladeWindowBack()
{
    PciSave &s = fPciSave;
    if (!s.valid) return;
    unsigned ms = 0; UInt32 mask = 0, step = 0;
    if (IOMemoryDescriptor *md = IOMemoryDescriptor::withPhysicalAddress((IOPhysicalAddress)fNv.bars[0].cpu_address + 0x118000, 0x1000, kIODirectionInOut)) {
        if (IOMemoryMap *map = md->map(kIOMapInhibitCache)) {
            volatile UInt32 *r = (volatile UInt32 *)map->getVirtualAddress();
            for (;; ms += 10) {
                mask = r[0x128 / 4]; step = (mask != 0xffffffffU && (mask & 1)) ? r[0x234 / 4] : 0;
                if ((step & 0xff) == 0xff && step != 0xffffffffU) break;
                if (ms >= 4000) break;
                IOSleep(10);
            }
            map->release();
        }
        md->release();
    }
    LOG("wake: the chip's own start-up: mask 0x%08x, progress 0x%08x after %u ms", mask, step, ms);
    const UInt16 cmd = fPCI->configRead16(0x04);
    fPCI->configWrite16(0x04, cmd & ~0x2);           // a size is changed only while memory decode is off (PCIe 7.8.6)
    unsigned tries = 0; bool ok = false;
    for (; tries < 100 && !ok; tries++) {
        if (tries) IOSleep(20);
        for (unsigned i = 0; i < s.rbCount; i++)
            if ((fPCI->extendedConfigRead32(s.rbOff[i]) ^ s.rbCtl[i]) & 0x3f00) fPCI->extendedConfigWrite32(s.rbOff[i], s.rbCtl[i]);
        ok = true;
        for (unsigned i = 0; i < s.rbCount; i++) if ((fPCI->extendedConfigRead32(s.rbOff[i]) ^ s.rbCtl[i]) & 0x3f00) ok = false;
    }
    for (unsigned i = 0; i < 6; i++) fPCI->configWrite32(0x10 + i * 4, s.bar[i]);
    for (unsigned i = 0; i < s.rbCount; i++)
        LOG("wake: window %u: sizes 0x%08x, control 0x%08x, wanted 0x%08x", i, fPCI->extendedConfigRead32(s.rbOff[i] - 4), fPCI->extendedConfigRead32(s.rbOff[i]), s.rbCtl[i]);
    for (unsigned i = 0; i < 6; i++) { const UInt32 now = fPCI->configRead32(0x10 + i * 4); if (now != s.bar[i]) LOG("wake: address register 0x%02x is 0x%08x, wanted 0x%08x", 0x10 + i * 4, now, s.bar[i]); }
    fPCI->configWrite16(0x04, cmd);
    LOG("wake: window sizes %s after %u tries", ok ? "right" : "REFUSED", tries);
}
void NVRM::rtd3Arm()
""")
    p.write_text(s)
    # Switching the chip off (nv_rtd3.cpp): its answers go into our log, and a refused _OFF is not tried again every minute.
    q=to/'nv_rtd3.cpp';t=q.read_text();a='else if (r == NV_RTD3_TICK_OFF_FAILED) kprintf("NVRM-xnu: RTD3 power-off failed, GPU resumed and left on\\n");'
    if t.count(a)!=1 or 'static struct nv_rtd3 g_rtd3;' not in t:raise SystemExit('STOPPED: nv_rtd3.cpp has changed')
    t=t.replace(a,'else if (r == NV_RTD3_TICK_OFF_FAILED) { g_rtd3.enabled = 0; kprintf("NVRM-xnu: RTD3 power-off failed, GPU resumed and left on until the next start\\n"); }')
    q.write_text(t.replace('static struct nv_rtd3 g_rtd3;','extern "C" void blade_say(const char *, ...);\nstatic struct nv_rtd3 g_rtd3;').replace('kprintf(','blade_say('))
    # Off 10 s after the last program that uses the chip has ended (theirs: 60); the owner's wish, 2026-12-24.
    q=to/'nv_rtd3_policy.h';h=q.read_text();a='#define NV_RTD3_IDLE_SECONDS 60'
    if h.count(a)!=1:raise SystemExit('STOPPED: nv_rtd3_policy.h has changed')
    q.write_text(h.replace(a,'#define NV_RTD3_IDLE_SECONDS 10'))
    # Their message functions write to macOS's log also while interrupts are off (inside NVIDIA's own locks). Apple's kernel lets it pass, ours panics
    # ("IOLog called with interrupts disabled", 2026-12-23). Our own log may be written to at any time; macOS's only when it is allowed.
    for name in ('os-xnu.cpp','os-xnu2.cpp'):
        q=to/name;t=q.read_text();n=len(re.findall(r'\bIOLog\(',t))
        if not n:raise SystemExit(f'STOPPED: no message in {name}')
        t=re.sub(r'\bIOLog\(','blade_nv_log(',t);k=[m.end() for m in re.finditer(r'(?m)^#include .*\n',t)][-1]
        depth=t[:k].count('{')-t[:k].count('}')
        k=[m.end() for m in re.finditer(r'(?m)^#include .*\n',t) if t[:m.end()].count('{')==t[:m.end()].count('}')][0]
        t=t[:k]+'#include <IOKit/IOLib.h>\nextern "C" void blade_say(const char *, ...);\nextern "C" boolean_t ml_get_interrupts_enabled(void);\n#define blade_nv_log(...) do { blade_say(__VA_ARGS__); if (ml_get_interrupts_enabled()) IOLog(__VA_ARGS__); } while (0)\n'+t[k:]
        q.write_text(t)
    return to

def rehearsal(most=0):
    """The same driver with gpucheck/nvidia_rehearse_step1.c inside, for build/nvidia-rehearse. Never for the kernel."""
    driver(rehearsal=True)

def driver(most=0,rehearsal=False):
    """NVRM.kext: nullmoth's driver around the two archives, linked as our own drivers are (xnulinux's kexts/build.py)."""
    src=careful(W/'nvrm-source');out=W/('nvrm-rehearsal' if rehearsal else 'nvrm');shutil.rmtree(out,ignore_errors=True);out.mkdir();kms=T/'src/nvidia-modeset';c=T/'src/common'
    v=rules(NV,'srcs.mk','src/libraries/libspdm/nvidia/openspdm.mk','Makefile');headers=Path.home()/'w/dvm/toolchains/sdks/MacOSX26.1.sdk/System/Library/Frameworks/Kernel.framework/Headers'
    folders=[NV/x for x in ('arch/nvalloc/unix/include','arch/nvalloc/common/inc','arch/nvalloc/common/inc/gsp')]+[c/'sdk/nvidia/inc',c/'sdk/nvidia/inc/hw',c/'inc',c/'shared/inc']+\
        [NV/x for x in ('inc','inc/os','inc/kernel','kernel/inc','interface')]+[c/'nvlink/interface',c/'inc/swref',c/'inc/swref/published']+\
        [NV/x for x in ('inc/libraries','src/libraries','generated','src/mm/uvm/interface')]+[c/'uproc/os/libos-v2.0.0/include',c/'uproc/os/common/include',c/'inc/displayport',c/'nvlink/inband/interface']+\
        [kms/x for x in ('os-interface/include','kapi/interface','kapi/include')]+[c/'unix/nvidia-push/interface',kms/'interface',kms/'include',c/'unix/common/inc',c/'modeset',c/'unix/common/utils/interface']
    defines=[f for f in shlex.split(v['CFLAGS']) if re.match('-D(?!NVRM$|_LANGUAGE_C$|__NO_CTYPE$|MBEDTLS)',f)]+['-DNV_DARWIN','-DNV_X86_64','-DNV_ARCH_BITS=64',f'-DNV_VERSION_STRING="{VERSION}"']
    base=['-fapple-kext','-mkernel','-nostdinc','-isystem',subprocess.run([CLANG,'-print-resource-dir'],capture_output=True,text=True).stdout.strip()+'/include',f'-I{headers}',f'-I{src}',*(f'-I{f}' for f in folders),
        '-DKERNEL','-DKERNEL_PRIVATE','-DDRIVER_PRIVATE','-DAPPLE','-DNeXT',*defines,'-mmacosx-version-min=15.0','-g0',f'-ffile-prefix-map={src}=driver',f'-ffile-prefix-map={T}=nvidia','-fno-builtin','-fno-common','-w','-O2','-mllvm','-disable-atexit-based-global-dtor-lowering']
    inner=['-mmacosx-version-min=15.0','-mkernel','-DNV_DARWIN','-fcf-protection=branch','-fno-jump-tables','-w','-O2','-DNV_X86_64','-DNV_ARCH_BITS=64',f'-DNV_VERSION_STRING="{VERSION}"',
        *(f for f in shlex.split(v['CFLAGS']) if f not in('-mcmodel=kernel','-fno-pic')),f'-ffile-prefix-map={src}=driver',f'-ffile-prefix-map={T}=nvidia','--std=gnu11']
    jobs=[(f,[CLANG.with_name('mac-clang++'),*base,'-std=c++17','-fno-rtti','-fno-exceptions'],None) for f in sorted(src.glob('*.cpp'))]
    jobs+=[(src/'nvrm_kapi_fields.c',[CLANG,*base,'-std=gnu11'],None)]
    jobs+=[(src/n,[CLANG,*inner],NV) for n in ('nvrm_pageoff.c','nvrm_pmgr.c')]
    if rehearsal:jobs+=[(R/'gpucheck/nvidia_rehearse_step1.c',[CLANG,*inner],NV)]
    objects=[out/(f.stem+'.o') for f,_,_ in jobs];bad=0
    def one(job,o):return job[0],subprocess.run(['nice','-n','10',*job[1],'-c',job[0],'-o',o],cwd=job[2],capture_output=True,text=True)
    with cf.ThreadPoolExecutor(6) as e:
        for f,r in e.map(one,jobs,objects):
            if r.returncode:bad+=1;print('FAILED',f.name,*re.findall(r'.*error:.*',r.stderr)[:4],sep='\n   ')
    print('driver:',len(jobs),'files, failed',bad)
    if bad:raise SystemExit(1)
    bundle=out/'NVRM.kext/Contents';(bundle/'MacOS').mkdir(parents=True);shutil.copy(src/'Info.plist',bundle)
    r=subprocess.run([Path.home()/'w/dvm/toolchains/linux/toolchain/bin/aarch64-apple-darwin-ld','-arch','x86_64','-kext','-platform_version','macos','26.0','26.0','-o',bundle/'MacOS/NVRM',*objects,
        NV/'_out/Darwin_x86_64/libnvkernel.a',kms/'_out/Darwin_x86_64/libnvkms.a'],capture_output=True,text=True)
    if r.returncode:print(r.stderr[-3000:]);raise SystemExit('STOPPED: not linked')
    print('NVRM.kext',(bundle/'MacOS/NVRM').stat().st_size>>20,'MB')

def main():
    what=sys.argv[1] if len(sys.argv)>1 else 'core';patched();{'core':core,'modeset':modeset,'driver':driver,'rehearsal':rehearsal}[what](int(sys.argv[2]) if len(sys.argv)>2 else 0)

if __name__=='__main__':main()
