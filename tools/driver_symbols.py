"""Static comparison only. No extensions loaded, copied or patched."""
import json,plistlib,subprocess as sp,re
from pathlib import Path
from drivers import scan
from inspect_macho import inspect,require

def symbols(path,*flags):
    return sp.check_output(['llvm-nm','--arch=x86_64',*flags,path],text=True).splitlines()

def defined(path):
    return set(symbols(path,'-gj','--defined-only'))

def required(path):
    strong=set()
    weak=set()
    for line in symbols(path,'-m','-u'):
        m=re.fullmatch(r'\s*\(undefined\) (weak )?external (\S+)(?: \(.*\))?',line)
        if not m:raise ValueError(line[:140])
        (weak if m[1] else strong).add(m[2])
    return strong,weak

def reachable(graph,key):
    seen={key}
    queue=[key]
    while queue:
        for dep in graph[queue.pop()].get('dependencies',{}):
            if dep not in seen:
                seen.add(dep)
                queue.append(dep)
    return seen-{key}

def audit():
    root=Path.home()/'w/kdk-x86-kexts-25G342/System/Library/Extensions'
    kernel=Path('build/iig-research/kernel.layout-probe')
    info=inspect(str(kernel))
    require(info['sha256']==json.loads(kernel.with_name('kernel.json').read_text())['sha256'])
    exports=defined(kernel)
    raw=(kernel.parent/'symbolsets/symbolsets.plist').read_bytes()
    require(raw in kernel.read_bytes())
    stock=plistlib.loads((kernel.parent/'symbolsets/stock-unsupported.plist').read_bytes())
    stock_names={s.get('SymbolName') for s in stock['Symbols']}
    overlay=set(Path('patches/25G342-Unsupported.exports').read_text().splitlines())
    require(len(overlay)==2 and overlay<=exports and not overlay&stock_names)
    kpi={}
    for item in plistlib.loads(raw)['SymbolsSets']:
        allowed=set()
        for spec in item['Symbols']:
            if 'SymbolName' in spec:allowed.add(spec['SymbolName'])
            else:allowed.update(s for s in exports if s.startswith(spec['SymbolPrefix']))
        kpi[item['CFBundleIdentifier']]=allowed&exports
    graph=scan(root)
    definitions={}
    imports={}
    for name,item in graph.items():
        if item['state']!='Intel slice':continue
        p=root/item['path']
        binary=p.parent/'MacOS'/plistlib.loads(p.read_bytes())['CFBundleExecutable']
        require(binary.resolve().is_relative_to(root.resolve()) and inspect(str(binary))['sha256']==item['sha256'])
        definitions[name]=defined(binary)
        imports[name]=required(binary)
    whole=exports.union(*definitions.values())
    result={}
    for name,(strong,weak) in imports.items():
        deps=reachable(graph,name)
        available=set().union(*(definitions.get(dep,set()) for dep in deps),
                              *(kpi.get(dep,set()) for dep in graph[name]['dependencies']))
        stock_available=available-overlay
        result[name]=dict(stock_unavailable=sorted(strong-stock_available),required=len(strong),weak=len(weak),sha256=graph[name]['sha256'],
                          missing=sorted(strong-whole),outside_dependencies=sorted((strong-available)&whole),
                          weak_missing=sorted(weak-available))
    return dict(kernel=info['sha256'],build='25G342',drivers=result)

if __name__=='__main__':
    data=audit()
    Path('build/driver-symbols.json').write_text(json.dumps(data,indent=2))
    for key,row in data['drivers'].items():
        print(key,row['required'],len(row['missing']),len(row['outside_dependencies']),len(row['weak_missing']))
    print('unique missing',len(set().union(*(r['missing'] for r in data['drivers'].values()))))
