"""Build the pinned DEVELOPMENT x86_64 MacOSX symbol sets for the research link."""
from pathlib import Path
import plistlib,subprocess as sp
from inspect_macho import require

def generate(out):
    config=Path('src/xnu/config')
    dest=out/'symbolsets'
    dest.mkdir(exist_ok=True)
    version=Path('build/native-extra/xnuVersion').read_text().strip()
    require(version=='25.5.0')
    inputs=[]
    sets=[]
    for comp in 'BSDKernel IOKit Libkern Mach MACFramework Unsupported Private Kasan Kcov'.split():
        if comp in ('Kasan','Kcov'):
            sources=[config/(comp+'_disabled.exports')]
        else:
            sources=[config/(comp+s) for s in ('.exports','.x86_64.exports','.x86_64.MacOSX.exports')]
            if not sources[-1].exists():sources.pop()
        info=config/'System.kext/PlugIns'/(comp+'.kext')/'Info.plist'
        text=info.read_text().replace('###KERNEL_VERSION_LONG###',version).replace('###KERNEL_VERSION_SHORT###',version)
        require('###' not in text)
        stamped=dest/(comp+'.plist')
        stamped.write_text(text)
        normalized=[]
        for src in sources:
            # The Apple plist script requires a leading underscore immediately after ':'.
            txt='\n'.join(':'.join(s.strip() for s in line.split(':')) for line in src.read_text().splitlines())
            p=dest/src.name
            p.write_text(txt+'\n')
            normalized.append(p)
        if comp=='Unsupported':
            # Research variant only. The stock tables are retained for comparison.
            stock=dest/'stock-unsupported.plist'
            sp.run(['bash',config/'generate_symbolset_plist.sh',stock,stamped,*normalized],check=True)
            normalized.append(Path('patches/25G342-Unsupported.exports'))
        result=dest/(comp+'.symbolset.plist')
        sp.run(['bash',config/'generate_symbolset_plist.sh',result,stamped,*normalized],check=True)
        sets.append(result)
        inputs.extend(normalized)
    inputs.append(config/'Unused.exports')
    merged=dest/'symbolsets.plist'
    sp.run(['bash',config/'generate_combined_symbolsets_plist.sh',merged,*sets],check=True)
    data=plistlib.loads(merged.read_bytes())
    require(len(data['SymbolsSets'])==9 and all(d['CFBundleVersion']==version for d in data['SymbolsSets']))
    merged.write_bytes(plistlib.dumps(data,fmt=plistlib.FMT_BINARY))
    alias=dest/'all-alias.exp'
    sp.run(['bash',config/'generate_linker_aliases.sh',alias,*inputs],check=True)
    sp.run(['bash',config/'generate_linker_exports.sh',dest/'all-kpi.exp',*inputs],check=True)
    return alias,merged
