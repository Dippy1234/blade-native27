"""Link the private research collection with an external APFS mount checkpoint."""
import argparse
import hashlib
import json
import os
import plistlib
import subprocess
import tempfile
from pathlib import Path
import uuid

from apfs_files import Volume
from blade_cpu import archive
from collection_probe import build as build_collection
from image import make_esp
from inspect_macho import inspect, require
from link_diagnostic import flags, ld
from pe import verify
from readback import check
from research_members import link_inputs
from symbolsets import generate
from preflight_range import collection_header
from system_image import START, binding, compile_bound_efi, layout, regular, system
from transition import validate
from verify_types import records
import struct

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


def replace_once(source, original, replacement):
    require(source.count(original)==1)
    return source.replace(original,replacement)


def compile_unit(config, original, local, obj, extra=()):
    args = json.loads(config.read_text())
    require(args[0]=='clang' and args[-4]=='-c' and args[-2]=='-o')
    subprocess.run([*args[:-4],'-I'+str(original.parent),*extra,'-c',local,'-o',obj],check=True)


def root_objects(folder,build,volume,partition,marker):
    header = folder/'root_identity.h'
    header.write_text(f'#define BLADE_ROOT_MOUNT 1\n'
                      f'#define BLADE_EXPECTED_VOLUME "{volume}"\n'
                      f'#define BLADE_EXPECTED_PARTITION "{partition}"\n')
    io_source = Path('src/xnu/iokit/bsddev/IOKitBSDInit.cpp').resolve()
    io_local = folder/io_source.name
    source = io_source.read_text()
    start = source.index('kern_return_t\nIOFindBSDRoot(')
    end = source.index('\n}',start)+2
    io_local.write_text(source[:start]+'#include "probe.inc"\n'+source[end:])
    io_object = io_local.with_suffix('.o')
    compile_unit(build/'core/IOStartIOKit.json',io_source,io_local,io_object,
                 ['-Irootprobe','-include','tools/typed_cpp.h','-include',header])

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
    compile_unit(build/'core/bsd_init.json',bsd_source,bsd_local,bsd_object,['-Irootprobe'])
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


def acpi_archive(folder,build):
    source = Path('src/xnu/osfmk/i386/AT386/model_dep.c')
    original = source.read_text()
    begin = original.index('\nefi_init(void)\n{')+len('\nefi_init(void)\n')
    end = original.index('\n}',begin)+2
    patched = folder/'model_dep.c'
    patched.write_text(original[:begin]+'#include "efi_init.inc"'+original[end:])
    obj = patched.with_suffix('.o')
    cc = json.loads((build/'entry/flags.json').read_text())
    subprocess.run([*cc,'-include','meta_features.h','-std=gnu17',
                    '-Irootprobe','-I'+str(source.parent.resolve()),'-c',patched,'-o',obj],check=True)
    reference = build/'entry/model_dep.o'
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
    subprocess.run(['llvm-ar','rcsD',result,obj],check=True)
    require(subprocess.check_output(['llvm-ar','p',result,'model_dep.o'])==obj.read_bytes())
    require(subprocess.check_output(['llvm-ar','t',result])==
            subprocess.check_output(['llvm-ar','t',original_archive]))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image',type=Path,help='Existing private grouped GPT image in build/')
    options = parser.parse_args()
    os.umask(0o077)
    build = Path('build').resolve()
    image = options.image.resolve(strict=True)
    volume,partition,marker,firmware_binding = bound_image(image)
    folder = Path(tempfile.mkdtemp(prefix='root-mount-',dir=build))
    print(folder,flush=True)
    io_object,bsd_object,vfs_object = root_objects(folder,build,volume,partition,marker)
    members = link_inputs(build,build/'iig-research')
    members[members.index(build/'rootprobe/IOKitBSDInit.o')] = io_object
    members[members.index(build/'core/bsd_init.o')] = bsd_object
    members[members.index(build/'extra/vfs_subr.o')] = vfs_object
    aliases,sets = generate(folder)
    kernel = folder/'kernel.mount-probe'
    with (folder/'link.log').open('w') as log:
        subprocess.run([ld,*flags,'-alias_list',aliases,'-sectcreate','__LINKINFO','__symbolsets',sets,
                        '-segprot','__LINKINFO','r--','r--','-map',folder/'kernel.map','-o',kernel,
                        '-force_load',acpi_archive(folder,build),*members],stderr=log,check=True)
    meta = inspect(str(kernel))
    require((meta['arch'],meta['filetype'])==('x86_64',2))
    require(not subprocess.check_output(['llvm-nm','-uj',kernel]).strip())
    (folder/'kernel.json').write_text(json.dumps(meta,indent=2)+'\n')
    collection = build_collection(kernel,folder/'collection')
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
    require('Type HALT'.encode('utf-16le') in entry_binary)
    esp = folder/'esp.img'
    payload = folder/'collection/zero-slide.bin'
    flattened = payload.read_bytes()
    require(hashlib.sha256(flattened).hexdigest()==collection['sha256'])
    with esp.open('xb') as file:
        file.truncate(64<<20)
    make_esp(esp,binary,payload)
    check(esp,efi,payload,standalone_esp=True)
    report = dict(efi_sha256=hashlib.sha256(binary).hexdigest(),
                  entry_efi_sha256=hashlib.sha256(entry_binary).hexdigest(),
                  entry_efi_packaged=False,volume=volume,
                  partition=partition,marker=MARKER,
                  marker_size=len(marker),marker_sha256=hashlib.sha256(marker).hexdigest(),
                  kernel_sha256=meta['sha256'],collection_sha256=collection['sha256'],
                  mount_mode='read-only',runtime_services=False,stop_after_marker=True,
                  efi_returns=True,executed=False)
    (folder/'verified.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report))


if __name__=='__main__':
    main()
