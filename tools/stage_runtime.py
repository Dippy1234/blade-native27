"""Stage verified system, cryptex and runtime files independently, without mounting volumes."""
import hashlib,json,os,plistlib,shutil,tempfile
from pathlib import Path
from runtime import regular,base
from inspect_macho import require
def digest(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def destination(name):
    group,sep,rel=name.partition('/')
    require(sep and group in ('sys','os','app','new') and all(c not in ('','.','..') for c in rel.split('/')))
    if group=='new':require(rel.startswith(('usr/lib/hao/','System/Library/LaunchDaemons/')) or rel=='usr/libexec/hao')
    return Path({'sys':'SystemRoot','new':'RuntimeAdditions','os':'CryptexOS','app':'CryptexApp'}[group])/rel
def stage():
    os.umask(0o077)
    version=plistlib.loads(regular(base/'root/new','System/Library/CoreServices/SystemVersion.plist').read_bytes())
    require(version['ProductBuildVersion']=='26B131')
    root=base/'work/ov'
    rows=json.loads(Path('private/runtime.json').read_text())
    approved={r['result_hash'] for r in rows if r['verified']}
    require(len(rows)==963 and all(r['verified'] for r in rows))
    target=Path(tempfile.mkdtemp(dir='build',prefix='runtime-26B131-'))
    print(target,flush=True)
    manifest={}
    for line in regular(root,'sums').read_text().splitlines():
        expected,name=line.split('  ',1)
        dest=destination(name)
        if name=='sys/usr/lib/dyld':require(expected==digest(base/'t4/dyld'))
        elif not name.startswith('new/'):require(expected in approved)
        p=regular(root,name)
        q=target/dest
        q.parent.mkdir(parents=True,exist_ok=True)
        with p.open('rb') as f,q.open('xb') as out:shutil.copyfileobj(f,out,1<<20)
        require(digest(q)==expected)
        manifest[str(dest)]=dict(sha256=expected,observed_mode=oct(p.stat().st_mode&0o777))
    require(len(manifest)==2872)
    for r in rows:
        name=r['path']
        for prefix,group in [('System/Volumes/Preboot/Cryptexes/App/','app'),('System/Volumes/Preboot/Cryptexes/OS/','os'),('','sys')]:
            if name.startswith(prefix):
                require(manifest[str(destination(group+'/'+name[len(prefix):]))]['sha256']==r['result_hash'])
                break
    (target/'verified.json').write_text(json.dumps(manifest,indent=2))
    print(len(manifest),'verified files')
if __name__=='__main__':stage()
