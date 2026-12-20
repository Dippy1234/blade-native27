"""List the desktop collection's drivers that can wait for a service, and mentions of an embedded controller or SMC."""
import sys,re,subprocess,plistlib
from concurrent.futures import ThreadPoolExecutor


from drivers import scan,DESKTOP_PROVIDERS
from collection_probe import ROOT
g=scan(ROOT,extra=DESKTOP_PROVIDERS)
W=r'waitForMatchingService|waitForService|waitForResource|waitQuiet|addNeededResource'
def look(item):
    k,r=item
    if r.get('state')!='Intel slice':return
    pl=ROOT/r['path'];info=plistlib.loads(pl.read_bytes());exe=info['CFBundleExecutable']
    b=pl.parent/'MacOS'/exe if pl.parent.name=='Contents' else pl.parent/exe
    raw=b.read_bytes()
    t=subprocess.run(['llvm-objdump','--arch=x86_64','-d','--demangle','--no-show-raw-insn',str(b)],capture_output=True,text=True).stdout.splitlines()
    rel=subprocess.run(['llvm-objdump','--macho','--arch=x86_64','-r','--demangle',str(b)],capture_output=True,text=True).stdout
    sites={int(m[1],16) for m in re.finditer(rf'^([0-9a-f]+)\s.*(?:{W})',rel,re.M)}
    fn='';out=[]
    for i,l in enumerate(t):
        m=re.match(r'[0-9a-f]+ <(.*)>:',l)
        if m:fn=m[1];continue
        m=re.match(r'\s*([0-9a-f]+):',l)
        if m and int(m[1],16)+1 in sites:
            back=' '.join(t[max(0,i-8):i])
            out.append((fn.split('(')[0][-60:],'FOREVER' if '$-0x1, %rsi' in back else 'other'))
    pers=[(p.get('IOClass'),p.get('IOResourceMatch')) for p in (info.get('IOKitPersonalities') or {}).values() if isinstance(p,dict) and p.get('IOProviderClass')=='IOResources']
    return k,out,b'PNP0C09' in raw,b'AppleSMC\0' in raw,pers,len(sites)
with ThreadPoolExecutor(8) as p:rows=[r for r in p.map(look,g.items()) if r]
print(len(rows),'drivers scanned')
for k,out,ec,smc,pers,n in sorted(rows):
    if n or ec or smc:print(f'{k} | EC {ec} SMC {smc} | waits {n}: {out[:6]} | on IOResources: {pers[:4]}')
