"""After micron_stage.py: make the staged kernel the installer's newest. The one before it gets its own prefix.

python3 -I tools/register_kernel.py NEW_PREFIX_ LAST_PREFIX_ "comment", from the project folder.
"""
import json,os,shutil,sys
from pathlib import Path
new,last,note=sys.argv[1:]
j=json.load(open('build/micron-stage/build.json'))
P=[l for l in open('tools/micron_stage.py') if l.startswith('PAIRED=')][0].split("'")[1]
p='tools/install_survey.py';s=open(p).read();assert new not in s and j['entry_sha256'] not in s
q='tests/test_micron.py';t=open(q).read()
i=s.index("KERNEL_CHECK='");k=s.index('\n',s.index("KERNEL_COLLECTION='"))
s=s[:i]+s[i:k].replace('KERNEL_',new)+f"\n# {note}\nKERNEL_CHECK='{j['check_sha256']}'\nKERNEL_ENTRY='{j['entry_sha256']}'\nKERNEL_COLLECTION='{j['collection_sha256']}'"+s[k:]
for a,b in ((f'{last}ENTRY,KERNEL_CHECK)',f'{last}ENTRY,{new}CHECK,{new}ENTRY,KERNEL_CHECK)'),(f'{last}COLLECTION,KERNEL_COLLECTION)',f'{last}COLLECTION,{new}COLLECTION,KERNEL_COLLECTION)')):
    assert s.count(a)==1,a;s=s.replace(a,b)
a=f'survey.{last}ENTRY,survey.KERNEL_CHECK))';assert t.count(a)==1
t=t.replace(a,f'survey.{last}ENTRY,survey.{new}CHECK,survey.{new}ENTRY,survey.KERNEL_CHECK))')
a=t.index('def launcher(self');t=t[:a]+t[a:].replace(f'survey.{last}',f'survey.{new}')
for sha,src,name in ((j['check_sha256'],'build/micron-stage/CHECK.EFI','BOOTX64.EFI'),(j['entry_sha256'],'build/micron-stage/APFS-ENTRY.EFI','BOOTX64.EFI'),(j['collection_sha256'],P+'/collection/zero-slide.bin','FLAT.BIN')):
    d=Path('private/confirmed-surveys')/sha;d.mkdir(mode=0o700,exist_ok=True);shutil.copyfile(src,d/name);os.chmod(d/name,0o600)
open(p,'w').write(s);open(q,'w').write(t)
print('registered',j['entry_sha256'][:8])
