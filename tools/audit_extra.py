"""Compare emitted records with the owner's kernel. No missing data counts as a match."""
from pathlib import Path
from verify_types import records
from inspect_macho import require,inspect
import json
root=Path('build/extra')
kernel=Path('../macos27/root/new/System/Library/Kernels/kernel')
units='processor kalloc task thread kern_exec vfs_subr IOStartIOKit IOService'.split()
def audit():
    refs=[records(kernel,True,var) for var in (False,True)]
    report={}
    for unit in units:
        path=root/(unit+'.o')
        meta=inspect(str(path))
        require(meta['arch']=='x86_64' and meta['filetype']==1)
        results=[]
        for var in (False,True):
            for key,vals in records(path,True,var).items():
                ref=refs[var].get(key,set())
                results.append(dict(name=key,variable=var,actual=sorted(vals,key=str),
                                    reference=sorted(ref,key=str),match=vals<=ref))
        state='absent' if not results else 'match' if all(x['match'] for x in results) else 'different'
        report[unit]=dict(state=state,records=results,sha256=meta['sha256'])
    return report
if __name__=='__main__':
    report=audit()
    Path('private/allocator-audit.json').write_text(json.dumps(report,indent=2))
    for u,d in report.items():
        print(u,d['state'],len(d['records']),[r['name'] for r in d['records'] if not r['match']])
    require({u for u,d in report.items() if d['state']=='match'}=={'thread','processor'})
