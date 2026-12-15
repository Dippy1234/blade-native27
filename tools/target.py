"""Report only. Never opens a device. Absence of evidence fails closed."""
import json,subprocess,os
from pathlib import Path
def walk(d):
    yield d
    for child in d.get('children',[]):yield from walk(child)

def reasons(d,all_disks,protected,complete):
    errors=set()
    if not complete:errors.add('incomplete visibility')
    if d['type']!='disk' or d.get('tran')!='usb':errors.add('internal or transport unverified')
    serial=(d.get('serial') or '').strip()
    if not serial.strip('0') or not d.get('ids') or not d.get('model'):errors.add('missing identity')
    if sum(x.get('serial')==serial for x in all_disks)!=1:errors.add('ambiguous identity')
    for v in walk(d):
        if v['name'] in protected or v['name']=='nvme0n1':errors.add('protected ancestry')
        if v.get('type') not in ('disk','part') or v.get('holders',True):errors.add('mapped or held')
        if any(v.get('mountpoints') or []):errors.add('mounted')
        if v.get('swap'):errors.add('swap')
        if v.get('ro'):errors.add('read only')
    return sorted(errors)

def proposal(disks,identity,protected,complete):
    hits=[d for d in disks if identity in d.get('ids',[])]
    return len(hits)==1 and not reasons(hits[0],disks,protected,complete)

def capture():
    def cmd(*args):return subprocess.check_output(args,text=True).strip()
    disks=json.loads(cmd('lsblk','--json','--bytes','-o','NAME,MAJ:MIN,PKNAME,TYPE,SIZE,MODEL,SERIAL,WWN,TRAN,LABEL,FSTYPE,MOUNTPOINTS,RO'))['blockdevices']
    links=Path('/dev/disk/by-id')
    complete=links.is_dir()
    protected={'nvme0n1'}
    names={d['maj:min']:d['name'] for root in disks for d in walk(root)}
    for path in ['/',Path.home(),'/boot','/boot/efi','/efi',Path.cwd(),Path.home()/'macos27/laptop',Path.home()/'macos27/work/try273',Path.home()/'xnulinux',Path.home()/'xnu86-kit']:
        if not Path(path).exists():
            if path not in ('/boot/efi','/efi'):complete=False
            continue
        dev=cmd('findmnt','-nro','MAJ:MIN','-T',path)
        if dev not in names:complete=False
        else:protected.add(names[dev])
    swaps={os.path.realpath(line.split()[0]) for line in Path('/proc/swaps').read_text().splitlines()[1:]}
    if swaps-{os.path.realpath('/dev/'+n) for n in names.values()}:complete=False
    for root in disks:
        for d in walk(root):
            name=d['name']
            d['swap']='/dev/'+name in swaps
            d['ids']=[a.name for a in links.glob('*') if a.is_symlink() and os.path.realpath(a)=='/dev/'+name]
            try:d['holders']=os.listdir('/sys/class/block/'+name+'/holders')
            except OSError:complete=False
    for root in disks:
        root['reject']=reasons(root,disks,protected,complete)
        for v in walk(root):
            v['serial']='***'+(v.get('serial') or '')[-3:] if len(v.get('serial') or '')>6 else 'masked or unavailable'
            v['stable_links']=len(v.pop('ids'))
            del v['wwn']
            v['mounted']=any(v.pop('mountpoints') or [])
    return disks
if __name__=='__main__':print(json.dumps(capture(),indent=2))
