"""Generate isolated C++ layout probes from pinned declarations, never from a donor kernel."""
from layout_probe import cx,C,signature,Path,sp,json,re,require,sys
from inspect_macho import inspect
base=Path('build/platform')
out=Path('build/classes')
out.mkdir(exist_ok=True)
template=Path('tools/typed_cpp.h').read_text()
template=template.replace('namespace blade {',"""namespace blade {
template<class T> constexpr const char *type_name() {return __PRETTY_FUNCTION__;}
""")
def condition(name,size):
    if name.startswith('@'):
        ty=name[1:]
        require(re.fullmatch(r'[\w:]+|\(unnamed struct at [/\w.+-]+:\d+:\d+\)',ty))
        return f'!__builtin_strcmp(type_name<T>(),"const char *blade::type_name() [T = {ty}]") && sizeof(T)=={size}'
    return f'!__builtin_strcmp(name,"{name}") && sizeof(T)=={size}'

def compile_class(key,*,nvram=False):
    require(not nvram or key=='iokit__Kernel__IONVRAM.cpp')
    dest=Path('build/kernel-cpp') if nvram else out
    a=json.loads((base/(key+'.json')).read_text())
    require(a[0]=='clang' and a[-5]=='tools/typed_cpp.h' and a[-3].endswith('.cpp'))
    return derive_class(key,a,dest,(base/(key+'.log')).read_text(),nvram)

def derive_class(key,a,dest,log,nvram=False,driverkit=False):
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
            elif key.endswith('__OSArray.cpp') and d.kind==C.TYPEDEF_DECL and d.spelling=='ArrayPtrType' and cur.spelling=='OSArray':
                classes.setdefault('ArrayPtrType',[]).append(d.underlying_typedef_type)
            elif d.kind in (C.NAMESPACE,C.LINKAGE_SPEC):visit(d)
            elif d.kind in (C.CXX_METHOD,C.FUNCTION_DECL) and d.is_definition() and d.location.file and d.location.file.name==a[-3]:
                for local in d.walk_preorder():
                    if local.kind in (C.STRUCT_DECL,C.CLASS_DECL) and local.is_definition() and local.spelling:
                        types=classes.setdefault(local.spelling,[])
                        if local.type not in types:types.append(local.type)
    visit(unit.cursor)
    layouts={}
    for i in range(8):
        prev=len(layouts)
        for ty,name in re.findall(r'describe<([\w:]+)>\(&"((?:struct )?[\w:]+|typeof\(accountingList\[0\]\))"',log):
            if ty not in classes:continue
            if name=='T' or name.startswith('typeof('):name='@'+ty
            t,=classes[ty]
            entry=(t.get_size(),signature(t,nvram=nvram,driverkit=driverkit))
            require(layouts.setdefault(name,entry)==entry)
        if 'describe<OSTaggedSharedPtr<const OSMetaClassBase, OSCollection>>(&"ArrayPtrType"' in log:
            t,=classes['ArrayPtrType']
            require(t.get_size()==8 and signature(t)=='1')
            layouts['ArrayPtrType']=(8,'1')
        for ty in re.findall(r'describe<(\(unnamed struct at [^>]+\))>\(&"T"',log):
            if ty in classes:
                t,=classes[ty]
                layouts['@'+ty]=(t.get_size(),signature(t))
        if len(layouts)==prev:break
        lines=['    if constexpr (__is_same(T,unsigned char[16])) return {4,"22"};']
        for name,(size,sig) in sorted(layouts.items()):
            mask=sum(1<<int(x) for x in set(sig))
            lines.append(f'    if ({condition(name,size)}) return {{{mask},"{sig}"}};')
        h=dest/(key+'.h')
        h.write_text(template[template.index("namespace blade"):template.index('#define SITE')]+ '\n'.join(lines)+'\n'+template[template.index('    __builtin_trap();'):])
        obj=dest/(key+'.o')
        if nvram and i==0:a[1:1]=['-fno-c++-static-destructors','-fapple-kext','-mllvm','-disable-atexit-based-global-dtor-lowering']
        a[-5]=str(h)
        a[-1]=str(obj)
        r=sp.run(a,capture_output=True,text=True)
        log=r.stderr
        (dest/(key+'.log')).write_text(log)
        if not r.returncode:
            return dict(layouts=layouts,sha256=inspect(str(obj))['sha256'])
    raise ValueError('unsupported layout '+str(sorted(set(re.findall(r'describe<([^>]+)>',log)))[:4]))
if __name__=='__main__':
    for key in sys.argv[1:]:
        try:print(key,json.dumps(compile_class(key)),flush=True)
        except (ValueError,RuntimeError) as e:print(key,'unresolved',str(e)[:170],flush=True)
