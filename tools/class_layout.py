"""Generate isolated C++ layout probes from pinned declarations, never from a donor kernel."""
from layout_probe import cx,C,signature,Path,sp,json,re,require,sys
from inspect_macho import inspect
base=Path('build/platform')
out=Path('build/classes')
out.mkdir(exist_ok=True)
template=Path('tools/typed_cpp.h').read_text()
def compile_class(key):
    a=json.loads((base/(key+'.json')).read_text())
    require(a[0]=='clang' and a[-5]=='tools/typed_cpp.h' and a[-3].endswith('.cpp'))
    cdefs=Path('src/xnu/bsd/sys/cdefs.h').resolve()
    text=cdefs.read_text()
    for semantic in ('ptr','data','dual'):
        macro='#define __kernel_'+semantic+'_semantics'
        text=text.replace(macro+'\n',macro+' __attribute__((annotate("blade_'+semantic+'")))\n')
    args=a[1:-6]+['-D__builtin_xnu_type_summary(T)=4','-D__builtin_xnu_type_signature(T)=""','-D__builtin_xnu_types_compatible(A,B)=__is_same(A,B)']
    unit=cx.Index.create().parse(a[-3],args=args,unsaved_files=[(str(cdefs),text)])
    errors=[str(d) for d in unit.diagnostics if d.severity>=3]
    if errors:raise ValueError(errors[:1])
    classes={}
    def visit(cur):
        for d in cur.get_children():
            if d.kind in (C.CLASS_DECL,C.STRUCT_DECL) and d.is_definition():
                classes.setdefault(d.type.spelling,[]).append(d.type)
                visit(d)
            elif d.kind in (C.NAMESPACE,C.LINKAGE_SPEC):visit(d)
    visit(unit.cursor)
    log=(base/(key+'.log')).read_text()
    layouts={}
    for i in range(8):
        prev=len(layouts)
        for ty,name in re.findall(r'describe<([\w:]+)>\(&"((?:struct )?[\w:]+)"',log):
            if ty not in classes or name=='T':continue
            t,=classes[ty]
            entry=(t.get_size(),signature(t))
            require(layouts.setdefault(name,entry)==entry)
        if len(layouts)==prev:break
        lines=[]
        for name,(size,sig) in sorted(layouts.items()):
            mask=sum(1<<int(x) for x in set(sig))
            lines.append(f'    if (!__builtin_strcmp(name,"{name}") && sizeof(T)=={size}) return {{{mask},"{sig}"}};')
        h=out/(key+'.h')
        h.write_text(template[template.index("namespace blade"):template.index('#define SITE')]+ '\n'.join(lines)+'\n'+template[template.index('    __builtin_trap();'):])
        obj=out/(key+'.o')
        a[-5]=str(h)
        a[-1]=str(obj)
        r=sp.run(a,capture_output=True,text=True)
        log=r.stderr
        (out/(key+'.log')).write_text(log)
        if not r.returncode:
            return dict(layouts=layouts,sha256=inspect(str(obj))['sha256'])
    raise ValueError('unsupported layout '+str(sorted(set(re.findall(r'describe<([^>]+)>',log)))[:4]))
if __name__=='__main__':
    for key in sys.argv[1:]:
        try:print(key,json.dumps(compile_class(key)),flush=True)
        except (ValueError,RuntimeError) as e:print(key,'unresolved',str(e)[:170],flush=True)
