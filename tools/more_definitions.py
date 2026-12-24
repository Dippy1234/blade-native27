"""hao's definitions for 27.3.1 (build/27.3.1/out, left as it is) plus those of functions that are new in 27.3.1: a copy in build/more-26C91/out.
Each line was read from the ARM caller and the Intel function (STATUS.md, 2026-12-22). Without one hao passes a returned record's address wrongly.
more_definitions.py [--test FOLDER]   --test: the same lines for the libraries of the running macOS, for tests/test_more_definitions.py"""
import shutil,sys
from pathlib import Path
sys.path.insert(0,str(Path('build/hao-tools/hao/runtime/tools').resolve()))
import hao_ifunit as U,hao_macho,hao_fat
RECT='{CGRect={CGPoint=dd}{CGSize=dd}}';CURSOR='{SLSLegacyCursorData=IIIfdd^v}'
SKYLIGHT='/System/Library/PrivateFrameworks/SkyLight.framework/Versions/A/SkyLight';QUARTZ='/System/Library/Frameworks/QuartzCore.framework/Versions/A/QuartzCore'
MORE={SKYLIGHT:{'_SLSCopyLegacyCursorData':CURSOR+'II',                                          # (connection, number)
                '_SLSLegacyCursorDataTransformLayerToISpace':'B^'+CURSOR+RECT+'d{CGPoint=dd}^'+RECT+'^d'},
      QUARTZ:{'_CAContentIntersectorGetTopLevelRect':RECT+'^{CAContentIntersector}',
              '_CAContentIntersectorIntersectsLayer':'B^{CAContentIntersector}@'+RECT+'f'}}      # (intersector, layer, rectangle, radius)
NEW='/System/Volumes/Preboot/Cryptexes-26C91/Rosetta/System/Library/dyld/dyld_shared_cache_x86_64'
def record(enc):return (2,0,U.F_SIG,0,0,enc,'','')          # called through hao's own converter, by the types in enc
def uuids(cache):
    c=hao_macho.Cache(str(cache));found={}
    for p,_ in c.paths:
        if p in MORE:found[p]=c.image(p)
    return {p:i.uuid.lower() for p,i in found.items()}
def add(folder,ids):
    for path,lines in MORE.items():
        unit=folder/ids[path];recs={}
        if unit.exists():
            for name,*rest in U.read(unit.read_bytes(),ids[path])[1]:recs[name]=tuple(rest)
        before=len(recs)
        for name,enc in lines.items():
            if name in recs:raise SystemExit(f'{name} already has a definition')
            recs[name]=record(enc)
        data=U.build(ids[path],recs);U.read(data,ids[path])
        if unit.exists():unit.unlink()                                              # the copy may share its blocks with the original
        unit.write_bytes(data);print(f'{path.rsplit("/",1)[1]}: {before} definitions and {len(lines)} new ones')
if __name__=='__main__':
    if sys.argv[1:2]==['--test']:
        folder=Path(sys.argv[2]);folder.mkdir(parents=True,exist_ok=True)
        import json
        add(folder,dict(zip((SKYLIGHT,QUARTZ),sys.argv[3:5])))
    else:
        out=Path('build/more-26C91/out')
        if out.exists():shutil.rmtree(out)
        shutil.copytree('build/27.3.1/out',out,symlinks=True);add(out/'usr/lib/hao/if',uuids(NEW))
        # our own build of the translator (hao/generated_code.py, tools/hao_build.py). Finished translations of another build are not used:
        # the job local.blade.translate makes them again at the first start (15 s for Apple's programs)
        new=Path('build/new-translator')
        for name in ('libhao.dylib','libhao_identity.dylib'):
            b=(new/name).read_bytes()
            if b[:8]!=bytes.fromhex('cffaedfe07000001'):raise SystemExit(f'{new/name} is not an Intel library')
            if name=='libhao.dylib' and any(x not in b for x in (b'_sys_icache_invalidate',b'_unw_getcontext')):raise SystemExit('build/new-translator is not our build')
            library=out/'usr/lib/hao'/name;library.unlink();library.write_bytes(b);library.chmod(0o755)
        print('libhao.dylib, libhao_identity.dylib: our own build')
