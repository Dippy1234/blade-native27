"""Offline, zero-slide link experiment. Never consumed by EFI."""
import hashlib, json, plistlib, subprocess, sys, tempfile
from pathlib import Path
from drivers import scan
from verify_collection import verify
from inspect_macho import inspect, require

SOURCE=Path.home()/'w/xnulinux-publish/x86/kcgen/kcgen.py'
DIGEST='e24ae9369154f0b89e104e1327031a8a8ad3db93ff843fae400c4ce74f7a75e7'
ROOT=Path.home()/'w/kdk-x86-kexts-25G342/System/Library/Extensions'
KERNEL=Path('build/iig-research/kernel.layout-probe')
OUT=Path('build/collection-research')

def adapt():
    # GPL-2.0-only. Build a private experimental derivative of the reviewed revision.
    raw=SOURCE.read_bytes()
    require(hashlib.sha256(raw).hexdigest()==DIGEST)
    lines=raw.decode().splitlines(True)
    def section(first,last):
        return ''.join(lines[first-1:last])
    return (section(1,2)+'''# Modified for Blade native research, 16 December 2026.
# Zero-slide only. No Linux service, detours, host symbol or appended trailer.
import json, hashlib
'''+section(20,30)+section(32,148).replace('for x86/xnu86','offline probe')+
            section(152,177)+'''        relative = os.path.relpath(b,os.path.dirname(a.system_kext))
        if relative.startswith('../'):
            die('bundle outside Extensions')
        bundle_path = '/System/Library/Extensions/' + relative
'''+section(181,238)+'''    seed = hashlib.sha256(kdata)
    for im in images[1:]:
        seed.update(im.m.data)
    seed.update(plistlib.dumps(kext_dicts, fmt=plistlib.FMT_BINARY))
    kc_uuid = uuid.UUID(bytes=seed.digest()[:16], version=5).bytes
'''+section(240,385)+section(388,433)+'''    if '_xnulinux_host' in exports:
        die('hosted kernel')
    with open(a.out, 'xb') as f:
        f.write(img)
    with open(a.out+'.json','x') as f:
        json.dump(dict(base=base, header=hdr_va-base, size=size, slide=0,
                       relocations=len(rebases),uuid=kc_uuid.hex()),f)
'''+section(445,486)+''.join(lines[524:]))

def build(kernel=KERNEL,out=OUT):
    out.mkdir(exist_ok=True)
    graph=scan(ROOT)
    bundles=[]
    for name,row in sorted(graph.items()):
        if row['state']=='kernel interface required':continue
        require(row['state'] in ('Intel slice','plist only'))
        bundles.append((ROOT/row['path']).parents[1])
    info=inspect(str(kernel))
    require(info['sha256']==json.loads(kernel.with_name('kernel.json').read_text())['sha256'])
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        script=Path(tmp)/'kcgen.py'
        script.write_text(adapt())
        image=Path(tmp)/'zero-slide.bin'
        subprocess.run([sys.executable,'-I',script,'-k',kernel,'-s',ROOT/'System.kext','-o',image,*bundles],check=True)
        meta=json.loads(Path(str(image)+'.json').read_text())
        meta.update(verify(image.read_bytes(),meta,graph,info["rip"]))
        meta.update(kernel=info['sha256'],sha256=hashlib.sha256(image.read_bytes()).hexdigest(),transfer=False)
        image.replace(out/image.name)
        (out/'layout.json').write_text(json.dumps(meta,indent=2))
        print(meta)
        return meta


def checked_layout():
    meta=json.loads((OUT/'layout.json').read_text())
    data=(OUT/'zero-slide.bin').read_bytes()
    info=inspect(str(KERNEL))
    require(hashlib.sha256(data).hexdigest()==meta['sha256'] and meta['kernel']==info['sha256'])
    result=verify(data,meta,scan(ROOT),info['rip'])
    require(all(meta[k]==v for k,v in result.items()))
    return meta

if __name__=='__main__':build()
