"""Offline dependency checks for the staged 26B131 desktop and launch services."""
import json,hashlib
from pathlib import Path
import subprocess as sp
from pid1 import runtime_graph,trace,loads
from runtime import regular,base
from inspect_macho import require,parse
from group_audit import Volume,START,system,regular as image_file

TIMELINE='/System/Library/PrivateFrameworks/TimelineUI.framework/Versions/A/TimelineUI'

def system_library(key):
    # The staged programs are checked against stage 1, the image on the Micron. Its record predates the source field.
    disk,=[p.parent/'disk.img' for p in Path('build').glob('system-26B131-group-*/system.json')
           if json.loads(p.read_text()).get('source','stage1.raw')=='stage1.raw']
    with image_file(disk) as f:
        start,size=START*512,209301504*512
        volume=Volume(f,start,size,system(f,start,size)['volume_block'])
        raw=volume.read(key[1:])
    digest=hashlib.sha256(raw).hexdigest()
    with regular(base/'root/new',key[1:]).open('rb') as f:
        require(digest==hashlib.file_digest(f,'sha256').hexdigest())
    meta=parse(lambda pos,n:raw[pos:pos+n],len(raw))
    intel,=[i for i in meta['slices'] if i['arch']=='x86_64']
    pos=intel['offset']
    return digest,loads(raw[pos:pos+intel['size']],6)


PROGRAMS=('launchd','logd','WindowServer','loginwindow','WindowManager','SystemUIServer','Finder','Dock')

def symbols(path,options):
    return sp.check_output(['llvm-nm','--arch=x86_64',options,path],text=True).splitlines()

def audit():
    graph=runtime_graph()
    root,hashes,available,deps=graph
    digest,framework=system_library(TIMELINE)
    graph=(root,hashes,available|{TIMELINE},lambda k:framework if k==TIMELINE else deps(k))
    hao='/usr/lib/hao/libhao.dylib'
    reports={}
    for name in PROGRAMS:
        key,=[p for p in hashes if p.startswith('SystemRoot/') and p.endswith('/'+name)]
        start=key[len('SystemRoot'):]
        data=trace(start,graph)
        imports=symbols(regular(root,key),'-uj')
        direct=data['edges'][start]
        require(direct.get(hao) is False and '_hao_self_main' in imports)
        missing=data['missing']
        reports[name]=dict(path=start,imports=imports,images=data['images'],
                           references=data['references'],direct=len(direct),
                           unresolved_strong=sorted(k for k,v in missing.items()
                               if any(not edge['weak'] for edge in v)),missing=missing)
    exports=symbols(regular(root,'RuntimeAdditions'+hao),'-gjU')
    require('_hao_self_main' in exports)
    return dict(programs=reports,timeline_sha256=digest,hao_entry_exported=True,executed=False,abi_verified=False)

if __name__=='__main__':
    report=audit()
    Path('build/desktop.json').write_text(json.dumps(report,indent=2))
    for name,data in report['programs'].items():
        print(name,data['images'],data['references'],len(data['missing']),data['unresolved_strong'][:3])
