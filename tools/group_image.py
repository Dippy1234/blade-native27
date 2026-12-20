"""Build an offline, private EFI test image from the owner's inactive stage-one or stage-two APFS partition.

Stage two adds 39 libraries, the arm64e shared cache and the WindowServer shims. loginwindow needs them.
"""
import argparse,os,shutil,json,subprocess as sp,fcntl,tempfile
from pathlib import Path
from system_image import BASE,START,ESP,APFS,layout,source,system,regular,require,finish,stream

def stamp(f):
    s=os.fstat(f.fileno())
    return s.st_dev,s.st_ino,s.st_size,s.st_mtime_ns,s.st_ctime_ns

def prepare_group(stage=1):
    os.umask(0o077)
    path=BASE/f'disk/stage{stage}.raw'
    with regular(source()) as orig:
        expected=system(orig,0,os.fstat(orig.fileno()).st_size)
    with regular(path) as src:
        fcntl.lockf(src,fcntl.LOCK_SH|fcntl.LOCK_NB)
        before=stamp(src)
        require(before[2]==100<<30)
        tab=json.loads(sp.check_output(['sfdisk','--json',path]))['partitiontable']
        require(tab['label']=='gpt' and tab['sectorsize']==512)
        esp,part=tab['partitions']
        require(esp['type'].upper()==ESP and part['type'].upper()==APFS)
        require((part['start'],part['size'])==(411648,209301504))
        begin,size=part['start']*512,part['size']*512
        meta=system(src,begin,size)
        require(meta['grouped'] and 'members' in meta)
        require(all(meta[k]==expected[k] for k in ('container','volume')))
        require(shutil.disk_usage('build').free>size+(8<<30))
        out=Path(tempfile.mkdtemp(dir='build',prefix='system-26B131-group-'))
        print(out,flush=True)
        img=out/'disk.img'
        with img.open('xb') as f:f.truncate(100<<30)
        spec=f"""label: gpt
start=2048,size=131072,type={ESP},name=BladeProbe
start={START},size={size//512},type={APFS},name=GroupProbe
"""
        sp.run(['sfdisk','--no-reread','--no-tell-kernel',img],input=spec,text=True,check=True)
        ids=layout(img,size)
        require(set(ids.values()).isdisjoint({meta['volume'],part['uuid'].upper(),esp['uuid'].upper()}))
        with img.open('r+b') as f:
            src.seek(begin)
            f.seek(START*512)
            digest=stream(src,size,f,sparse=True)
            f.flush()
            require(before==stamp(src) and system(f,START*512,size)==meta)
        report=dict(build='26B131',source=path.name,**ids,**meta,system_sha256=digest,installed=False,transfer=False)
        (out/'system.json').write_text(json.dumps(report,indent=2))
        print('Grouped partition copied, awaiting complete readback',flush=True)
        return out

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--stage',type=int,choices=(1,2),default=1)
    finish(prepare_group(parser.parse_args().stage))
