"""Makes the log of Apple's Intel programs readable. `log show` prints "compose failure" for libraries in the x86 shared cache; the message's
place in the code is known, so the text it was about to print can be looked up. Values are not recovered.
  /usr/bin/log show --last 2m --info --debug --style ndjson --predicate '...' > FILE;  PYTHONPATH=tools python3.12 tools/apple_log.py FILE"""
import bisect,json,re,struct,sys
from pathlib import Path
import cache_symbols
C=cache_symbols.Cache(Path('/System/Volumes/Preboot/Cryptexes/Rosetta/System/Library/dyld/dyld_shared_cache_x86_64'))
base=C.maps[0][0];images=sorted((v,n) for v,n in C.images);starts=[v for v,_ in images];by={n:v for v,n in images}
def text(a):
    try:
        s=C.read(a,200).split(b'\0')[0].decode();return s if len(s)>3 and s.isprintable() else ''
    except Exception:return ''
def before(pc):
    code=C.read(pc-160,160);best=''
    for m in re.finditer(rb'[\x48\x4c]\x8d[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]',code):
        if m.start()+7<=160:best=text(pc-160+m.start()+7+struct.unpack_from('<i',code,m.start()+3)[0]) or best
    return best
last=None
for line in open(sys.argv[1]):
    try:r=json.loads(line)
    except ValueError:continue
    if 'timestamp' not in r:continue
    m=r.get('eventMessage') or '';out=m.replace('\n',' ')[:260]
    if 'compose failure' in m or not m:
        pc=r.get('senderProgramCounter',0);out='?'
        for a in ([by[r['senderImagePath']]+pc] if r.get('senderImagePath') in by else [])+[base+pc]:
            try:
                s=before(a)
                if s:out='~ '+images[bisect.bisect(starts,a)-1][1].split('/')[-1]+': '+s;break
            except Exception:pass
    key=(r.get('processID'),out)
    if key!=last:print(r['timestamp'][11:23],r.get('processImagePath','').split('/')[-1][:22],r.get('messageType','')[:3],out)
    last=key
