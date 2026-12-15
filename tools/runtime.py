"""Verify offline 26B131 inputs. Never invoke any runtime helper."""
from pathlib import Path
import json,hashlib,stat,collections
from inspect_macho import inspect,require
base=Path.home()/'macos27'
def regular(root,name):
    p=root/name
    require(p.resolve().is_relative_to(root.resolve()) and stat.S_ISREG(p.lstat().st_mode))
    return p
def locate(name):
    for prefix,key,folder in [('System/Volumes/Preboot/Cryptexes/App/','app','app'),('System/Volumes/Preboot/Cryptexes/OS/','os','sos'),('','sys','new')]:
        if name.startswith(prefix):
            rel=name[len(prefix):]
            return regular(base/'root'/folder,rel),regular(base/'work/ov'/key,rel)
def arch(d):
    return [s.get('arch') for s in d.get('slices',[d])]
def audit():
    root=base/'runtime/payload/embed'
    manifest=json.loads(regular(root,'manifest.json').read_text())
    require(len(manifest['files'])==963 and len({x['path'] for x in manifest['files']})==963)
    rows=[]
    for entry in manifest['files']:
        row=dict(path=entry['path'])
        try:
            src,dst=locate(entry['path'])
            a,b=inspect(str(src)),inspect(str(dst))
            with regular(root,entry['stub']).open('rb') as f:
                digest=hashlib.file_digest(f,'sha256').hexdigest()
            row.update(source=arch(a),result=arch(b),source_hash=a['sha256'],result_hash=b['sha256'],stub_hash=digest)
            row['verified']=(a['sha256'],b['sha256'],digest)==tuple(entry[k+'_sha256'] for k in ('source','result','stub')) and 'x86_64' in arch(b)
        except (ValueError,OSError) as e:
            row.update(verified=False,error=str(e))
        rows.append(row)
    Path('private/runtime.json').write_text(json.dumps(rows,indent=2))
    print(collections.Counter((r['verified'],'x86_64' in r.get('source',[])) for r in rows))
    require(all(r['verified'] for r in rows))
if __name__=='__main__':audit()
