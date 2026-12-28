"""Link the private research collection with an external APFS mount checkpoint."""
import re,argparse
import gpu_payload
import metal_bundle
import translator_files
import hashlib
import json
import os
import plistlib
import subprocess
import tempfile
import vm_account
from pathlib import Path
import uuid

from apfs_files import Volume
from blade_cpu import archive
from drivers import DESKTOP_PROVIDERS
# The Surface's macOS 27 as a daily system: disk images (.dmg, "error 153" without it, 2026-12-21), FAT and exFAT sticks and
# cards (the BLADE stick's own BLADE-DATA showed in /Volumes but could not be read), CD/DVD images inside some .dmg files.
# USB hubs, and with them everything behind a dock or a monitor's USB sockets (without it only the hub itself shows, 2026-12-24).
SURFACE_HUBS=('AppleUSBHub','AppleUSBHostMergeProperties')
SURFACE_DISKS=('AppleDiskImages2','msdosfs','exfat','cd9660','udf')
import trackpad_kexts
import surface_kexts
import touch_kext
import sse_thunks
import battery_kext
import camera_kext
import light_kext
import lid_kext
import nvidia_kext
import thunder_kext
import sound_kexts
import surface_stage
import wireless_kexts
import bluetooth_kext
from collection_probe import DARWIN27,MODEL,DISK_IMAGES,build as build_collection
from image import make_esp
from inspect_macho import inspect, require
from link_diagnostic import flags, ld
from kernel_flags import APPLE,DTOR,NO_SSE,link_order,rebuilt,recipe
from micron_stage import ROOT_UUID
from pe import verify
from readback import check
from research_members import link_inputs
from symbolsets import generate
from preflight_range import collection_header
from system_image import START, binding, compile_bound_efi, layout, regular, system
from transition import validate
from verify_types import records
import struct

# Only for IOACPIFamily's headers, which are not in the kernel's source. The SDK's other headers clash with it.
SDK_ACPI = Path.home()/'w/dvm/toolchains/sdks/MacOSX26.1.sdk/System/Library/Frameworks/Kernel.framework/Headers/IOKit/acpi'
def acpi_headers():
    folder=Path('build/acpi-headers').resolve();(folder/'IOKit').mkdir(parents=True,exist_ok=True)
    link=folder/'IOKit/acpi'
    if not link.is_symlink():link.symlink_to(SDK_ACPI)
    return folder
MARKER = 'System/Library/CoreServices/SystemVersion.plist'


def bound_image(image):
    record = json.loads((image.parent/'system.json').read_text())
    require(image.is_relative_to(Path('build').resolve()) and record['grouped'])
    saved_binding = Path('build/surface-install/binding.h')
    if image.name == 'system.json' and saved_binding.is_file():
        # The kernel starts only the macOS whose version file is this one, byte for byte. BLADE_OS_PLIST names another
        # system's (tools/rebuild.sh), so a kernel for an update can be built before the first restart into it.
        marker = Path(os.environ.get('BLADE_OS_PLIST','/System/Library/CoreServices/SystemVersion.plist')).read_bytes()
        firmware_binding = saved_binding.read_text()
    else:
        with regular(image) as file:
            actual = {**layout(image, record['size']), **system(file, START*512, record['size'])}
            require(all(record[key]==value for key,value in actual.items()))
            volume = Volume(file, START*512, record['size'], record['volume_block'])
            marker = volume.read(MARKER, 4096)
            firmware_binding = binding(file, record)
    version = plistlib.loads(marker)
    other = os.environ.get('BLADE_OS_PLIST') and image.name == 'system.json'
    require(record['build']=='26B131' and version['ProductBuildVersion'] in (('26B131','26C91') if other else ('26B131',)))
    volume_id = str(uuid.UUID(record['volume'])).upper()
    partition_id = str(uuid.UUID(record['partition'])).upper()
    require(volume_id != partition_id)
    return volume_id,partition_id,marker,firmware_binding


def rename(source,target,names):
    subprocess.run(['llvm-objcopy',*(f'--redefine-sym={a}={b}' for a,b in names.items()),source,target],check=True)
    table = subprocess.check_output(['llvm-nm',target]).decode()
    for new in names.values():
        require(f' T {new}' in table)


def surface_marks(folder,build,members):
    """Surface bring-up: rootprobe/surface_marks.c writes each early kernel step and any panic on the firmware screen.
    kernel_debug_string_early and panic are renamed in copies of their objects and wrapped. Surface builds only."""
    import gzip
    font_path = Path('/usr/share/kbd/consolefonts/default8x16.psfu.gz')
    if not font_path.is_file():
        font_path = Path('private/surface/default8x16.psfu.gz')
    font = gzip.decompress(font_path.read_bytes())
    import struct
    magic,_,header,_,count,size,height,width = struct.unpack_from('<8I',font)
    require(magic==0x864ab572 and count>=128 and size==16 and height==16 and width==8)   # PSF2, 8x16
    glyphs = [font[header+16*c:header+16*c+16] for c in range(32,127)]
    (folder/'surface_font.h').write_text('static const unsigned char blade_font[95][16]={\n'+
        ',\n'.join('{'+','.join(map(str,g))+'}' for g in glyphs)+'};\n')
    for suffix,names in (('providers/bsd__kern__kdebug.c.o',{'_kernel_debug_string_early':'_blade_kdse_orig'}),
                         ('providers/osfmk__kern__debug.c.o',{'_panic':'_blade_panic_orig'}),
                         ('providers/pexpert__i386__pe_serial.c.o',{'_serial_init':'_blade_serial_init_orig'}),
                         ('/pe_init.o',{'_PE_init_platform':'_blade_PE_init_platform_orig'})):
        found = [i for i,m in enumerate(members) if str(m).endswith(suffix)]
        require(len(found)==1)
        copy = folder/('marks-'+Path(suffix).name)
        rename(members[found[0]],copy,names)
        members[found[0]] = copy
    archive = folder/'intel-acpi.a'
    # vstart's own steps before PE_init_platform, marked on screen: a copy of i386_init.c with blade_mark() calls,
    # compiled like tools/blade_cpu.py compiles cpuid.c, replacing i386_init.o in the archive.
    source = Path('src/xnu/osfmk/i386/i386_init.c')
    text = source.read_text()
    marks = [('\tif (!kernel_mach_header_is_in_fileset(k_mh)) {','slide: start'),
             ('\tPE_set_kc_header(KCKindPrimary, kc_mh, slide);','slide: PE_set_kc_header'),
             ('\tkernel_collection_slide(kc_mh, (const void **) (void *)collection_base_pointers);','slide: kernel_collection_slide'),
             ('\tkernel_collection_adjust_mh_addrs(kc_mh, slide, false,','slide: adjust_mh_addrs'),
             ('\t\tpal_serial_init();','vstart: serial'),
             ('\t\tif (kernelBootArgs->Version >= 2 && kernelBootArgs->Revision >= 1 &&','vstart: slide check'),
             ('\t\tkernelBootArgs = (boot_args *)\n\t\t    ml_static_ptovirt(boot_args_start);','vstart: slide done'),
             ('\t\tPE_init_platform(FALSE, kernelBootArgs);','vstart: PE_init_platform next'),
             ('\t\tIdle_PTs_init();','vstart: Idle_PTs_init'),
             ('\t\tcpu_data_alloc(TRUE);','vstart: cpu_data_alloc')]
    for anchor,label in marks:
        require(text.count(anchor)==1)
        indent = anchor[:len(anchor)-len(anchor.lstrip('\t'))]
        text = text.replace(anchor,f'{indent}blade_mark("{label}");\n'+anchor)
    first = '\t\tkernelBootArgs = (boot_args *)boot_args_start;\n'
    require(text.count(first)==1)
    text = text.replace(first,first+'\t\tblade_early_args(kernelBootArgs);\n')
    text = text.replace('#include <i386/pmap.h>\n','#include <i386/pmap.h>\nextern void blade_mark(const char *);\nextern void blade_early_args(const boot_args *);\n',1)
    require('extern void blade_mark' in text)
    local = folder/'i386_init.c'
    local.write_text(text)
    flags = json.loads((build/'entry/flags.json').read_text())
    work = folder/'marks-archive'
    work.mkdir(exist_ok=True)
    subprocess.run([*flags,'-include','meta_features.h','-std=gnu17','-I'+str(source.parent.resolve()),'-c',local,
                    '-o',work/'i386_init.o'],check=True)
    subprocess.run(['llvm-ar','rD',archive,work/'i386_init.o'],check=True)
    # Deeper rest for an idle processor (rootprobe/deep_idle.inc), off until debug.blade_idle is set (rootprobe/idle_sysctl.c).
    source = Path('src/xnu/osfmk/i386/pmCPU.c')
    text = source.read_text()
    halt = '\t\tpal_hlt();\n\t\t/* Once woken, re-disable interrupts. */\n\t\tpal_cli();\n'
    require(text.count(halt)==1 and text.count('\n#define DELAY_UNSET ')==1)
    text = text.replace(halt,'\t\tblade_rest(ctime, ehdeadline);\n').replace('\n#define DELAY_UNSET ','\n#include "deep_idle.inc"\n#define DELAY_UNSET ')
    local = folder/'pmCPU.c'
    local.write_text(text)
    require('pmCPU.o' in subprocess.check_output(['llvm-ar','t',archive],text=True).split())
    subprocess.run([*flags,'-include','meta_features.h','-std=gnu17','-Irootprobe','-I'+str(source.parent.resolve()),*APPLE,*NO_SSE,'-c',local,
                    '-o',work/'pmCPU.o'],check=True)
    subprocess.run(['llvm-ar','rD',archive,work/'pmCPU.o'],check=True)
    # Inside the Intel archive: copies of its members with the same renaming, replaced in place.
    for member,names in (('locore.o',{'_vstart_trap_handler':'_blade_vstart_trap_orig'}),
                         ('pal_routines.o',{'_pal_i386_init':'_blade_pal_i386_init_orig'}),
                         ('tsc.o',{'_tsc_init':'_blade_tsc_init_orig'}),
                         ('rtclock.o',{'_rtclock_early_init':'_blade_rtclock_early_init_orig'}),
                         ('mp_desc.o',{'_cpu_data_alloc':'_blade_cpu_data_alloc_orig','_cpu_desc_init':'_blade_cpu_desc_init_orig',
                                       '_cpu_desc_load':'_blade_cpu_desc_load_orig','_cpu_syscall_init':'_blade_cpu_syscall_init_orig'})):
        work = folder/'marks-archive'
        work.mkdir(exist_ok=True)
        original = work/('orig-'+member)
        original.write_bytes(subprocess.check_output(['llvm-ar','p',archive,member]))
        rename(original,work/member,names)
        subprocess.run(['llvm-ar','rD',archive,work/member],check=True)
        got = subprocess.check_output(['llvm-ar','p',archive,member])
        want = (work/member).read_bytes()
        require(got == want or (got.startswith(want) and len(got) - len(want) < 8 and set(got[len(want):]) <= {10}))
    obj = folder/'surface_marks.o'
    compile_unit(build/'core/ubc_subr.json',Path('src/xnu/bsd/kern/ubc_subr.c').resolve(),
                 Path('rootprobe/surface_marks.c').resolve(),obj,['-I'+str(folder),'-fno-stack-protector'])
    members.append(obj)
    obj = folder/'idle_sysctl.o'
    compile_unit(build/'core/ubc_subr.json',Path('src/xnu/bsd/kern/ubc_subr.c').resolve(),Path('rootprobe/idle_sysctl.c').resolve(),obj)
    members.append(obj)


def recovery_binding():
    """Apple's Recovery on the Surface stick (tools/surface_stage.py): HFS+, so the partition is the root media. The kernel
    matches it as the volume; the second, distinct identity is the stick's data partition, which nothing else checks."""
    s = surface_stage
    marker = Path('build/recovery/SystemVersion.plist').read_bytes()
    require(plistlib.loads(marker)['ProductBuildVersion']=='25G83')
    volume, partition = s.ROOT_UUID, s.DATA_UUID
    text = '\n'.join(['#define BLADE_SYSTEM 1','#define BLADE_RECOVERY 1',f'#define ROOT_START {s.ROOT_START}ULL',
        f'#define ESP_SECTORS {s.ESP_SECTORS}ULL',f'#define ROOT_SECTORS {s.ROOT_SECTORS}ULL',f'#define ROOT_VOLUME "{volume}"',
        f'#define ROOT_PARTITION "{partition}"','static const unsigned char esp_id[]={'+','.join(map(str,uuid.UUID(s.ESP_UUID).bytes_le))+'};',
        'static const unsigned char '+id_array(volume)+';',''])
    return volume, partition, marker, text


def internal_binding(text,partition,image,result):
    """macOS 27 copied by the stick's installer to the Surface's internal NVMe (tools/surface_install27.sh). result.txt gives
    the partition's place and ID; the container is the image's, byte for byte, and macOS writes to it from now on."""
    fields=dict(line.split('=',1) for line in result.read_text().split() if '=' in line)
    require(fields.get('result')=='ok')
    start,size,new=int(fields['offset_bytes']),int(fields['partition_bytes']),str(uuid.UUID(fields['partition_uuid'])).upper()
    record=json.loads((image.parent/'system.json').read_text())
    require(start%512==0 and size%512==0 and size>=record['size'] and new!=partition)
    text=re.sub(r'#define ROOT_START [0-9]+ULL',f'#define ROOT_START {start//512}ULL',text,count=1)
    text=replace_once(text,f'"{partition}"',f'"{new}"')
    text=replace_once(text,id_array(partition),id_array(new))
    for name in ('root_blocks','volume_id','esp_id'):
        text,n=re.subn(r'static const unsigned (?:char|long long) '+name+r'\[\](?:\[2\])?=\{.*?\};\n','',text,flags=re.S)
        require(n==1)
    container=uuid.UUID(record['container']).bytes
    text+=(f'#define BLADE_WRITABLE_ROOT 1\n#define BLADE_INTERNAL_ROOT 1\n#define PART_SECTORS {size//512}ULL\n'
           'static const unsigned char container_id[]={'+','.join(map(str,container))+'};\n')
    return text,new


def id_array(partition):
    return 'partition_id[]={'+','.join(map(str,uuid.UUID(partition).bytes_le))+'}'


def replace_once(source, original, replacement):
    require(source.count(original)==1)
    return source.replace(original,replacement)


def compile_unit(config, original, local, obj, extra=()):
    args = json.loads(config.read_text())
    require(args[0]=='clang' and args[-4]=='-c' and args[-2]=='-o')
    subprocess.run([*args[:-4],'-I'+str(original.parent),*extra,*APPLE,*NO_SSE,'-c',local,'-o',obj],check=True)


def root_objects(folder,build,volume,partition,marker,vm_disk=False,launchd=False,desktop=False,group=None,surface=False,recovery=False,internal=False):
    header = folder/'root_identity.h'
    header.write_text(f'#define BLADE_ROOT_MOUNT 1\n'
                      f'#define BLADE_EXPECTED_VOLUME "{volume}"\n'
                      f'#define BLADE_EXPECTED_PARTITION "{partition}"\n'
                      +('#define BLADE_VM_DISK 1\n' if vm_disk else '')
                      +('#define BLADE_SURFACE 1\n' if surface else '')
                      +('#define BLADE_RECOVERY 1\n' if recovery else '')
                      +('#define BLADE_INTERNAL_ROOT 1\n' if internal else '')
                      +(f'#define BLADE_DESKTOP_REPORT 1\n#define BLADE_VOLUME_GROUP "{uuid.UUID(group)}"\n'.replace(str(uuid.UUID(group)),str(uuid.UUID(group)).upper()) if desktop else ''))
    io_source = Path('src/xnu/iokit/bsddev/IOKitBSDInit.cpp').resolve()
    io_local = folder/io_source.name
    source = io_source.read_text()
    if vm_disk:
        # Test kernels only: let USB devices arrive before BSD, as on the Blade.
        source = replace_once(source,'\tIOService::publishResource("IOBSD");','''\tuint32_t blade_wait = 0;
	if (PE_parse_boot_argn("blade-bsd-wait", &blade_wait, sizeof(blade_wait))) {
		IOSleep(blade_wait);
	}
	IOLog("Blade Native 27: BSD resource after %u ms\\n", blade_wait);
	uint32_t blade_jam = 0;
	if (PE_parse_boot_argn("blade-jam", &blade_jam, sizeof(blade_jam)) && blade_jam) {
		// Imitate a driver that never returns while IOResources is matching.
		IOService::addMatchingNotification(gIOPublishNotification, IOService::resourceMatching("boot-uuid"),
		    [](void *, void *, IOService *, IONotifier *) -> bool {
			IOLog("Blade Native 27: IOResources jammed on purpose\\n");
			for (;;) {
				IOSleep(60000);
			}
		}, NULL, NULL, -1000);
	}
	IOService::publishResource("IOBSD");''')
    start = source.index('kern_return_t\nIOFindBSDRoot(')
    end = source.index('\n}',start)+2
    io_local.write_text(source[:start]+'#include "probe.inc"\n'+source[end:])
    io_object = io_local.with_suffix('.o')
    compile_unit(build/'core/IOStartIOKit.json',io_source,io_local,io_object,
                 ['-Irootprobe','-include','tools/typed_cpp.h','-include',header,*(['-DBLADE_DESKTOP','-idirafter',acpi_headers(),*DTOR] if desktop else []),  # BladeGPU's classes
                  *(['-DBLADE_LAUNCHD'] if launchd else [])])

    bsd_source = Path('src/xnu/bsd/kern/bsd_init.c').resolve()
    bsd_local = folder/bsd_source.name
    source = bsd_source.read_text()
    anchor = '\nvoid\nbsd_init(void)'
    declaration = ('\nstatic const unsigned char blade_expected_version[]={'+','.join(map(str,marker))+'};\n'
                   # Apple's Recovery (BaseSystem) is HFS+; every other build checks a read-only APFS root.
                   +f'static const char blade_root_type[]="{"hfs" if recovery else "apfs"}";\n')
    source = replace_once(source,anchor,declaration+'#include "mount_checkpoint.inc"\n'+anchor)
    source = replace_once(source,"\t\trootdevice[0] = '\\0';",
                          '\t\tpanic("Blade Native 27: external root mount failed (%d)", err);')
    # Refuse the upstream setconf fallback to sd0a. The selected disk is bound above.
    start = source.index('\tif (err) {',source.index('\terr = IOFindBSDRoot(rootdevice,'))
    end = source.index('\n\t}',start)+3
    source = source[:start]+'''\tif (err) {
        panic("Blade Native 27: external root selection failed (%d)", err);
    }'''+source[end:]
    anchor = '\tinit_rootvnode = NULLVP;  /* use rootvnode after this point */'
    source = replace_once(source,anchor,anchor+'\n\tblade_check_mounted_system(mountlist.tqh_first);')
    bsd_local.write_text(source)
    bsd_object = bsd_local.with_suffix('.o')
    compile_unit(build/'core/bsd_init.json',bsd_source,bsd_local,bsd_object,['-Irootprobe',*(['-DBLADE_LAUNCHD'] if launchd else [])])
    vfs_source = Path('src/xnu/bsd/vfs/vfs_subr.c').resolve()
    vfs_local = folder/vfs_source.name
    vfs = vfs_source.read_text()
    first = vfs.index('\nvfs_mountroot(void)')
    anchor = '\tfor (vfsp = vfsconf; vfsp; vfsp = vfsp->vfc_next) {'
    position = vfs.index(anchor,first)+len(anchor)
    vfs_local.write_text(vfs[:position]+f"""
        if (strcmp(vfsp->vfc_name, "{'hfs' if recovery else 'apfs'}") != 0) {{
            continue;
        }}
"""+vfs[position:])
    vfs_object = vfs_local.with_suffix('.o')
    vfs_reference = build/'extra/vfs_subr.o'
    compile_unit(build/'core/vfs_subr.json',vfs_source,vfs_local,vfs_object,
                 ['-include',vfs_reference.with_suffix('.h')])
    for variable in (False,True):
        require(records(vfs_object,True,variable)==records(vfs_reference,True,variable))
    return io_object,bsd_object,vfs_object


def signature_object(folder,build,objects):
    """Accept 16 KiB code-signing pages, as the Intel shared cache uses.

    Every 16 KiB block is checked against its signed hash first; the 4 KiB page
    hashes come from the same buffer. The new cs_blob fields are at its end and
    only ubc_subr.c allocates or copies that structure.
    """
    tree = folder/'signature'
    for name in ('bsd/kern/ubc_subr.c','bsd/sys/ubc_internal.h'):
        (tree/name).parent.mkdir(parents=True)
        (tree/name).write_bytes((Path('src/xnu')/name).read_bytes())
    subprocess.run(['git','apply',Path('patches/0004-cs-16k-hash-cache.patch').resolve()],cwd=tree,check=True,
                   env=dict(os.environ,GIT_CEILING_DIRECTORIES=str(folder)))
    local = tree/'bsd/kern/ubc_subr.c'
    text = replace_once(local.read_text(),'#include <sys/ubc_internal.h>',f'#include "{tree/"bsd/sys/ubc_internal.h"}"')
    text = replace_once(text,'void\ncs_validate_page(\n','#include "darwin27/bluetooth.inc"\nvoid\ncs_validate_page(\n')
    text = replace_once(text,'''\t\t\tif (subrange_tainted & CS_VALIDATE_NX) {
\t\t\t\t*nx_p = VMP_CS_ALL_TRUE;
\t\t\t}
''','''\t\t\tif (subrange_tainted & CS_VALIDATE_NX) {
\t\t\t\t*nx_p = VMP_CS_ALL_TRUE;
\t\t\t}
\t\t\tif (subrange_validated && !subrange_tainted) {
\t\t\t\tblade_bluetooth(vp, blobs, page_offset, data);
\t\t\t}
''')
    # The library cache's page checksums from a file made once, instead of reading 6.9 GB at every start (rootprobe/cs4k.h).
    text = replace_once(text,'__attribute__((noinline))\nstatic int\ncs_native4k_prepare(vnode_t vp, struct cs_blob *blob)\n{\n',
                        '#include "cs4k.h"\n__attribute__((noinline))\nstatic int\ncs_native4k_prepare(vnode_t vp, struct cs_blob *blob)\n{\n')
    text = replace_once(text,'\tstruct cs_native4k_job job = {\n','''\tif (limit >= (16U << 20) && md->cs_type == CS_HASHTYPE_SHA256 && blob->csb_base_offset == 0 &&
\t    blade_cs4k_load(blob->csb_cdhash, limit, (uint32_t)md->cs_size, (uint8_t *)storage, (uint64_t)count * md->cs_size)) {
\t\tgoto ready;
\t}
\tstruct cs_native4k_job job = {
''')
    text = replace_once(text,'\tkr = mach_vm_protect(kernel_map, storage, allocation, TRUE, VM_PROT_READ);\n',
                        'ready:\n\tkr = mach_vm_protect(kernel_map, storage, allocation, TRUE, VM_PROT_READ);\n')
    # The page checks by the processor's SHA instructions (rootprobe/sha).
    text = replace_once(text,'/* The digest of one run of bytes */\n','#include <i386/cpuid.h>\n#include <kern/cpu_data.h>\n#include "sha/sha.h"\n/* The digest of one run of bytes */\n')
    text = replace_once(text,'\tunion cs_hash_union ctx;\n\n\tmd->cs_init(&ctx);\n','\tunion cs_hash_union ctx;\n\n\tif (blade_sha_page(md->cs_type, data, size, digest)) {\n\t\treturn;\n\t}\n\tmd->cs_init(&ctx);\n')
    local.write_text(text)
    obj = folder/'ubc_subr.o'
    original = Path('src/xnu/bsd/kern/ubc_subr.c').resolve()
    compile_unit(build/'core/ubc_subr.json',original,local,obj,['-DXNU_NATIVE_CS_HASH_CACHE=1','-Irootprobe'])
    for variable in (False,True):
        require(records(obj,True,variable)==records(objects/'core/ubc_subr.o',True,variable))
    return obj


DARWIN27_UNITS = {
    # Changed pages of a compressed program go before APFS reads their block again (rootprobe/darwin27/bluetooth.inc).
    'remaining-retry/bsd__vm__vnode_pager.c.o': [
        ('\tif (UBCINFOEXISTS(vp) == 0) {\n\t\tresult = PAGER_ERROR;\n\t\terror  = PAGER_ERROR;\n\n\t\tif (upl && must_commit) {\n',
         '''\t{
\t\textern void blade_bt_pagein(vnode_t, memory_object_offset_t, memory_object_offset_t);
\t\tblade_bt_pagein(vp, f_offset, size);
#ifdef BLADE_DESKTOP_REPORT
\t\textern void blade_ahead_pagein(vnode_t, memory_object_offset_t, memory_object_offset_t);
\t\tblade_ahead_pagein(vp, f_offset, size);
#endif
\t}
\tif (UBCINFOEXISTS(vp) == 0) {
\t\tresult = PAGER_ERROR;
\t\terror  = PAGER_ERROR;

\t\tif (upl && must_commit) {
''')],
    # Names of the translator's files are answered from memory (rootprobe/translator.c), only with blade-translator=1.
    'retry/bsd__vfs__kpi_vfs.c.o': [
        ('\ta.a_context = ctx;\n\n\t_err = (*dvp->v_op[vnop_lookup_desc.vdesc_offset])(&a);\n','''\ta.a_context = ctx;

\t{
\t\textern bool blade_translator_lookup(vnode_t, vnode_t *, struct componentname *, int *);
\t\tif (blade_translator_lookup(dvp, vpp, cnp, &_err)) {
\t\t\treturn _err;
\t\t}
\t}
\t_err = (*dvp->v_op[vnop_lookup_desc.vdesc_offset])(&a);
'''),
        # The other version's Cryptexes folder is called Cryptexes here too, when it is asked for its own name.
        ('\terror = VNOP_GETATTR(vp, vap, ctx);\n\tif (error) {\n\t\tKAUTH_DEBUG("ERROR - returning %d", error);\n\t\tgoto out;\n\t}\n',
         '''\terror = VNOP_GETATTR(vp, vap, ctx);
\tif (error) {
\t\tKAUTH_DEBUG("ERROR - returning %d", error);
\t\tgoto out;
\t}
\tif (VATTR_IS_ACTIVE(vap, va_name) && VATTR_IS_SUPPORTED(vap, va_name) && vap->va_name != NULL && vnode_isdir(vp)) {
\t\textern const char *blade_translator_name(const char *);
\t\tconst char *shown = blade_translator_name(vap->va_name);
\t\tif (shown != vap->va_name) {
\t\t\tstrlcpy(vap->va_name, shown, strlen(vap->va_name) + 1);     /* always the shorter one */
\t\t}
\t}
''')],
    'providers/bsd__vfs__vfs_cache.c.o': [
        ('\t\t\tstr = vp->v_name;\n\n\t\t\tif (str == NULL','\t\t\textern const char *blade_translator_name(const char *);\n\t\t\tstr = blade_translator_name(vp->v_name);\n\n\t\t\tif (str == NULL')],
    'remaining/bsd__kern__kern_shutdown.c.o': [
        ('int\nreboot_kernel(int howto, char *message)\n','#include "darwin27/power_off.inc"\nint\nreboot_kernel(int howto, char *message)\n'),
        ('\t\tprintf("syncing disks... ");\n','\t\tprintf("syncing disks... ");\n\t\tblade_down_begin(howto);\n'),
        ('\t\tproc_shutdown(FALSE);\n','\t\tproc_shutdown(FALSE);\n\t\tblade_down_unmount();\n'),
        ('\thost_reboot(host_priv_self(), hostboot_option);\n','\tblade_down_off();\n\thost_reboot(host_priv_self(), hostboot_option);\n')],
    # AppKit creates this type in every app at the first scroll and aborts the app if it is refused. The type is made for
    # unprivileged apps (one per app, see kern_work_interval_create); the flag's meaning is in sys/work_interval.h.
    'remaining/bsd__kern__sys_work_interval.c.o': [
        ('\t\tif ((error = priv_check_cred(kauth_cred_get(), PRIV_WORK_INTERVAL, 0)) != 0) {\n',
         '''\t\tconst uint32_t blade_type = create_params.wicp_create_flags & WORK_INTERVAL_TYPE_MASK;
\t\tconst bool blade_open = blade_type == WORK_INTERVAL_TYPE_CA_CLIENT ||
\t\t    ((create_params.wicp_create_flags & WORK_INTERVAL_FLAG_UNRESTRICTED) &&
\t\t    (blade_type == WORK_INTERVAL_TYPE_DEFAULT || blade_type == WORK_INTERVAL_TYPE_COREAUDIO));
\t\tif (!blade_open && (error = priv_check_cred(kauth_cred_get(), PRIV_WORK_INTERVAL, 0)) != 0) {
''')],
    # Bit 0 of the console address means "physical". IOFramebuffer sets it, and IOBootFramebuffer then uses the address
    # as it is, so every pixel WindowServer drew landed one byte too far and opaque black showed as blue.
    'core/pe_init.o': [
        ('\t*info = PE_state.video;\n','\t*info = PE_state.video;\n\tinfo->v_baseAddr &= ~3UL;\n')],
    # A program started with the translator's slice is looked up by the place and fingerprint of Apple's own part (rootprobe/translator.c).
    'retry/bsd__kern__kern_proc.c.o': [
        ('static int\ncsops_internal(pid_t pid, int ops,','extern bool blade_translator_own(vnode_t text, off_t *offset, uint8_t *hash, uint8_t *kind);\nstatic int\ncsops_internal(pid_t pid, int ops,'),
        ('\t\ttoff = pt->p_textoff;\n\t\tproc_rele(pt);\n','\t\ttoff = pt->p_textoff;\n\t\t(void)blade_translator_own(pt->p_textvp, &toff, NULL, NULL);\n\t\tproc_rele(pt);\n'),
        ("""\t\terror = vn_getcdhash(tvp, toff, cdhash_info.hash, &cdhash_info.type);
\t\tproc_rele(pt);

\t\tif (error == 0) {
\t\t\terror = copyout(cdhash_info.hash,""","""\t\terror = blade_translator_own(tvp, &toff, cdhash_info.hash, &cdhash_info.type) ? 0 :
\t\t    vn_getcdhash(tvp, toff, cdhash_info.hash, &cdhash_info.type);
\t\tproc_rele(pt);

\t\tif (error == 0) {
\t\t\terror = copyout(cdhash_info.hash,"""),
        ("""\t\terror = vn_getcdhash(tvp, toff, cdhash_info.hash, &cdhash_info.type);
\t\tproc_rele(pt);

\t\tif (error == 0) {
\t\t\terror = copyout(&cdhash_info,""","""\t\terror = blade_translator_own(tvp, &toff, cdhash_info.hash, &cdhash_info.type) ? 0 :
\t\t    vn_getcdhash(tvp, toff, cdhash_info.hash, &cdhash_info.type);
\t\tproc_rele(pt);

\t\tif (error == 0) {
\t\t\terror = copyout(&cdhash_info,"""),
    ],
    'providers/bsd__dev__i386__systemcalls.c.o': [
        ('__attribute__((noreturn))\nvoid\nunix_syscall64(','#include "darwin27/trace.inc"\n__attribute__((noreturn))\nvoid\nunix_syscall64('),
        ('\terror = (*(callp->sy_call))((void *) p, vt, &(uthread->uu_rval[0]));\n',
         '\terror = (*(callp->sy_call))((void *) p, vt, &(uthread->uu_rval[0]));\n\tblade_trace(p, code, vt, error, (const uint32_t *)uthread->uu_rval);\n'),
        # Calls that wait (locks, conditions, semaphores) finish here instead.
        ('\t\tregs = saved_state64(find_user_regs(thread));\n\n\t\tcode = uthread->syscall_code;\n\t\tcallp = (code >= nsysent) ? &sysent[SYS_invalid] : &sysent[code];\n',
         '\t\tregs = saved_state64(find_user_regs(thread));\n\n\t\tcode = uthread->syscall_code;\n\t\tcallp = (code >= nsysent) ? &sysent[SYS_invalid] : &sysent[code];\n\t\tblade_trace(p, code, (const syscall_arg_t *)uthread->uu_arg, error, (const uint32_t *)uthread->uu_rval);\n')],
    'retry/bsd__kern__kern_exit.c.o': [
        ('\t\tetype = ut->uu_exception;\n\n\t\t/* Defualt','\t\tetype = ut->uu_exception;\n\t\tblade_crash_report(p, rv, etype, saved_code, subcode);\n\n\t\t/* Defualt'),
        ('void\nproc_prepareexit(proc_t p,','#include "darwin27/crash_report.inc"\nvoid\nproc_prepareexit(proc_t p,'),
        ('\ttask_t task = proc_task(p);\n\n\n\tif (p->p_crash_behavior != 0','\ttask_t task = proc_task(p);\n\n\tblade_exit_report(p, rv);\n\tif (p->p_crash_behavior != 0')],
    # No SMC here, so no IOWatchdog service. watchdogd then exits quietly if it sees a VMM and otherwise
    # crashes on purpose, which makes launchd panic. Only watchdogd is told there is one.
    'remaining/bsd__kern__hvg_sysctl.c.o': [
        ('\tvmm_present = !!vmm_present;\n','''\tvmm_present = !!vmm_present;
\tif (strcmp(proc_best_name(current_proc()), "watchdogd") == 0) {
\t\tvmm_present = 1;
\t}
'''),
        ('#include <stdbool.h>\n','#include <stdbool.h>\n#include <sys/proc.h>\n')],
    # 27's libsystem_darwin reads the second name and aborts the program when it is missing.
    'remaining/bsd__kern__lockdown_mode.c.o': [
        ('SYSCTL_INT(_security_mac, OID_AUTO, lockdown_mode_state, CTLFLAG_RD | CTLFLAG_LOCKED, &lockdown_mode_state, 0, "Lockdown Mode state");\n',
         'SYSCTL_INT(_security_mac, OID_AUTO, lockdown_mode_state, CTLFLAG_RD | CTLFLAG_LOCKED, &lockdown_mode_state, 0, "Lockdown Mode state");\nSYSCTL_INT(_security_mac, OID_AUTO, lockdown_mode_state_public, CTLFLAG_RD | CTLFLAG_LOCKED, &lockdown_mode_state, 0, "Lockdown Mode state");\n')],
    # 27.3.1 keeps the Intel library cache in the Rosetta part (rootprobe/translator.c gives it to dyld from there). The kernel maps
    # a cache only from the folders of this list; Rosetta's is as protected as the OS part's: same volume, root's and restricted.
    'remaining-retry/bsd__vm__vm_unix.c.o': [
        ('\t"/System/Cryptexes/OS/System/Library/dyld",\n',
         '\t"/System/Cryptexes/OS/System/Library/dyld",\n\t"/System/Volumes/Preboot/Cryptexes/Rosetta/System/Library/dyld",\n')],
    # Translated programs (hao) ask for shared memory in Apple's 16 KB pages; ours came in 4 KB pages and a map past the end is EINVAL.
    # init_featureflags: 27.2.1's 31872 bytes fit by luck (32768 both ways), 27.3.1's 33024 do not (36864 / 49152). Whole 16 KB are kept.
    'retry/bsd__kern__posix_shm.c.o': [
        ('\ttotal_size = vm_map_round_page(length, vm_map_page_mask(user_map));\n',
         '\ttotal_size = vm_map_round_page(length, BLADE_PSHM_MASK);\n'),
        ('\tpinfo->pshm_length = total_size;\n',
         '\tpinfo->pshm_length = vm_map_round_page(length, vm_map_page_mask(user_map));     /* what fstat says stays */\n'),
        ('\tpshm_size = vm_map_round_page((vm_map_size_t)pinfo->pshm_length, vm_map_page_mask(user_map));\n',
         '\tpshm_size = vm_map_round_page((vm_map_size_t)pinfo->pshm_length, BLADE_PSHM_MASK);\n'),
        ('int\npshm_truncate(\n',
         '#define BLADE_PSHM_MASK ((vm_map_offset_t)0x3fff)\nint\npshm_truncate(\n'),
    ],
    'extra/kern_exec.o': [
        ('static int execargs_free(struct image_params *imgp);\n','static int execargs_free(struct image_params *imgp);\nstatic void blade_refuse_rest(bool replaces);\n'),
        ('\tassert(spawn_no_exec || exec_failure_reason == NULL);\n\treturn error;\n','\tassert(spawn_no_exec || exec_failure_reason == NULL);\n\tblade_refuse_rest(!spawn_no_exec);\n\treturn error;\n'),
        ('__attribute__((noinline))\nstatic int\nexec_extract_strings(','#include "darwin27/log_env.inc"\n#include "darwin27/spotlight_env.inc"\n__attribute__((noinline))\nstatic int\nexec_extract_strings('),
        ('\timgp->ip_endargv = imgp->ip_strendp;\n\timgp->ip_envc = 0;\n','''	imgp->ip_endargv = imgp->ip_strendp;
	imgp->ip_envc = 0;
	blade_setup_files(imgp);
	if (blade_skip_wanted(imgp)) {
		blade_refuse();
		error = EPERM;
		goto bad;
	}
	const char *blade_add = blade_spot_wanted(imgp->ip_strings) && blade_spot_file(BLADE_SPOT_FILE) ? BLADE_SPOT_ENV :
	    blade_audio_wanted(imgp->ip_strings) && blade_spot_file(BLADE_AUDIO_FILE) ? BLADE_AUDIO_ENV :
	    blade_safari_wanted(imgp->ip_strings) && blade_spot_file(BLADE_SAFARI_FILE) ? BLADE_SAFARI_ENV : NULL;
	if (blade_add != NULL && imgp->ip_argspace > 256) {
		error = exec_add_user_string(imgp, CAST_USER_ADDR_T(blade_add), UIO_SYSSPACE, TRUE);
		if (error) {
			goto bad;
		}
		imgp->ip_argspace -= new_ptr_size;
		imgp->ip_envc++;
	}
	if (blade_log_wanted(imgp) && imgp->ip_argspace > 256) {
		error = exec_add_user_string(imgp, CAST_USER_ADDR_T("OS_ACTIVITY_DT_MODE=YES"), UIO_SYSSPACE, TRUE);
		if (error) {
			goto bad;
		}
		imgp->ip_argspace -= new_ptr_size;
		imgp->ip_envc++;
	}
'''),
        # With the signature check switched off (our boot setting) AMFI marks every program as one of Apple's, and Apple's own get the strictest level: a program from elsewhere was
        # ended for mapping at an address it had just freed, for freeing memory twice, or for a wrong port number (tests/other_programs.c), all of which a Mac allows it. Apple's
        # programs carry a platform number in their signature, others never do. Everything else about the mark stays as it was.
        ("""	if (load_result->platform_binary) {
		task_set_platform_restrictions_version(task, 3);
		return KERN_SUCCESS;
	}
""","""	if (load_result->platform_binary) {
		struct cs_blob *blade_blob = csvnode_get_blob(imgp->ip_vp, imgp->ip_arch_offset);
		if (blade_blob == NULL || blade_blob->csb_cd == NULL || blade_blob->csb_cd->platform != 0) {
			task_set_platform_restrictions_version(task, 3);
			return KERN_SUCCESS;
		}
		task_set_platform_restrictions_version(task, 0);
	}
"""),
        ('int\nposix_spawn(proc_t ap,','#include "darwin27/spawn_attributes.inc"\nint\nposix_spawn(proc_t ap,'),
        # single-jit (Safari's page processes) allows one area for code made at run time. In a translated program the translator has it, so
        # Safari's JavaScript ran 17 times slower. Only programs started from the translator's slice (1 GiB into the file) are let off.
        ('#define SINGLE_JIT_ENTITLEMENT "com.apple.security.cs.single-jit"\n',
         '#define SINGLE_JIT_ENTITLEMENT "com.apple.security.cs.single-jit"\n'
         '#define BLADE_TRANSLATED(p) ((p)->p_textoff == (off_t)0x40000000)\n'
         '#define vm_map_single_jit(map) do { if (!BLADE_TRANSLATED(p)) { (vm_map_single_jit)(map); } } while (0)\n'),
        # The translator from the EFI (rootprobe/translator.c), only with blade-translator=1.
        ('struct execsw {\n','extern void blade_translator_start(void);\nextern void blade_translator_begin(struct image_params *imgp);\nextern int blade_translator_end(struct image_params *imgp);\nstruct execsw {\n'),
        ('encapsulated_binary:\n\t/* Limit','\tblade_translator_begin(imgp);\n\nencapsulated_binary:\n\t/* Limit'),
        ('static int\nexec_mach_imgact(struct image_params *imgp)\n','extern int blade_translator_end(struct image_params *imgp);\nstatic int\nexec_mach_imgact(struct image_params *imgp)\n'),
        ('\tassert(imgp->ip_free_map == NULL);\n\n\t/*\n\t * ERROR RECOVERY\n','''\tassert(imgp->ip_free_map == NULL);

\tif ((error = blade_translator_end(imgp)) != 0) {
\t\timgp->ip_free_map = map;
\t\tmap = VM_MAP_NULL;
\t\texec_failure_reason = os_reason_create(OS_REASON_EXEC, EXEC_EXIT_REASON_BAD_MACHO);
\t\tgoto badtoolate;
\t}

\t/*
\t * ERROR RECOVERY
'''),
        ('void\nload_init_program(proc_t p)\n{\n','extern void blade_translator_start(void);\nextern void blade_ahead_start(void);\nvoid\nload_init_program(proc_t p)\n{\n\tblade_translator_start();\n#ifdef BLADE_DESKTOP_REPORT\n\tblade_ahead_start();\n#endif\n'),
        ('\t\t\timgp->ip_px_sa = &px_sa;\n','''\t\t\tif (px_args.attr_size == BLADE_SPAWNATTR_27_SIZE &&
\t\t\t    (error = blade_spawnattr_27(px_args.attrp, &px_sa)) != 0) {
\t\t\t\tgoto bad;
\t\t\t}

\t\t\timgp->ip_px_sa = &px_sa;
''')],
    # Surface: our kernel cannot sleep and wake yet, and the firmware restarts the machine when it is asked to sleep. macOS 27
    # went dark about 30 s after start, with or without WindowServer, then the Surface restarted (2026-12-21): refuse system
    # sleep and say so on screen. blade-sleep=1 allows it again.
    # macOS 27's calls in slots that were empty before (rootprobe/darwin27/new_calls.inc).
    'remaining/bsd__kern__subr_xxx.c.o': [
        ('nosys(__unused struct proc *p, __unused struct nosys_args *args, __unused int32_t *retval)\n{\n',
         'nosys(struct proc *p, __unused struct nosys_args *args, int32_t *retval)\n{\n\tint blade_error = 0;\n\tif (blade_new_call(p, retval, &blade_error)) {\n\t\treturn blade_error;\n\t}\n'),
        ('#include <kern/debug.h>\n','#include <kern/debug.h>\n#include "darwin27/new_calls.inc"\n')],
    # The kernel holds the device tree "busy" until kernelmanagerd has looked through macOS's add-on drivers: probe.inc may have let go before.
    'kernel-cpp/IOService.o': [
        ('\tstartDeferredMatches();\n\tgetServiceRoot()->adjustBusy(-1);\n',
         '\tstartDeferredMatches();\n\tif (OSCompareAndSwap(0, 1, &blade_tree_free)) {\n\t\tgetServiceRoot()->adjustBusy(-1);\n\t}\n'),
        ('void\nIOService::iokitDaemonLaunched(void)\n','extern "C" UInt32 blade_tree_free;\nvoid\nIOService::iokitDaemonLaunched(void)\n')],
    # Decimal numbers from programs (rootprobe/whole_number.h).
    'platform/libkern__c++__OSSerializeBinary.cpp.o': [
        ('\t\t\t\to = OSNumber::withDouble(value.fpValue);\n','\t\t\t\to = OSNumber::withNumber((unsigned long long) blade_whole_number(value.value), 64);\n'),
        ('\t\t\t\to = OSNumber::withFloat((float) value.fpValue);\n','\t\t\t\to = OSNumber::withNumber((unsigned long long) blade_whole_number(value.value), 64);\n'),
        ('OSObject *\nOSUnserializeBinary(const char *buffer, size_t bufferSize, OSString **errorString)\n','#include "whole_number.h"\nOSObject *\nOSUnserializeBinary(const char *buffer, size_t bufferSize, OSString **errorString)\n')],
    'kernel-cpp/iokit__Kernel__IOPMrootDomain.cpp.o': [
        ('''IOPMrootDomain::checkSystemSleepAllowed( IOOptionBits options,
    uint32_t     sleepReason )
{
	uint32_t err = 0;
''','''IOPMrootDomain::checkSystemSleepAllowed( IOOptionBits options,
    uint32_t     sleepReason )
{
	uint32_t err = 0;
#ifdef BLADE_SURFACE
	{
		uint32_t blade_sleep = 0;
		if (!PE_parse_boot_argn("blade-sleep", &blade_sleep, sizeof(blade_sleep)) || !blade_sleep) {
			if (options) {
				IOLog("Blade Native 27: system sleep refused (reason %u)\\n", sleepReason);
			}
			return false;
		}
	}
#endif
'''),
        # The screen's sleep reaches the backlight, and it goes dark only once input has been seen to reach the wrangler since the start:
        # a screen nobody can wake would be worse than one that stays lit.
        ('''	displayPowerState = params->stateNumber;
''','''	displayPowerState = params->stateNumber;
#ifdef BLADE_SURFACE
	if (messageType == kIOMessageDeviceHasPoweredOn && displayPowerState == kWranglerPowerStateMax) {
		if (!blade_lid_closed) {        // a program can wake the screen under a closed lid: no light for that
			blade_screen_power(true);
		}
	} else if (messageType == kIOMessageDeviceWillPowerOff && displayPowerState <= kWranglerPowerStateSleep) {
		if (blade_input_seen) {
			blade_screen_power(false);
		} else {
			IOLog("Blade Native 27: screen left lit, no input has been seen since the start\\n");
		}
	}
#endif
'''),
        ('''IOPMrootDomain::requestUserActive(IOService *device, const char *reason)
{
#if DISPLAY_WRANGLER_PRESENT
''','''IOPMrootDomain::requestUserActive(IOService *device, const char *reason)
{
#ifdef BLADE_SURFACE
	{       // from every key press, trackpad and touch report: twice a second is enough
		static uint64_t blade_last, blade_closed_at;
		uint64_t now, ns;

		// The lid (lid/kext/BladeLid.cpp). Closed: the light goes at once, and macOS is asked to let the screen sleep as "pmset displaysleepnow"
		// does; something that keeps the screen on (a film) can refuse that, the light stays out all the same.
		if (reason && !strcmp(reason, "blade-lid-closed")) {
			if (!blade_input_seen) {
				IOLog("Blade Native 27: lid closed, screen left lit, no input has been seen since the start\\n");
				return;
			}
			clock_get_uptime(&blade_closed_at);
			blade_lid_closed = true;
			blade_screen_power(false);
			OSSharedPtr<OSDictionary> idle = OSDictionary::withCapacity(1);
			if (wrangler && idle) {
				idle->setObject(kIORequestWranglerIdleKey, kOSBooleanTrue);
				wrangler->setProperties(idle.get());
			}
			return;
		}
		if (reason && !strcmp(reason, "blade-lid-open")) {
			blade_lid_closed = false;
			blade_screen_power(true);
			blade_last = 0;
		} else if (blade_lid_closed) {
			// A finger on the glass is the lid's other half. A key or the trackpad a while after closing: the lid is not closed, whatever it says.
			clock_get_uptime(&now);
			absolutetime_to_nanoseconds(now - blade_closed_at, &ns);
			if (!reason || !strcmp(reason, "touch") || ns < 3000000000ULL) {
				return;
			}
			IOLog("Blade Native 27: input under a closed lid (%s): light on\\n", reason);
			blade_lid_closed = false;
			blade_screen_power(true);
			blade_last = 0;
		}
		clock_get_uptime(&now);
		absolutetime_to_nanoseconds(now - blade_last, &ns);
		if (blade_input_seen && ns < 500000000ULL) {
			return;
		}
		if (!blade_input_seen) {
			IOLog("Blade Native 27: input reaches the screen's power (%s)\\n", reason ? reason : "?");
		}
		blade_last = now;
		blade_input_seen = true;
	}
#endif
#if DISPLAY_WRANGLER_PRESENT
'''),
        ('''IOReturn
IOPMrootDomain::displayWranglerNotification(''','''#ifdef BLADE_SURFACE
extern "C" void blade_screen_power(bool on);    // rootprobe/backlight.inc
extern "C" unsigned int blade_lid_shut;         // the same, screen_dark.inc reads it
#define blade_lid_closed blade_lid_shut
static bool blade_input_seen;
#endif
IOReturn
IOPMrootDomain::displayWranglerNotification(''')],
    'remaining/security__mac_file.c.o': [
        ('int\nmac_file_check_mmap(struct ucred *cred, struct fileglob *fg, int prot,','#include "darwin27/safari_gpu.inc"\n#include "darwin27/ready_map.inc"\nint\nmac_file_check_mmap(struct ucred *cred, struct fileglob *fg, int prot,'),
        ('\tMAC_CHECK(file_check_mmap, cred, fg, NULL, prot, flags, offset, &maxp);\n',
         '\tif (blade_ready_refused(cred, fg, prot)) {\n\t\treturn EACCES;\n\t}\n'
         '\tMAC_CHECK(file_check_mmap, cred, fg, NULL, prot, flags, offset, &maxp);\n\terror = blade_driver_map(fg, prot, error);\n')],
    'remaining/security__mac_iokit.c.o': [
        ('int\nmac_iokit_check_open_service(','#include "darwin27/iokit_deny.inc"\nextern int blade_driver_open(void *service, int error);     /* safari_gpu.inc */\nint\nmac_iokit_check_open_service('),
        ('\tMAC_CHECK(iokit_check_open_service, cred, service, user_client_type);\n',
         '\tMAC_CHECK(iokit_check_open_service, cred, service, user_client_type);\n\terror = blade_driver_open(service, error);\n\tblade_iokit_refused("iokit-open-service", user_client_type, error);\n'),
        ('\tMAC_CHECK(iokit_check_open, cred, user_client, user_client_type);\n',
         '\tMAC_CHECK(iokit_check_open, cred, user_client, user_client_type);\n\tblade_iokit_refused("iokit-open", user_client_type, error);\n')],
    'providers/security__mac_vfs.c.o': [
        ('void\nmac_vnode_notify_rename_swap(','#include "darwin27/rename_swap.inc"\nvoid\nmac_vnode_notify_rename_swap(')],
    'remaining-retry/bsd__vfs__vfs_syscalls.c.o': [
        ('''\t    tdvp, &tvp, &tond->ni_cnd, tvap,
\t    flags, ctx);

\tif (locked_vp) {''','''\t    tdvp, &tvp, &tond->ni_cnd, tvap,
\t    flags, ctx);

\tif (ISSET(flags, VFS_RENAME_SWAP)) {
\t\textern void mac_vnode_notify_end_rename_swap(vfs_context_t, struct vnode *, struct vnode *);
\t\tmac_vnode_notify_end_rename_swap(ctx, fvp, tvp);
\t}

\tif (locked_vp) {''')],
}


def darwin27_unit(folder,build,objects,name):
    """One kernel source with the small changes macOS 27's programs or the 25G342 kexts need."""
    args,source = recipe(build,build/name)
    source = Path(source).resolve()
    text = source.read_text()
    for old,new in DARWIN27_UNITS[name]:
        text = replace_once(text,old,new)
    local = folder/source.name
    require(not local.exists())
    local.write_text(text)
    obj = local.with_suffix('.o')
    subprocess.run([*args,'-I'+str(source.parent),'-Irootprobe','-I'+str(folder),'-include',folder/'root_identity.h',*APPLE,*NO_SSE,'-c',local,'-o',obj],check=True)
    for variable in (False,True):
        require(records(obj,True,variable)==records(objects/name,True,variable))
    return obj


def nvram_object(folder,build,objects):
    """Publish the kernel's RAM-only NVRAM object from the /options node.

    AppleSystemPolicy waits for it without a timeout on the thread that delivers
    the IOBSD resource, which disks need before partitions are read. Apple's
    AppleEFIRuntime normally provides it, but that driver writes firmware
    variables and is deliberately absent. Without a controller nothing is saved.
    """
    source = Path('src/xnu/iokit/Kernel/IOStartIOKit.cpp').resolve()
    text = source.read_text()
    text = replace_once(text,'#include <sys/time.h>\n','#include <sys/time.h>\n#include <IOKit/IONVRAM.h>\n#include "blade_clock.inc"\n#include "blade_usb.inc"\n#include "blade_trackpad.inc"\n')
    # Only ARM calls configureDefaults(), which creates the object.
    text = replace_once(text,'\tbool ok = gRootNub->startIOServiceMatching();',
                        '''	// An empty V3 variable store in RAM; IODTNVRAM parses it like boot.efi's copy.
	const uint32_t bank = 0x2000, one = 1, zero = 0;
	uint8_t * store = (uint8_t *) IOMallocData(bank);
	const uint32_t header[6] = {'NVV3', bank, 1, 0x0001005a, 0, bank - sizeof(header)};
	memset(store, 0xff, bank);
	memcpy(store, header, sizeof(header));
	IORegistryEntry * chosen = IORegistryEntry::fromPath("/chosen", gIODTPlane);
	if (!chosen) {
		panic("Blade Native 27: no chosen node");
	}
	chosen->setProperty("nvram-bank-size", (void *) &bank, sizeof(bank));
	chosen->setProperty("nvram-bank-count", (void *) &one, sizeof(one));
	chosen->setProperty("nvram-current-bank", (void *) &zero, sizeof(zero));
	chosen->setProperty("nvram-raw", (void *) &zero, sizeof(zero));
	chosen->setProperty("nvram-proxy-data", store, bank);
	chosen->release();
	IOFreeData(store, bank);
	gRootNub->createNVRAM();
	blade_usb_ports();
	blade_trackpad();
	bool ok = gRootNub->startIOServiceMatching();''')
    text = replace_once(text,'\t\tpanic("Failed to start IOService matching");\n\t}\n',
                        '''		panic("Failed to start IOService matching");
	}
	IORegistryEntry * options = IORegistryEntry::fromPath("/options", gIODTPlane);
	IODTNVRAM * nvram = OSDynamicCast(IODTNVRAM, options);
	if (!nvram) {
		panic("Blade Native 27: no NVRAM object");
	}
	nvram->registerService();
	nvram->release();
	IOService::publishResource("IONVRAM");
	blade_publish_clock(gRootNub);
''')
    local = folder/source.name
    local.write_text(text)
    obj = local.with_suffix('.o')
    # The clock adds one class: IOService's layout plus IORTC's reserved pointer.
    types = folder/'typed_clock.h'
    site = '    SITE(IOExclaveProxy,"121111121222121211");\n'
    types.write_text(replace_once(Path('tools/typed_cpp.h').read_text(),site,
                                  site+site.replace('IOExclaveProxy','BladeRTC')))
    compile_unit(build/'core/IOStartIOKit.json',source,local,obj,
                 ['-Irootprobe','-include',types,'-include',folder/'root_identity.h','-fno-c++-static-destructors','-fapple-kext',
                  '-mllvm','-disable-atexit-based-global-dtor-lowering'])  # as tools/kernel_cpp.py
    reference = objects/'extra/IOStartIOKit.o'
    (added,), = [set(records(obj,True))-set(records(reference,True))]
    require('BladeRTC' in added)
    require({k:v for k,v in records(obj,True).items() if k!=added}==records(reference,True))
    require(records(obj,True,True)==records(reference,True,True))
    return obj


def null_name_object(folder,build,objects):
    """AppleImage4 asks /options for a property with no Intel name (a null pointer)."""
    name = 'kernel-cpp/iokit__Kernel__IONVRAM.cpp.o'
    args,source = recipe(build,build/name)
    source = Path(source).resolve()
    text = source.read_text()
    head = 'IODTNVRAM::copyProperty(const char *aKey) const\n{\n'
    local = folder/source.name
    local.write_text(replace_once(text,head,head+'\tif (!aKey) {\n\t\treturn nullptr;\n\t}\n'))
    obj = local.with_suffix('.o')
    subprocess.run([*args,'-I'+str(source.parent),*APPLE,*NO_SSE,'-c',local,'-o',obj],check=True)
    for variable in (False,True):
        require(records(obj,True,variable)==records(objects/name,True,variable))
    return obj


def lockdown_object(folder,build,objects):
    """Finish CPU registration before the kernel makes its CPU tables read-only.

    processor_init() writes SECURITY_READ_ONLY_LATE data. AppleACPICPU calls it
    from an IOKit thread, which otherwise races machine_lockdown().
    """
    source = Path('src/xnu/osfmk/i386/machine_routines.c')
    text = source.read_text()
    text = replace_once(text,'static int max_cpus_initialized = 0;',
                        'static int max_cpus_initialized = 0;\nstatic bool blade_cpus_started = false;')
    text = replace_once(text,'\t\tml_cpu_init_completed();\n\t} else {','''		ml_cpu_init_completed();
		lck_mtx_lock(&max_cpus_lock);
		blade_cpus_started = true;
		thread_wakeup((event_t)&blade_cpus_started);
		lck_mtx_unlock(&max_cpus_lock);
	} else {''')
    text = replace_once(text,'\tx86_64_protect_data_const();\n','''	uint64_t deadline;
	clock_interval_to_deadline(30, NSEC_PER_SEC, &deadline);
	lck_mtx_lock(&max_cpus_lock);
	while (!blade_cpus_started) {
		if (lck_mtx_sleep_deadline(&max_cpus_lock, LCK_SLEEP_DEFAULT, &blade_cpus_started,
		    THREAD_UNINT, deadline) == THREAD_TIMED_OUT && !blade_cpus_started) {
			panic("Blade Native 27: CPU start timeout");
		}
	}
	lck_mtx_unlock(&max_cpus_lock);
	x86_64_protect_data_const();
''')
    local = folder/source.name
    local.write_text(text)
    obj = local.with_suffix('.o')
    cc = json.loads((build/'entry/flags.json').read_text())
    subprocess.run([*cc,'-include','meta_features.h','-std=gnu17','-I'+str(source.parent.resolve()),
                    *APPLE,*NO_SSE,'-c',local,'-o',obj],check=True)
    reference = objects/'intel/machine_routines.o'
    for variable in (False,True):
        require(records(obj,True,variable)==records(reference,True,variable))
    return obj


def trap_object(folder,build,objects):
    """Old-style SSE instructions on addresses that are no multiple of 16 are carried out by the kernel (rootprobe/sse)."""
    source = Path('src/xnu/osfmk/i386/trap.c')
    text = replace_once(source.read_text(),'void\nuser_trap(\n','#include "sse/blade_sse.inc"\n\nvoid\nuser_trap(\n')
    text = replace_once(text,"""		exc = EXC_BAD_ACCESS;
		code = EXC_I386_GPFLT;
		subcode = err;
""","""		if (err == 0 && is_saved_state64(saved_state) && blade_sse(thread, saved_state64(saved_state))) {
			break;          /* carried out: go on behind it */
		}
		exc = EXC_BAD_ACCESS;
		code = EXC_I386_GPFLT;
		subcode = err;
""")
    local = folder/source.name
    local.write_text(text)
    obj = local.with_suffix('.o')
    cc = json.loads((build/'entry/flags.json').read_text())
    subprocess.run([*cc,'-include','meta_features.h','-std=gnu17','-Irootprobe','-I'+str(source.parent.resolve()),
                    *APPLE,*NO_SSE,'-c',local,'-o',obj],check=True)
    for variable in (False,True):
        require(records(obj,True,variable)==records(objects/'intel/trap.o',True,variable))
    return obj


def acpi_archive(folder,build,objects,report,surface=False):
    source = Path('src/xnu/osfmk/i386/AT386/model_dep.c')
    original = source.read_text()
    begin = original.index('\nefi_init(void)\n{')+len('\nefi_init(void)\n')
    end = original.index('\n}',begin)+2
    patched = folder/'model_dep.c'
    patched.write_text(original[:begin]+'#include "efi_init.inc"'+original[end:])
    obj = patched.with_suffix('.o')
    cc = json.loads((build/'entry/flags.json').read_text())
    subprocess.run([*cc,'-include','meta_features.h','-std=gnu17',
                    '-Irootprobe','-I'+str(source.parent.resolve()),*APPLE,*NO_SSE,'-c',patched,'-o',obj],check=True)
    reference = objects/'intel/model_dep.o'
    for variable in (False,True):
        require(records(obj,True,variable)==records(reference,True,variable))
    def exports(path):
        return sorted(subprocess.check_output(['llvm-nm','-gj','--defined-only',path],text=True).splitlines())
    require(exports(obj)==exports(reference))
    def imports(path):
        return set(subprocess.check_output(['llvm-nm','-uj',path],text=True).splitlines())
    require(imports(reference)-imports(obj)=={'_pmap_map_bd'} and not imports(obj)-imports(reference))
    original_archive = archive(build,surface)
    result = folder/'intel-acpi.a'
    result.write_bytes(original_archive.read_bytes())
    compiled = [objects/name for name in report if name.startswith('intel/') and
                name not in ('intel/model_dep.o','intel/machine_routines.o','intel/trap.o')]
    compiled.append(lockdown_object(folder,build,objects))
    compiled.append(trap_object(folder,build,objects))
    if surface:
        # kernel_flags rebuilt cpuid.o from the Blade-only patch 0003 (model 0x8D). Use the same command on the
        # Surface copy (patch 0005, adds 0x8C), or the Surface stops at "Unsupported CPU" (seen 2026-12-21).
        blade = objects/'intel/cpuid.o'
        require(blade in compiled)
        surface_cpuid = folder/'cpuid-surface.o'
        cc = json.loads((build/'entry/flags.json').read_text())
        subprocess.run([*cc,'-include','meta_features.h','-std=gnu17','-Isrc/xnu/osfmk/i386',*APPLE,*NO_SSE,
                        '-c',build/'surface-cpu/cpuid.c','-o',surface_cpuid],check=True)
        def defined(path):
            return sorted(subprocess.check_output(['llvm-nm','-gj','--defined-only',path],text=True).splitlines())
        require(defined(surface_cpuid)==defined(blade))
        for variable in (False,True):
            require(records(surface_cpuid,True,variable)==records(blade,True,variable))
        require(b'$0xac,' in subprocess.check_output(['llvm-objdump','-d',surface_cpuid]))
        named = folder/'cpuid.o'
        named.write_bytes(surface_cpuid.read_bytes())
        compiled[compiled.index(blade)] = named
    subprocess.run(['llvm-ar','rcsD',result,*compiled,obj],check=True)
    got = subprocess.check_output(['llvm-ar','p',result,'model_dep.o'])
    want = obj.read_bytes()
    require(got == want or (got.startswith(want) and len(got) - len(want) < 8 and set(got[len(want):]) <= {10}))
    require(subprocess.check_output(['llvm-ar','t',result])==
            subprocess.check_output(['llvm-ar','t',original_archive]))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image',type=Path,help='Existing private grouped GPT image in build/')
    parser.add_argument('--vm-disk',action='store_true',
                        help="accept QEMU's USB disk; the result is for the VM only and must never be staged")
    parser.add_argument('--launchd',action='store_true',help='with --vm-disk or --laptop: do not stop after the mount, start launchd')
    parser.add_argument('--laptop',action='store_true',
                        help="with --launchd: for the Blade. Bound to the Micron's partition; no test account")
    parser.add_argument('--desktop',action='store_true',help='with --launchd: add the screen and desktop drivers ')
    parser.add_argument('--surface',action='store_true',help='with --laptop --desktop: for the Surface Laptop Studio installer stick')
    parser.add_argument('--internal',type=Path,help="with --surface: macOS 27 on the Surface's internal drive, from the stick installer's result.txt")
    parser.add_argument('--override-binding',type=Path,help='with --surface --internal: JSON file overriding volume/group/partition/container/start_lba/part_sectors/system_version_plist (for 26C91 upgrades)')
    parser.add_argument('--recovery',action='store_true',help="with --surface: Apple's macOS 26 Recovery (HFS+) on the stick as the system")
    options = parser.parse_args()
    if options.recovery and not options.surface:
        parser.error('--recovery needs --surface')
    if options.surface and not (options.laptop and options.desktop):
        parser.error('--surface needs --laptop --desktop')
    if options.desktop and not options.launchd:
        parser.error('--desktop needs --launchd')
    if options.vm_disk and options.laptop or options.launchd!=(options.launchd and (options.vm_disk or options.laptop)) or \
            options.laptop and not options.launchd:
        parser.error('--launchd needs exactly one of --vm-disk and --laptop')
    os.umask(0o077)
    build = Path('build').resolve()
    image = options.image.resolve(strict=True)
    group_override = None
    if options.override_binding:
        ov = json.loads(options.override_binding.read_text())
        volume = str(uuid.UUID(ov['volume'])).upper()
        partition = str(uuid.UUID(ov['partition'])).upper()
        container = uuid.UUID(ov['container']).bytes
        group_override = str(uuid.UUID(ov['group'])).upper()
        marker = Path(ov['system_version_plist']).read_bytes()
        ver = plistlib.loads(marker)
        require(ver['ProductBuildVersion'] == ov['build'] and ov['build'] in ('26B131', '26C91'))
        require(volume != partition)
        start_lba = int(ov['start_lba'])
        part_sectors = int(ov['part_sectors'])
        firmware_binding = '\n'.join([
            '#define BLADE_SYSTEM 1',
            f'#define ROOT_START {start_lba}ULL',
            f'#define ROOT_SECTORS {part_sectors}ULL',
            f'#define ROOT_VOLUME "{volume}"',
            f'#define ROOT_PARTITION "{partition}"',
            'static const unsigned char ' + id_array(partition) + ';',
            '#define BLADE_WRITABLE_ROOT 1',
            '#define BLADE_INTERNAL_ROOT 1',
            f'#define PART_SECTORS {part_sectors}ULL',
            'static const unsigned char container_id[]={' + ','.join(map(str, container)) + '};',
            ''
        ])
    elif options.recovery:
        volume,partition,marker,firmware_binding = recovery_binding()
    else:
        volume,partition,marker,firmware_binding = bound_image(image)
    if options.internal and not options.override_binding:
        require(options.surface and not options.recovery)
        if '#define BLADE_INTERNAL_ROOT 1' in firmware_binding:
            fields=dict(line.split('=',1) for line in options.internal.read_text().split() if '=' in line)
            require(fields.get('result')=='ok')
            partition=str(uuid.UUID(fields['partition_uuid'])).upper()
            require(f'"{partition}"' in firmware_binding)
        else:
            firmware_binding,partition = internal_binding(firmware_binding,partition,image,options.internal)
    elif options.laptop and not options.recovery and not options.override_binding:
        bound = surface_stage.ROOT_UUID if options.surface else ROOT_UUID
        firmware_binding = replace_once(firmware_binding,partition,bound)
        firmware_binding = replace_once(firmware_binding,id_array(partition),id_array(bound))
        partition = bound
    folder = Path(tempfile.mkdtemp(prefix='vm-only-root-mount-' if options.vm_disk else 'surface-mount-' if options.surface else 'root-mount-',dir=build))
    print(folder,flush=True)
    objects,report = rebuilt(build)
    group_id = group_override or json.loads((image.parent/'system.json').read_text())['members']['Data']['group']
    io_object,bsd_object,vfs_object = root_objects(folder,build,volume,partition,marker,options.vm_disk,options.launchd,options.desktop,
                                                  group_id,options.surface,options.recovery,bool(options.internal))
    members = link_order(build,link_inputs(build,build/'iig-research'))
    members[members.index(build/'rootprobe/IOKitBSDInit.o')] = io_object
    members[members.index(build/'core/bsd_init.o')] = bsd_object
    members[members.index(build/'extra/vfs_subr.o')] = vfs_object
    members[members.index(build/'extra/IOStartIOKit.o')] = nvram_object(folder,build,objects)
    members[members.index(build/'kernel-cpp/iokit__Kernel__IONVRAM.cpp.o')] = null_name_object(folder,build,objects)
    for name in report:
        if not name.startswith('intel/') and name not in ('kernel-cpp/iokit__Kernel__IONVRAM.cpp.o','core/bsd_init.o','extra/IOStartIOKit.o','extra/vfs_subr.o'):
            members[members.index(build/name)] = objects/name
    if options.launchd:
        members[members.index(objects/'core/ubc_subr.o')] = signature_object(folder,build,objects)
        if options.vm_disk:
            (folder/'vm_account.h').write_text(vm_account.header())
        if options.desktop and options.laptop:
            members.append(gpu_payload.build(folder,options.surface))
        for name in DARWIN27_UNITS:
            members[members.index(objects/name)] = darwin27_unit(folder,build,objects,name)
        members.append(folder/'darwin27.o')
        compile_unit(build/'core/ubc_subr.json',Path('src/xnu/bsd/kern/ubc_subr.c').resolve(),
                     Path('rootprobe/darwin27/darwin27.c').resolve(),members[-1])
        args,source = recipe(build,build/'retry/bsd__vfs__kpi_vfs.c.o')
        members += [folder/'translator.o',translator_files.build(folder)]
        subprocess.run([*args,'-I'+str(Path(source).resolve().parent),'-Irootprobe',*APPLE,*NO_SSE,'-c','rootprobe/translator.c','-o',folder/'translator.o'],check=True)
        for name in ('sha_ni.c','sha_save.S'):
            subprocess.run(['clang','-target','x86_64-apple-macos26','-mkernel','-mno-red-zone','-ffreestanding','-fno-builtin','-O2','-Wall','-Werror',
                            '-msha','-msse4.1','-mno-avx','-c','rootprobe/sha/'+name,'-o',folder/(name+'.o')],check=True)
            members.append(folder/(name+'.o'))
        members.append(folder/'sse.o')
        (folder/'sse.S').write_text(sse_thunks.assembly(True))
        subprocess.run(['clang','--target=x86_64-apple-macos26','-c',folder/'sse.S','-o',members[-1]],check=True)
        members.append(folder/'threads.o')
        compile_unit(build/'core/thread.json',Path('src/xnu/osfmk/kern/thread.c').resolve(),
                     Path('rootprobe/darwin27/threads.c').resolve(),members[-1],['-include',folder/'root_identity.h'])
    intel = acpi_archive(folder,build,objects,report,options.surface)
    if options.surface:
        surface_marks(folder,build,members)
    aliases,sets = generate(folder)
    kernel = folder/'kernel.mount-probe'
    with (folder/'link.log').open('w') as log:
        subprocess.run([ld,*flags,'-alias_list',aliases,'-sectcreate','__LINKINFO','__symbolsets',sets,
                        '-segprot','__LINKINFO','r--','r--','-map',folder/'kernel.map','-o',kernel,
                        '-force_load',intel,*members],stderr=log,check=True)
    meta = inspect(str(kernel))
    require((meta['arch'],meta['filetype'])==('x86_64',2))
    require(not subprocess.check_output(['llvm-nm','-uj',kernel]).strip())
    (folder/'kernel.json').write_text(json.dumps(meta,indent=2)+'\n')
    # Apple's Recovery builds its writable Data area with mount_tmpfs (rc.temporaryDataVolume), so it needs tmpfs.kext.
    # The Surface's internal 2 TB drive (WD 15b7:5015): Apple's NVMe driver, so Recovery's installer can see it (owner chose
    # to erase it for macOS 27, 2026-12-21). The firmware still parks it before the handoff; the driver resets it. Blade
    # builds never get it (the Arch NVMe stays invisible to macOS there).
    providers = (*DESKTOP_PROVIDERS,*(('tmpfs',) if options.recovery else ()),*(('IONVMeFamily',*SURFACE_DISKS,*(() if options.recovery else (*SURFACE_HUBS,*thunder_kext.APPLE))) if options.surface else ())) \
        if options.desktop else ()
    collection = build_collection(kernel,folder/'collection',*(((*DARWIN27,*((*DISK_IMAGES,*MODEL,*(() if options.recovery else bluetooth_kext.HOOK)) if options.surface and options.desktop else ())),providers) if options.launchd else ()),
                                  own=[*([*surface_kexts.bundles(),touch_kext.kext(folder),*([] if options.recovery else [*([bluetooth_kext.kext(folder)] if options.desktop else []),battery_kext.kext(folder),camera_kext.kext(folder),light_kext.kext(folder),*([lid_kext.kext(folder),thunder_kext.kext(folder)] if options.desktop else []),*([nvidia_kext.kext(folder)] if options.desktop and os.environ.get('BLADE_NVIDIA') else []),*sound_kexts.kexts(folder)])] if options.surface else trackpad_kexts.bundles()),*([*wireless_kexts.bundles(),metal_bundle.kext(folder,surface=options.surface)] if options.laptop else [])] if options.desktop else (),
                                  wifi27=not options.recovery)
    config = folder/'binding.h'
    config.write_text(firmware_binding)
    ranges = folder/'range.h'
    ranges.write_text(collection_header(collection))
    efi = compile_bound_efi(folder,config,ranges,['-DBLADE_ACPI_SNAPSHOT',*(['-DBLADE_SURFACE'] if options.surface else [])])
    binary = efi.read_bytes()
    verify(binary)
    require(volume.encode() in binary and partition.encode() in binary)
    transition = folder/'transition.obj'
    subprocess.run(['clang','--target=x86_64-pc-windows-msvc','-c','efi/transition.S',
                    '-o',transition],check=True)
    raw = transition.read_bytes()
    size,offset,relocations = struct.unpack_from('<III',raw,36)
    require(not relocations)
    stub = raw[offset:offset+size]
    validate(stub)
    entry = meta['rip']-collection['base']+0x100000
    entry_efi = compile_bound_efi(folder,config,ranges,
                                  ['-DBLADE_ACPI_SNAPSHOT','-DBLADE_COLLECTION_ENTRY',f'-DBLADE_ENTRY={entry}',*(['-DBLADE_SURFACE'] if options.surface else [])],
                                  name='APFS-ENTRY',objects=[transition])
    entry_binary = entry_efi.read_bytes()
    verify(entry_binary)
    require(entry_binary.count(stub)==1 and stub not in binary)
    require('macOS starts in 1 second. Any key cancels.'.encode('utf-16le') in entry_binary and 'Type HALT'.encode('utf-16le') not in entry_binary)
    esp = folder/'esp.img'
    payload = folder/'collection/zero-slide.bin'
    flattened = payload.read_bytes()
    require(hashlib.sha256(flattened).hexdigest()==collection['sha256'])
    import shutil
    if shutil.which('mkfs.fat') and shutil.which('fsck.fat'):
        with esp.open('xb') as file:
            file.truncate((payload.stat().st_size//(64<<20)+1)*(64<<20)+(64<<20))
        make_esp(esp,binary,payload)
        check(esp,efi,payload,standalone_esp=True)
    report = dict(vm_only=options.vm_disk,efi_sha256=hashlib.sha256(binary).hexdigest(),
                  entry_efi_sha256=hashlib.sha256(entry_binary).hexdigest(),
                  entry_efi_packaged=False,volume=volume,
                  partition=partition,marker=MARKER,
                  marker_size=len(marker),marker_sha256=hashlib.sha256(marker).hexdigest(),
                  kernel_sha256=meta['sha256'],kernel_objects=objects.name,collection_sha256=collection['sha256'],
                  mount_mode='read-only',runtime_services=False,stop_after_marker=not options.launchd,
                  efi_returns=True,executed=False)
    (folder/'verified.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report))


if __name__=='__main__':
    main()
