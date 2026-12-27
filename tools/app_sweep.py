#!/usr/bin/env python3
"""Opens apps one after another and says how each does: lives, crashes, stands still, shows a window. python3.12 tools/app_sweep.py SECONDS APP_PATH...
SWEEP_LIB=FOLDER:FOLDER tries other builds of our two translators, SWEEP_ENV='A=1 B=2' gives the app more words of its environment. Only programs it started itself are ended. Results: build/sweep/result.txt (appended); what the apps print goes to build/sweep/NAME.err (may hold account data: private)."""
import glob,os,plistlib,re,signal,subprocess,sys,time
W='build/sweep';R=[os.path.expanduser('~/Library/Logs/DiagnosticReports'),'/Library/Logs/DiagnosticReports']
def procs():
    o=subprocess.run(['ps','-Axo','pid=,time=,comm='],capture_output=True,text=True).stdout;d={}
    for l in o.splitlines():
        a=l.split(None,2)
        if len(a)==3:
            s=0
            for x in a[1].split(':'):s=s*60+float(x)
            d[int(a[0])]=(s,a[2])
    return d
def reports():return {f for d in R for f in glob.glob(d+'/*.ips')}
def one(app,seconds):
    name=os.path.basename(app)[:-4]
    try:exe=app+'/Contents/MacOS/'+plistlib.load(open(app+'/Contents/Info.plist','rb'))['CFBundleExecutable']
    except Exception as e:return f'{name:26s} no program file ({type(e).__name__})'
    exe=os.path.realpath(exe);was=procs()
    if any(c==exe for _,c in was.values()):return f'{name:26s} open already, left alone'
    before=reports();err=f'{os.getcwd()}/{W}/{name}.err'
    if os.path.exists(err):os.remove(err)
    t=time.time();r=subprocess.run(['open','-g','-F','-a',app,'--stderr',err]+(['--env','DYLD_LIBRARY_PATH='+os.environ['SWEEP_LIB']] if os.environ.get('SWEEP_LIB') else [])+[w for e in os.environ.get('SWEEP_ENV','').split() for w in ('--env',e)],capture_output=True,text=True)
    if r.returncode:return f'{name:26s} NOT OPENED: {r.stderr.strip()[-110:]}'
    pid=None;first=None;gone=None
    while time.time()-t<seconds:
        time.sleep(.4);p=procs()
        if pid is None:pid=next((i for i,(s,c) in p.items() if c==exe and i not in was),None)
        elif pid not in p:gone=time.time()-t;break
        elif first is None and '0x0' not in (x:=subprocess.run([W+'/windows',str(pid)],capture_output=True,text=True).stdout):first=time.time()-t
    p=procs();win=subprocess.run([W+'/windows',str(pid)],capture_output=True,text=True).stdout.strip() if pid in p else ''
    a=p.get(pid,(0,''))[0];state=''
    if pid is None:state='NEVER SEEN'
    elif gone:state=f'GONE after {gone:.1f} s'
    else:
        time.sleep(1.5);b=procs().get(pid,(a,''))[0];busy=(b-a)/1.5;state=f'lives, {b:.1f} s used, busy {100*busy:3.0f} %, window {"after %.1f s"%first if first else "NONE"}, {win}'
        os.kill(pid,signal.SIGTERM)
        for _ in range(12):
            time.sleep(.25)
            if pid not in procs():break
        else:os.kill(pid,signal.SIGKILL);state+=', had to be killed'
    new=sorted(os.path.basename(f) for f in reports()-before)
    try:said=len(re.findall('host fault|assertion failed|fatal error|unimplemented|undefined instruction',open(err,errors='replace').read()))
    except OSError:said=0
    return f'{name:26s} {state}'+(f' | reports: {", ".join(new)}' if new else '')+(f' | {said} faults said' if said else '')
if __name__=='__main__':
    for app in sys.argv[2:]:
        s=one(app,float(sys.argv[1]));print(s,flush=True);open(W+'/result.txt','a').write(time.strftime('%H:%M:%S ')+s+'\n')
