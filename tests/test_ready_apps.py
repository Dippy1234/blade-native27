import os,plistlib,subprocess,tempfile,unittest
from pathlib import Path
class Ready(unittest.TestCase):
    def run_it(self,*a,**e):return subprocess.run(['/bin/bash','tools/ready_apps.sh',*a],capture_output=True,text=True,env={**os.environ,**e})
    def tree(self,t):
        t=Path(t);v=t/'v ol';f=t/'from';f.mkdir()
        for d in('Library/Apple/usr','Library/LaunchDaemons','Library/Application Support/Other','Applications/New.app','Users/ann/Applications'):(v/d).mkdir(parents=True)
        for n in 'ab':(f/f'{n}.aot').write_bytes(n.encode()*50)
        return v,f,dict(BLADE_TEST_VOLUME=str(v),BLADE_TEST_FROM=str(f))
    def test_put_and_undo(self):
        with tempfile.TemporaryDirectory() as t:
            v,f,e=self.tree(t);before=sorted(map(str,v.rglob('*')))
            r=self.run_it('--check',**e);self.assertIn('Installed now: no',r.stdout);self.assertEqual(before,sorted(map(str,v.rglob('*'))))
            for _ in 1,2:r=self.run_it(**e);self.assertEqual(r.returncode,0,r.stdout+r.stderr)
            self.assertEqual((v/'Library/Apple/usr/lib/hao/aot/b.aot').read_bytes(),b'b'*50);self.assertEqual((v/'Library/Apple/usr/lib/hao/aot/a.aot').stat().st_mode&0o777,0o644)
            j=plistlib.loads((v/'Library/LaunchDaemons/local.blade.translate.plist').read_bytes());self.assertTrue((v/j['ProgramArguments'][1].lstrip('/')).exists())
            r=self.run_it('--undo',**e);self.assertEqual(r.returncode,0,r.stderr);self.assertEqual(before,sorted(map(str,v.rglob('*'))))
    def test_link_is_refused(self):
        with tempfile.TemporaryDirectory() as t:
            v,f,e=self.tree(t);(v/'Library/Apple/usr/lib').symlink_to(t);r=self.run_it(**e);self.assertNotEqual(r.returncode,0);self.assertIn('is a link',r.stdout)
    def test_job(self):
        with tempfile.TemporaryDirectory() as t:
            v,f,e=self.tree(t);h=Path(t)/'hao';h.write_text(f'#!/bin/bash\nprintf "%s|" "$@" >> "{t}/calls"; echo >> "{t}/calls"\n');h.chmod(0o755)
            r=subprocess.run(['/bin/bash','tools/translate_ahead.sh'],env=dict(os.environ,BLADE_HAO=str(h),BLADE_ROOT=str(v),BLADE_WAIT='0'),capture_output=True,text=True)
            self.assertEqual((r.returncode,r.stderr),(0,''));c=(Path(t)/'calls').read_text().splitlines()
            self.assertEqual(c,[f'--aot|--cache|{v}/Library/Apple/usr/lib/hao/aot|',f'--aot|--cache|{v}/Library/Apple/usr/lib/hao/aot|{v}/Applications|{v}/Users/ann/Applications|'])
            self.assertEqual(subprocess.run(['/bin/bash','tools/translate_ahead.sh'],env={'BLADE_HAO':'/nowhere'}).returncode,0)
if __name__=='__main__':unittest.main()
