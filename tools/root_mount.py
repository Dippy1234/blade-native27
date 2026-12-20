"""Link the private research collection with an external APFS mount checkpoint."""
import argparse
import gpu_payload
import metal_bundle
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
import trackpad_kexts
import wireless_kexts
from collection_probe import DARWIN27,build as build_collection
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
    with regular(image) as file:
        actual = {**layout(image, record['size']), **system(file, START*512, record['size'])}
        require(all(record[key]==value for key,value in actual.items()))
        volume = Volume(file, START*512, record['size'], record['volume_block'])
        marker = volume.read(MARKER, 4096)
        firmware_binding = binding(file, record)
    version = plistlib.loads(marker)
    require(version['ProductBuildVersion']==record['build']=='26B131')
    volume_id = str(uuid.UUID(record['volume'])).upper()
    partition_id = str(uuid.UUID(record['partition'])).upper()
    require(volume_id != partition_id)
    return volume_id,partition_id,marker,firmware_binding


def id_array(partition):
    return 'partition_id[]={'+','.join(map(str,uuid.UUID(partition).bytes_le))+'}'


def replace_once(source, original, replacement):
    require(source.count(original)==1)
    return source.replace(original,replacement)


def compile_unit(config, original, local, obj, extra=()):
    args = json.loads(config.read_text())
    require(args[0]=='clang' and args[-4]=='-c' and args[-2]=='-o')
    subprocess.run([*args[:-4],'-I'+str(original.parent),*extra,*APPLE,*NO_SSE,'-c',local,'-o',obj],check=True)


def root_objects(folder,build,volume,partition,marker,vm_disk=False,launchd=False,desktop=False,group=None):
    header = folder/'root_identity.h'
    header.write_text(f'#define BLADE_ROOT_MOUNT 1\n'
                      f'#define BLADE_EXPECTED_VOLUME "{volume}"\n'
                      f'#define BLADE_EXPECTED_PARTITION "{partition}"\n'
                      +('#define BLADE_VM_DISK 1\n' if vm_disk else '')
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
    declaration = '\nstatic const unsigned char blade_expected_version[]={'+','.join(map(str,marker))+'};\n'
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
    vfs_local.write_text(vfs[:position]+"""
        if (strcmp(vfsp->vfc_name, "apfs") != 0) {
            continue;
        }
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
\t\t\t\tblade_bluetooth(blobs, page_offset, data);
\t\t\t}
''')
    local.write_text(text)
    obj = folder/'ubc_subr.o'
    original = Path('src/xnu/bsd/kern/ubc_subr.c').resolve()
    compile_unit(build/'core/ubc_subr.json',original,local,obj,['-DXNU_NATIVE_CS_HASH_CACHE=1','-Irootprobe'])
    for variable in (False,True):
        require(records(obj,True,variable)==records(objects/'core/ubc_subr.o',True,variable))
    return obj


DARWIN27_UNITS = {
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
    'providers/bsd__dev__i386__systemcalls.c.o': [
        ('__attribute__((noreturn))\nvoid\nunix_syscall64(','#include "darwin27/trace.inc"\n__attribute__((noreturn))\nvoid\nunix_syscall64('),
        ('\terror = (*(callp->sy_call))((void *) p, vt, &(uthread->uu_rval[0]));\n',
         '\terror = (*(callp->sy_call))((void *) p, vt, &(uthread->uu_rval[0]));\n\tblade_trace(p, code, vt, error, (const uint32_t *)uthread->uu_rval);\n')],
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
    'extra/kern_exec.o': [
        ('__attribute__((noinline))\nstatic int\nexec_extract_strings(','#include "darwin27/log_env.inc"\n__attribute__((noinline))\nstatic int\nexec_extract_strings('),
        ('\timgp->ip_endargv = imgp->ip_strendp;\n\timgp->ip_envc = 0;\n','''	imgp->ip_endargv = imgp->ip_strendp;
	imgp->ip_envc = 0;
	blade_setup_files(imgp);
	if (blade_skip_wanted(imgp)) {
		error = EPERM;
		goto bad;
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
        ('int\nposix_spawn(proc_t ap,','#include "darwin27/spawn_attributes.inc"\nint\nposix_spawn(proc_t ap,'),
        ('\t\t\timgp->ip_px_sa = &px_sa;\n','''\t\t\tif (px_args.attr_size == BLADE_SPAWNATTR_27_SIZE &&
\t\t\t    (error = blade_spawnattr_27(px_args.attrp, &px_sa)) != 0) {
\t\t\t\tgoto bad;
\t\t\t}

\t\t\timgp->ip_px_sa = &px_sa;
''')],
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


def acpi_archive(folder,build,objects,report):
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
    original_archive = archive(build)
    result = folder/'intel-acpi.a'
    result.write_bytes(original_archive.read_bytes())
    compiled = [objects/name for name in report if name.startswith('intel/') and
                name not in ('intel/model_dep.o','intel/machine_routines.o')]
    compiled.append(lockdown_object(folder,build,objects))
    subprocess.run(['llvm-ar','rcsD',result,*compiled,obj],check=True)
    require(subprocess.check_output(['llvm-ar','p',result,'model_dep.o'])==obj.read_bytes())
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
    options = parser.parse_args()
    if options.desktop and not options.launchd:
        parser.error('--desktop needs --launchd')
    if options.vm_disk and options.laptop or options.launchd!=(options.launchd and (options.vm_disk or options.laptop)) or \
            options.laptop and not options.launchd:
        parser.error('--launchd needs exactly one of --vm-disk and --laptop')
    os.umask(0o077)
    build = Path('build').resolve()
    image = options.image.resolve(strict=True)
    volume,partition,marker,firmware_binding = bound_image(image)
    if options.laptop:
        firmware_binding = replace_once(firmware_binding,partition,ROOT_UUID)
        firmware_binding = replace_once(firmware_binding,id_array(partition),id_array(ROOT_UUID))
        partition = ROOT_UUID
    folder = Path(tempfile.mkdtemp(prefix='vm-only-root-mount-' if options.vm_disk else 'root-mount-',dir=build))
    print(folder,flush=True)
    objects,report = rebuilt(build)
    io_object,bsd_object,vfs_object = root_objects(folder,build,volume,partition,marker,options.vm_disk,options.launchd,options.desktop,
                                                  json.loads((image.parent/'system.json').read_text())['members']['Data']['group'])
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
            members.append(gpu_payload.build(folder))
        for name in DARWIN27_UNITS:
            members[members.index(objects/name)] = darwin27_unit(folder,build,objects,name)
        members.append(folder/'darwin27.o')
        compile_unit(build/'core/ubc_subr.json',Path('src/xnu/bsd/kern/ubc_subr.c').resolve(),
                     Path('rootprobe/darwin27/darwin27.c').resolve(),members[-1])
        members.append(folder/'threads.o')
        compile_unit(build/'core/thread.json',Path('src/xnu/osfmk/kern/thread.c').resolve(),
                     Path('rootprobe/darwin27/threads.c').resolve(),members[-1],['-include',folder/'root_identity.h'])
    aliases,sets = generate(folder)
    kernel = folder/'kernel.mount-probe'
    with (folder/'link.log').open('w') as log:
        subprocess.run([ld,*flags,'-alias_list',aliases,'-sectcreate','__LINKINFO','__symbolsets',sets,
                        '-segprot','__LINKINFO','r--','r--','-map',folder/'kernel.map','-o',kernel,
                        '-force_load',acpi_archive(folder,build,objects,report),*members],stderr=log,check=True)
    meta = inspect(str(kernel))
    require((meta['arch'],meta['filetype'])==('x86_64',2))
    require(not subprocess.check_output(['llvm-nm','-uj',kernel]).strip())
    (folder/'kernel.json').write_text(json.dumps(meta,indent=2)+'\n')
    collection = build_collection(kernel,folder/'collection',*((DARWIN27,DESKTOP_PROVIDERS if options.desktop else ()) if options.launchd else ()),
                                  own=[*trackpad_kexts.bundles(),*([*wireless_kexts.bundles(),metal_bundle.kext(folder)] if options.laptop else [])] if options.desktop else ())
    config = folder/'binding.h'
    config.write_text(firmware_binding)
    ranges = folder/'range.h'
    ranges.write_text(collection_header(collection))
    efi = compile_bound_efi(folder,config,ranges,['-DBLADE_ACPI_SNAPSHOT'])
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
                                  ['-DBLADE_ACPI_SNAPSHOT','-DBLADE_COLLECTION_ENTRY',f'-DBLADE_ENTRY={entry}'],
                                  name='APFS-ENTRY',objects=[transition])
    entry_binary = entry_efi.read_bytes()
    verify(entry_binary)
    require(entry_binary.count(stub)==1 and stub not in binary)
    require('macOS starts in 3 seconds. Any key cancels.'.encode('utf-16le') in entry_binary and 'Type HALT'.encode('utf-16le') not in entry_binary)
    esp = folder/'esp.img'
    payload = folder/'collection/zero-slide.bin'
    flattened = payload.read_bytes()
    require(hashlib.sha256(flattened).hexdigest()==collection['sha256'])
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
