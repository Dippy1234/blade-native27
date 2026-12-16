"""Cross-assemble and inspect only. No executable mapping or firmware calls."""
import json,struct,subprocess as sp
from pathlib import Path
from inspect_macho import require
from collection_probe import OUT,checked_layout

def validate(blob):
    require(len(blob)==120 and blob[:9]==bytes.fromhex('fa fc 89cf 89d6 4c89c4'))
    require(blob[9:12]==blob[41:44]==bytes.fromhex('488d05'))
    gdt=16+struct.unpack_from('<i',blob,12)[0]
    compat=48+struct.unpack_from('<i',blob,44)[0]
    require(gdt==96 and compat==51)
    require(struct.unpack_from('<3Q',blob,gdt)==(0,0xcf9b000000ffff,0xcf93000000ffff))
    require(blob[16:41]==bytes.fromhex('4883ec10 66c704241700 4889442402 0f011424 4883c410 6a08'))
    require(blob[48:compat]==bytes.fromhex('50 48cb'))
    require(blob[compat:94]==bytes.fromhex('66b81000 8ed8 8ec0 8ed0 8ee0 8ee8 0f20c0 25ffffff7f 0f22c0 '
                                          'b9800000c0 0f32 25fffeffff 0f30 89f8 ffe6'))
    return compat

def check():
    meta=checked_layout()
    handoff=json.loads(Path('build/handoff/collection.json').read_text())
    require(handoff['collection_sha256']==meta['sha256'])
    obj=OUT/'transition.obj'
    sp.run(['clang','--target=x86_64-pc-windows-msvc','-c','efi/transition.S','-o',obj],check=True)
    raw=obj.read_bytes()
    require(struct.unpack_from('<H',raw)[0]==0x8664 and raw[20:28]==b'.text\0\0\0')
    size,pos,reloc=struct.unpack_from('<III',raw,36)
    require(reloc==0 and not struct.unpack_from('<H',raw,52)[0] and pos+size<=len(raw))
    split=validate(raw[pos:pos+size])
    # Add independent synthetic code and stack pages after the collection.
    start=meta['physical_end']
    require(start%4096==0 and start+8192<1<<32)
    result=dict(rcx=int(handoff['args'],16),rdx=int(handoff['entry'],16),r8=start+8192,
                scratch_code=start,compat=start+split,bytes=size,executed=False)
    require(result['rcx']==start+8192 and int(handoff['physfree'],16)>result['rcx']+8192 and result['rdx']==0x1b6000)
    (OUT/'transition.json').write_text(json.dumps(result,indent=2))
    return result
if __name__=='__main__':print(check())
