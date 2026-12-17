"""Cross-assemble and inspect only. No executable mapping or firmware calls."""
import json,struct,subprocess as sp
from pathlib import Path
from inspect_macho import require
from collection_probe import OUT,checked_layout

def validate(blob):
    require(len(blob)==168 and blob[:9]==bytes.fromhex('fa fc 89cf 89d6 4c89c4'))
    require(blob[9:26]==bytes.fromhex('668cc8 663b842422e0ffff 0f8586000000'))
    require(blob[26:46]==bytes.fromhex('0f019c2400e2ffff 0f01942410e2ffff 66b80800'))
    for j,vector in enumerate((2,8,13,14,18)):
        pos=46+8*j
        require(blob[pos:pos+4]==bytes.fromhex('66898424'))
        require(8192+struct.unpack_from('<i',blob,pos+4)[0]==16*vector+2)
    require(blob[86:98]==bytes.fromhex('6a50 488d0503000000 50 48cb'))
    compat=98
    require(blob[141:]==b'\x90'*19+bytes.fromhex('fa f4 eb fc')+b'\x90'*4)
    require(blob[compat:141]==bytes.fromhex('66b81000 8ed8 8ec0 8ed0 8ee0 8ee8 0f20c0 25ffffff7f 0f22c0 '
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
    # Model a low EFI text address separate from the scratch IDT and stack.
    start=meta['physical_end']
    require(start%4096==0 and start+8192<1<<32)
    result=dict(rcx=int(handoff['args'],16),rdx=int(handoff['entry'],16),r8=start+8192,
                scratch_code=0x10001000,compat=0x10001000+split,idt=start,idtr=start+512,bytes=size,executed=False)
    require(result['rcx']==start+8192 and int(handoff['physfree'],16)>result['rcx']+8192 and result['rdx']==0x1b6000)
    (OUT/'transition.json').write_text(json.dumps(result,indent=2))
    return result
if __name__=='__main__':print(check())
