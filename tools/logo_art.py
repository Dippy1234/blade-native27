"""logo_art.h for efi/quiet.h, in the given folder under build/: the logo Apple's own Intel loader shows on a black Retina screen, from this Mac
(/usr/standalone/i386/EfiLoginUI/appleLogo.efires: a count, then rows of 64 bytes of name, offset, size). Apple's artwork: never commit or publish
the file or a loader made with it."""
import struct,sys
from pathlib import Path
import picker_art
from inspect_macho import require
def picture(data,want):
    _,count=struct.unpack_from('<HH',data);require(0<count<64)
    for i in range(count):
        name,at,size=struct.unpack_from('<64sII',data,4+72*i)
        if name.split(b'\0')[0].decode()==want:
            require(0<size<=len(data)-at);return data[at:at+size]
    raise SystemExit(f'{want} is not in the file')
def build(folder,source='/usr/standalone/i386/EfiLoginUI/appleLogo.efires'):
    w,h,px=picker_art.png_rgba(picture(Path(source).read_bytes(),'appleLogo_apple@2x.png'))
    require(100<w<400 and 100<h<400)
    out=bytearray()
    for i in range(0,len(px),4):
        r,g,b,a=px[i:i+4];out+=bytes((b*a//255,g*a//255,r*a//255,0))
    (Path(folder)/'logo_art.h').write_text(f'enum {{ LOGO_W={w}, LOGO_H={h} }};\nstatic const _Alignas(4) B logo_px[]={{'+','.join(map(str,out))+'};\n')
    return w,h
if __name__=='__main__':print(*build(sys.argv[1]))
