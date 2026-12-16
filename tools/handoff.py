"""Offline research image handoff. No addresses in this rehearsal are dereferenced."""
from pathlib import Path
import json,struct,subprocess as sp
from inspect_macho import require,inspect
from plan import check_handoff

def apple_parser():
    # Compile the unmodified tree lookup functions in a host-only test harness.
    base=Path('src/xnu/pexpert')
    h=(base/'pexpert/device_tree.h').read_text()
    c=(base/'gen/device_tree.c').read_text()
    def part(text,start,end):
        i=text.index(start)
        return text[i:text.index(end,i)]+'\n'
    return '''typedef uintptr_t vm_offset_t;
typedef size_t vm_size_t;
#define SECURITY_READ_ONLY_LATE(x) x
#define panic(...) abort()
#define os_add3_overflow(a,b,c,out) (__builtin_add_overflow((a),(b),(out))||__builtin_add_overflow(*(out),(c),(out)))
''' + part(h,'enum {\n\tkDTPathNameSeparator','#ifndef __MWERKS__') + '''
int SecureDTGetProperty(const DTEntry,const char *,const void **,unsigned *);
''' + part(c,'SECURITY_READ_ONLY_LATE(static int) DTInitialized','bool\nSecureDTIsLockedDown') + part(c,'static int\nSecureDTGetPropertyInternal','int\nSecureDTGetPropertyRegion') + part(c,'int\nSecureDTLookupEntry','int\nSecureDTInitEntryIterator')

def descriptor(kind,start,length):
    require(length>0 and length%4096==0)
    return struct.pack('<IIQQQQ8x',kind,0,start,0,length//4096,0)

def run(collection=False):
    out=Path('build/handoff')
    out.mkdir(exist_ok=True)
    (out/'apple_dt.inc').write_text(apple_parser())
    sp.run(['clang','--target=x86_64-pc-windows-msvc','-Isrc/xnu/pexpert','-Wall','-Werror',
            '-O2','-ffreestanding','-fno-stack-protector','-mno-red-zone','-c','efi/handoff.c',
            '-o',out/'handoff.obj'],check=True)
    require(not sp.check_output(['llvm-nm','-uj',out/'handoff.obj']))
    sp.run(['clang','-std=c11','-Wall','-Werror','-I'+str(out),'-Isrc/xnu/pexpert',
            'tests/handoff.c','-o',out/'check'],check=True)
    source=Path('build/iig-research')
    image=inspect(str(source/'kernel.layout-probe'))
    require(image['sha256']==json.loads((source/'kernel.json').read_text())['sha256'])
    entry=image['rip']-0xffffff8000000000
    end=max(va+size for va,size,*_ in image['segments'])-0xffffff8000000000
    require(0x100000<=entry<0x200000<end<1<<32)
    params=[]
    if collection:
        from collection_probe import checked_layout
        meta=checked_layout()
        end=meta["physical_end"]
        params=[str(meta["physical_header"])]
    raw=sp.check_output([out/"check",str(end),*params])
    page,tree=raw[:4096],raw[4096:]
    offsets=json.loads(Path('build/layout.json').read_text())
    memory=descriptor(2,0x80000,0x3000)+descriptor(6,0x90000,0x1000)+descriptor(2,0x100000,end-0x100000)
    require(len(tree)==struct.unpack_from('<I',page,offsets['deviceTreeLength'])[0])
    args=0x80000
    regions=[(0x100000,0x100000)]
    if collection:
        args=end+8192
        physfree=end+16384+262144
        memory=descriptor(6,0x90000,4096)+descriptor(2,0x100000,physfree-0x100000)+descriptor(2,physfree,32<<20)
        regions.extend([(end,8192),(physfree,32<<20)])
    spans=check_handoff(page,offsets,[*regions,(args,4096)],memory,standalone=not collection,
                        payload_end=end if collection else None)
    result=dict(simulated=True,transfer=False,entry=hex(entry),args=hex(args),
                kernel_sha256=image['sha256'],tree_size=len(tree),loader_ranges=spans)
    if collection:
        kc=struct.unpack_from("<Q",page,offsets["KC_hdrs_vaddr"])[0]
        require(kc==meta["physical_header"] and struct.unpack_from("<I",page,offsets["kslide"])[0]==0)
        result.update(physfree=hex(physfree),header=hex(kc),collection_sha256=meta["sha256"])
    (out/("collection.json" if collection else "report.json")).write_text(json.dumps(result,indent=2))
    print(result)
if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser()
    parser.add_argument('--collection',action='store_true')
    run(parser.parse_args().collection)
