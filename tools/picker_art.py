"""Pictures for the start-up picker (efi/picker.c): a drive, a gear, power and restart symbols and the labels, drawn here
as SVG (our own drawings, not Apple's artwork), rendered by rsvg-convert with the Noto Sans font (on a Mac: by
tools/picker_draw.m with Helvetica Neue), and written as one C
header of RGBA pixels: picker_art.h in the given folder."""
import re,shutil,struct,subprocess,sys,tempfile,zlib
from pathlib import Path
from inspect_macho import require

ICON=200            # the two choices
SMALL=64            # Shut Down, Restart

DRIVE=f'''<svg xmlns="http://www.w3.org/2000/svg" width="{ICON}" height="{ICON}" viewBox="0 0 200 200">
 <defs>
  <linearGradient id="body" x1="0" y1="0" x2="0" y2="1">
   <stop offset="0" stop-color="#e9edf1"/><stop offset="0.55" stop-color="#b9c1c9"/><stop offset="1" stop-color="#8c959e"/>
  </linearGradient>
  <linearGradient id="face" x1="0" y1="0" x2="1" y2="1">
   <stop offset="0" stop-color="#f7f9fb"/><stop offset="1" stop-color="#c9d0d7"/>
  </linearGradient>
 </defs>
 <rect x="30" y="22" width="140" height="160" rx="14" fill="url(#body)" stroke="#6d757d" stroke-width="2"/>
 <rect x="40" y="32" width="120" height="122" rx="8" fill="url(#face)"/>
 <circle cx="100" cy="98" r="40" fill="none" stroke="#a7b0b9" stroke-width="5"/>
 <circle cx="100" cy="98" r="12" fill="#a7b0b9"/>
 <path d="M100 98 L128 60" stroke="#8a939c" stroke-width="7" stroke-linecap="round"/>
 <rect x="48" y="40" width="44" height="12" rx="3" fill="#3b4148"/>
 <rect x="48" y="163" width="104" height="9" rx="4" fill="#59616a"/>
 <circle cx="152" cy="46" r="4" fill="#5fd068"/>
</svg>'''

def gear_path(teeth=10,outer=86,inner=72,hole=34):
    import math
    points=[]
    for i in range(teeth*4):
        a=2*math.pi*i/(teeth*4)
        r=outer if i%4 in (1,2) else inner
        points.append(f'{100+r*math.cos(a):.2f} {100+r*math.sin(a):.2f}')
    ring=f'M{100+hole} 100 A{hole} {hole} 0 1 0 {100-hole} 100 A{hole} {hole} 0 1 0 {100+hole} 100 Z'
    return 'M'+' L'.join(points)+' Z '+ring

GEAR=f'''<svg xmlns="http://www.w3.org/2000/svg" width="{ICON}" height="{ICON}" viewBox="0 0 200 200">
 <defs>
  <radialGradient id="metal" cx="0.4" cy="0.35" r="0.8">
   <stop offset="0" stop-color="#f2f4f6"/><stop offset="0.6" stop-color="#a9b0b7"/><stop offset="1" stop-color="#6e767e"/>
  </radialGradient>
 </defs>
 <path d="{gear_path()}" fill="url(#metal)" fill-rule="evenodd" stroke="#5c636a" stroke-width="2"/>
 <circle cx="100" cy="100" r="22" fill="none" stroke="#7d858d" stroke-width="6"/>
</svg>'''

POWER=f'''<svg xmlns="http://www.w3.org/2000/svg" width="{SMALL}" height="{SMALL}" viewBox="0 0 64 64">
 <path d="M20 16 A20 20 0 1 0 44 16" fill="none" stroke="#ffffff" stroke-width="4" stroke-linecap="round"/>
 <path d="M32 8 L32 32" stroke="#ffffff" stroke-width="4" stroke-linecap="round"/>
</svg>'''

RESTART=f'''<svg xmlns="http://www.w3.org/2000/svg" width="{SMALL}" height="{SMALL}" viewBox="0 0 64 64">
 <circle cx="32" cy="32" r="22" fill="none" stroke="#ffffff" stroke-width="4"/>
 <path d="M38 21 L24 32 L38 43 Z" fill="#ffffff"/>
</svg>'''

def text(words,size,colour='#ffffff'):
    width=int(size*0.75*len(words))+40
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{int(size*1.6)}">'
            f'<text x="10" y="{int(size*1.15)}" font-family="Noto Sans" font-size="{size}" fill="{colour}">{words}</text></svg>')

PICTURES=[('drive',DRIVE),('gear',GEAR),('power',POWER),('restart',RESTART),
          ('mac',text('Macintosh HD',30)),('options',text('Options',30)),
          ('safe',text('macOS 27.3.1',30)),('safenote',text('Backup',22,'#9a9a9a')),
          ('test',text('macOS 27.2.1',30)),('testnote',text('New sound (test)',22,'#9a9a9a')),
          ('model',text('macOS 27.2.1',30)),('modelnote',text('New sound, OLED name',22,'#9a9a9a')),
          ('new',text('macOS 27.3.1',30)),('newnote',text('Older',22,'#9a9a9a')),
          ('diagnose',text('Diagnose Mode',30)),('diagnosenote',text('Shows all start-up text',22,'#9a9a9a')),
          ('shutdown',text('Shut Down',22)),('restartlabel',text('Restart',22)),
          ('nostick',text('Plug in the BLADE stick for Options (Recovery)',22,'#9a9a9a')),
          ('starting',text('Starting ...',22,'#9a9a9a')),
          ('failed',text('That did not start. Choose again.',22,'#ff8a80'))]

def png_rgba(data):
    """8-bit RGBA, not interlaced: the only kind rsvg-convert writes."""
    require(data[:8]==b'\x89PNG\r\n\x1a\n')
    at=8;idat=b'';width=height=0
    while at<len(data):
        size,kind=struct.unpack_from('>I4s',data,at)
        body=data[at+8:at+8+size]
        if kind==b'IHDR':
            width,height,depth,colour,_,_,lace=struct.unpack('>IIBBBBB',body)
            require(depth==8 and colour==6 and lace==0)
        elif kind==b'IDAT':idat+=body
        at+=12+size
    raw=zlib.decompress(idat);stride=width*4;out=bytearray(stride*height);prev=bytearray(stride)
    for y in range(height):
        f=raw[y*(stride+1)];line=bytearray(raw[y*(stride+1)+1:(y+1)*(stride+1)])
        for x in range(stride):
            a=line[x-4] if x>=4 else 0;b=prev[x];c=prev[x-4] if x>=4 else 0
            if f==1:line[x]=(line[x]+a)&255
            elif f==2:line[x]=(line[x]+b)&255
            elif f==3:line[x]=(line[x]+(a+b)//2)&255
            elif f==4:
                p=a+b-c;pa,pb,pc=abs(p-a),abs(p-b),abs(p-c)
                line[x]=(line[x]+(a if pa<=pb and pa<=pc else b if pb<=pc else c))&255
            else:require(f==0)
        out[y*stride:(y+1)*stride]=line;prev=line
    return width,height,bytes(out)

def crop(width,height,px):
    """Text is drawn into a generous box: keep only the part with ink, plus 2 pixels."""
    rows=[y for y in range(height) if any(px[(y*width+x)*4+3] for x in range(width))]
    cols=[x for x in range(width) if any(px[(y*width+x)*4+3] for y in range(height))]
    require(rows and cols)
    y0,y1=max(rows[0]-2,0),min(rows[-1]+3,height);x0,x1=max(cols[0]-2,0),min(cols[-1]+3,width)
    return x1-x0,y1-y0,b''.join(px[(y*width+x0)*4:(y*width+x1)*4] for y in range(y0,y1))

def draw_on_mac(tool,src,svg):
    words=re.search(r'font-size="(\d+)" fill="(#\w+)">([^<]*)</text>',svg)
    out=subprocess.run([tool,'text',*words.groups()] if words else [tool,'svg',src],check=True,capture_output=True).stdout
    w,h=struct.unpack_from('<II',out);require(len(out)==8+4*w*h and any(out[8:]))
    return w,h,out[8:]

def build(folder):
    folder=Path(folder);folder.mkdir(parents=True,exist_ok=True)
    lines=['// Made by tools/picker_art.py: RGBA pixels, not premultiplied.','struct picker_art { unsigned w,h; const unsigned char *px; };']
    names=[]
    with tempfile.TemporaryDirectory() as tmp:
        tool=None
        if not shutil.which('rsvg-convert'):
            tool=Path(tmp)/'draw'
            subprocess.run([Path.home()/'xnu86-kit/gpu-build/bin/mac-clang','-w','-O2','-fobjc-arc','-o',tool,'tools/picker_draw.m','-framework','AppKit'],check=True)
        for name,svg in PICTURES:
            src=Path(tmp)/(name+'.svg');src.write_text(svg)
            if tool:w,h,px=draw_on_mac(tool,src,svg)
            else:w,h,px=png_rgba(subprocess.run(['rsvg-convert','--format=png',str(src)],check=True,capture_output=True).stdout)
            if not svg.startswith('<svg xmlns="http://www.w3.org/2000/svg" width="'+str(ICON)) and name not in ('power','restart'):
                w,h,px=crop(w,h,px)
            lines.append(f'static const unsigned char art_{name}_px[]={{'+','.join(map(str,px))+'};')
            lines.append(f'static const struct picker_art art_{name}={{{w},{h},art_{name}_px}};')
            names.append((name,w,h))
    (folder/'picker_art.h').write_text('\n'.join(lines)+'\n')
    return names

if __name__=='__main__':
    for row in build(sys.argv[1] if len(sys.argv)>1 else 'build/picker'):print(*row)
