"""Rebuild every C and C++ kernel object with the safety flags in MakeInc.def.

The first probes left out -ftrivial-auto-var-init=zero. XNU relies on it, for
example zone_create_ext() reads an unset redzone, and clang then discarded the
zone element size. Upstream clang also uses SSE under -mkernel -msoft-float,
which faults before init_fpu and later corrupts user FP state.

Each recorded command must first reproduce the existing object byte for byte.
The new object must keep the same allocator records and defined symbols.
Originals stay untouched. Output goes to build/kernel-flags-*/.
"""
import argparse,hashlib,json,os,re,subprocess,tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from inspect_macho import inspect,require
from kld_segments import bootstrap
from research_members import link_inputs
from verify_types import records

APPLE=['-ftrivial-auto-var-init=zero','-fmerge-all-constants']
NO_SSE=['-mno-sse']
DTOR=['-fno-c++-static-destructors','-fapple-kext','-mllvm','-disable-atexit-based-global-dtor-lowering']
HEADER='tools/typed_cpp.h'
# Units whose source uses floating point or SSE intrinsics keep the instructions.
NEEDS_SSE=re.compile(r'error:.*\bsse2?\b',re.I)

def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()

def load(path):
    args=json.loads(path.read_text())
    require(args[0]=='clang' and args[-4]=='-c' and args[-2]=='-o')
    return args[:-4],args[-3]

def platform(build,key,header):
    args,source=load(build/'platform'/(key+'.json'))
    if HEADER in args:args[args.index(HEADER)]=str(header)
    return args,source

def recipe(build,member):
    """Return (arguments before -c, source) for one existing object."""
    group=member.parent.relative_to(build).as_posix()
    key=member.name[:-2]
    entry=json.loads((build/'entry/flags.json').read_text())
    unit=['-include','meta_features.h','-std=gnu17']
    src=Path('src/xnu')
    if group in ('core','providers','remaining','platform'):
        return load(member.with_suffix('.json'))
    if group in ('retry','remaining-retry'):
        args,source=load(build/{'retry':'providers','remaining-retry':'remaining'}[group]/(key+'.json'))
        # Headers were given as relative paths and can appear in __FILE__ text.
        return [*args,'-include',str(member.relative_to(build.parent).with_suffix('.h'))],source
    if group=='extra':
        args,source=load(build/'core'/(key+'.json'))
        header=HEADER if key.startswith('IO') else str(member.relative_to(build.parent).with_suffix('.h'))
        return [*args,'-include',header],source
    if group=='classes':
        return platform(build,key,member.relative_to(build.parent).with_suffix('.h'))
    if group.startswith('generated/'):
        args,_=load(build/'core'/('bsd_init.json' if group=='generated/bsd' else 'startup.json'))
        out=build/'generated'
        return [*args[:3],'-I'+str(out),'-I'+str(out/'bsd'),*args[3:]],str(member.with_suffix('.c'))
    if group=='firehose':
        args,_=load(build/'core/bsd_init.json')
        return [*args[:3],'-Ibuild/firehose','-Isrc/xnu/libkern/firehose',*args[3:]],'build/firehose/src/firehose/firehose_buffer.c'
    if group=='native-extra':
        out='build/native-extra'
        if key=='version':return ['clang','-I'+out,*entry[1:],*unit],out+'/version.c'
        if key=='kextd_mach':return [*entry,'-I'+str(build/'native-extra'),*unit],str(build/'native-extra/kextd/kextd_mach.c')
        if key=='lastkernelconstructor':
            return [*entry,'-I'+str(build/'native-extra'),*unit],str((src/'libsa/lastkernelconstructor.c').resolve())
        return [*entry,*unit],str(src/'osfmk/x86_64'/(key+'.c'))
    if group=='iig-research':
        if key=='OSKext':
            name='libkern__c++__OSKext.cpp'
            args,source=load(build/'platform'/(name+'.json'))
            return [*args[:-2],'-I'+str(Path(source).parent),'-include',str(build/'classes'/(name+'.h')),
                    '-DBLADE_RESEARCH_NO_PGO_EXPORT',*DTOR],str(build/'iig-research/OSKext.cpp')
        args,_=load(build/'platform/iokit__Kernel__IOService.cpp.json')
        header=member.relative_to(build.parent).with_suffix('.h')
        source=Path.home()/'w/dvm/k27/iig/DEVELOPMENT_ARM64_BCM2837/iokit/DriverKit'/key
        return [*args[:-2],*DTOR,'-include',str(header) if header.exists() else HEADER],str(source)
    if group=='kernel-cpp':
        if key=='ioconf':
            args,_=load(build/'core/bsd_init.json')
            return args,'build/kernel-cpp/ioconf.c'
        if key=='OSValueObject':
            args,source=load(build/'platform/libkern__c++__OSValueObject.cpp.json')
            args[args.index(HEADER)]='build/kernel-cpp/value.h'
            return [*args,*DTOR],source
        if key=='iokit__Kernel__IONVRAM.cpp':
            args,source=platform(build,key,'build/kernel-cpp/'+key+'.h')
            return [args[0],*DTOR,*args[1:]],source
        report=json.loads((build/'kernel-cpp/report.json').read_text())
        if key=='bootstrap-kld':key='libsa__bootstrap.cpp'
        old,=[Path(p) for p,v in report.items() if Path(v['output']).name==key+'.o']
        if old.parent.name=='extra':
            args,source=load(build/'core'/(key+'.json'))
            return [*args,'-include',HEADER,*DTOR],source
        args,source=load(build/'platform'/(key+'.json'))
        if old.parent.name=='classes':args[args.index(HEADER)]=str(old.with_suffix('.h'))
        return [*args,*DTOR],source
    raise ValueError(f'no recipe for {member}')

def link_order(build,members):
    """Order objects as MakeInc.kernel does: by component, then conf/files.

    C++ constructors run in link order. IOService.cpp creates an OSData, so
    libkern's metaclasses must be constructed before any IOKit object.
    """
    components='osfmk bsd libkern iokit pexpert libsa security san'.split()
    position={}
    for component in components:
        for name in ('files','files.x86_64'):
            path=Path('src/xnu')/component/'conf'/name
            if not path.exists():continue
            for line in path.read_text().splitlines():
                unit=line.split()[0] if line.split() else ''
                if unit and not unit.startswith('#'):position.setdefault(unit,len(position))
    root=Path('src/xnu').resolve()
    def key(member):
        if member.name in ('cpu_memcmp_mask.o','cpu_copy_in_cksum.o'):unit='bsd/dev/i386/'+member.name[:-2]+'.s'
        elif member.name=='OSKext.o':unit='libkern/c++/OSKext.cpp'
        elif member.parent.name=='rootprobe':unit='iokit/bsddev/IOKitBSDInit.cpp'
        elif member.name.endswith('.iig.cpp.o'):unit='./DriverKit/'+member.name[:-2]
        else:
            source=Path(recipe(build,member)[1]).resolve()
            unit=source.relative_to(root).as_posix() if source.is_relative_to(root) else 'osfmk/'+source.name
        component='iokit' if unit.startswith('./') else unit.split('/')[0]
        return components.index(component),position.get(unit,len(position))
    require(members[-1].name=='lastkernelconstructor.o')
    return [*sorted(members[:-1],key=key),members[-1]]

def intel_recipes(build):
    """The archive members, including the Blade CPU record used by the link."""
    flags=json.loads((build/'entry/flags.json').read_text())
    sources={}
    for name in ('osfmk/i386','osfmk/x86_64','osfmk/kdp/ml'):
        for path in sorted((Path('src/xnu')/name).rglob('*.c')):sources.setdefault(path.stem,[]).append(path)
    result={}
    for name in subprocess.check_output(['llvm-ar','t',build/'blade-cpu/intel.a'],text=True).split():
        stem=name[:-2]
        if stem=='cpuid':
            result[name]=(build/'blade-cpu/cpuid.o',
                          [*flags,'-include','meta_features.h','-std=gnu17','-Isrc/xnu/osfmk/i386'],'build/blade-cpu/cpuid.c')
            continue
        dep=build/'entry'/(stem+'.d')
        found=[p for p in sources.get(stem,()) if f'{p.resolve()} ' in dep.read_text().replace('\\\n',' ')+' ']
        if not found:continue # assembly
        source,=found
        typed=['-include',str(Path('tools/typed_probe.h').resolve())] if stem in ('locks_i386','cpu_topology') else []
        result[name]=(build/'entry'/name,[*flags,*typed,'-include','meta_features.h','-std=gnu17'],str(source.resolve()))
    return result

def symbols(path,*options):
    return set(subprocess.check_output(['llvm-nm','-j',*options,path],text=True,stderr=subprocess.DEVNULL).splitlines())

def uses_sse(path):
    return bool(re.search(r'%[xyz]mm',subprocess.check_output(['llvm-objdump','-d','--no-show-raw-insn',path],text=True)))

def compile(args,source,obj):
    return subprocess.run([*args,'-c',source,'-o',obj],capture_output=True,text=True)

def rebuild(old,args,source,new):
    kld=old.name=='bootstrap-kld.o'
    check=new.with_suffix('.check')
    r=compile(args,source,check)
    require(r.returncode==0)
    if kld:check.write_bytes(bootstrap(check.read_bytes()))
    same=check.read_bytes()==old.read_bytes()
    check.unlink()
    if not same:return dict(state='recipe differs')
    sse=False
    r=compile([*args,*APPLE,*NO_SSE],source,new)
    if r.returncode and NEEDS_SSE.search(r.stderr):
        sse=True
        r=compile([*args,*APPLE],source,new)
    if r.returncode:
        return dict(state='compile failure',reason=next((l for l in r.stderr.splitlines() if 'error:' in l),r.stderr[:300]))
    if kld:new.write_bytes(bootstrap(new.read_bytes()))
    require(sse or not uses_sse(new))
    for variable in (False,True):
        if records(old,True,variable)!=records(new,True,variable):return dict(state='allocator records differ')
    if symbols(old,'--defined-only','--extern-only')!=symbols(new,'--defined-only','--extern-only'):
        return dict(state='exports differ')
    return dict(state='ok',sse=sse,input=digest(old),sha256=digest(new),
                imports=sorted(symbols(new,'-u')-symbols(old,'-u')))

def rebuilt(build):
    """Return the newest complete rebuild after checking every object digest."""
    for path in sorted(build.glob('kernel-flags-*/report.json'),key=lambda p:p.stat().st_mtime,reverse=True):
        report=json.loads(path.read_text())
        if all(item['state']=='ok' for item in report.values()):
            for name,item in report.items():require(digest(path.parent/name)==item['sha256'])
            return path.parent,report
    raise ValueError('Run tools/kernel_flags.py first')

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--jobs',type=int,default=12)
    options=parser.parse_args()
    os.umask(0o077)
    build=Path('build').resolve()
    out=Path(tempfile.mkdtemp(prefix='kernel-flags-',dir=build))
    print(out,flush=True)
    jobs={}
    for member in link_inputs(build,build/'iig-research'):
        if member.name in ('cpu_memcmp_mask.o','cpu_copy_in_cksum.o'):continue # assembly
        if member.parent.name=='rootprobe':continue # replaced by root_mount.py with the same flags
        jobs[str(member.relative_to(build))]=(member,*recipe(build,member))
    for name,(old,args,source) in intel_recipes(build).items():
        jobs['intel/'+name]=(old,args,source)
    def run(item):
        name,(old,args,source)=item
        new=out/name
        new.parent.mkdir(parents=True,exist_ok=True)
        try:return name,rebuild(old,args,source,new)
        except Exception as error:return name,dict(state='error',reason=f'{type(error).__name__} {error}'[:300])
    with ThreadPoolExecutor(options.jobs) as pool:report=dict(pool.map(run,jobs.items()))
    (out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    failures={k:v for k,v in report.items() if v['state']!='ok'}
    print(len(report)-len(failures),'of',len(report),'objects rebuilt')
    print('SSE kept:',[k for k,v in report.items() if v.get('sse')])
    print('New imports:',{k:v['imports'] for k,v in report.items() if v.get('imports')})
    for k,v in failures.items():print(k,v)
    raise SystemExit(bool(failures))

if __name__=='__main__':main()
