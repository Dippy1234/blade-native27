"""Generate only the pseudo-device table described by SETUP/config/{doconf,mkioconf.c}."""
from pathlib import Path
import json,re,subprocess as sp
from inspect_macho import require,inspect

def devices(text):
    groups={}
    for key,values in re.findall(r'^#\s*(\w+)\s*=\s*\[([^\]\n]*)\]',text,re.M):
        groups.setdefault(key,[]).extend(values.split())
    require('DEVELOPMENT' in groups)
    def expand(key,stack):
        require(key not in stack)
        if key not in groups:return {key}
        return set().union(*(expand(child,stack|{key}) for child in groups[key]))
    choices=expand('DEVELOPMENT',set())
    selected={}
    for line in text.splitlines():
        if not line.startswith('pseudo-device'):continue
        decl,_,comment=line.partition('#')
        fields=decl.split()
        if 'init' not in fields:continue
        require(len(fields)==5 and fields[3]=='init' and re.fullmatch(r'\w+',fields[4]))
        if comment.strip():
            match=re.fullmatch(r'\s*<([\w,]+)>\s*',comment)
            require(match)
            if choices.isdisjoint(match[1].split(',')):continue
        require(fields[1] not in selected)
        selected[fields[1]]=(max(1,int(fields[2])),fields[4])
    require(selected.get('pty')==(128,'pty_init'))
    return selected

if __name__=='__main__':
    b=Path('build')
    out=b/'kernel-cpp'
    out.mkdir(exist_ok=True)
    entries=devices('\n'.join((Path('src/xnu/config')/p).read_text() for p in ('MASTER','MASTER.x86_64')))
    src=out/'ioconf.c'
    obj=src.with_suffix('.o')
    src.write_text('#include <dev/busvar.h>\n'+
        ''.join(f'extern int {fn}(int);\n' for n,fn in entries.values())+
        'struct pseudo_init pseudo_inits[] = {\n'+
        ''.join(f'    {{{n}, {fn}}},\n' for n,fn in entries.values())+'    {0, 0},\n};\n')
    a=json.loads((b/'core/bsd_init.json').read_text())
    require(a[0]=='clang' and a[-3].endswith('/bsd_init.c'))
    sp.run([*a[:-4],'-c',src,'-o',obj],check=True)
    def imports(path):
        return set(sp.check_output(['llvm-nm','-uj',path],text=True).splitlines())
    ref=Path.home()/'w/dvm/out/x12377/build/xnu/x86-obj/DEVELOPMENT_X86_64/bsd/DEVELOPMENT/ioconf.o'
    require(imports(obj)==imports(ref)=={'_'+fn for n,fn in entries.values()})
    obj.with_suffix('.json').write_text(json.dumps(dict(entries=entries,sha256=inspect(str(obj))['sha256']),indent=2))
    print(len(entries),'initializers checked')
