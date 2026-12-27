"""tools/clean_old.sh: what must stay stays, and listing deletes nothing."""
import json,os,subprocess,tempfile,unittest
from pathlib import Path
class Clean(unittest.TestCase):
    def test_keep(self):
        with tempfile.TemporaryDirectory() as t:
            b=Path(t)/'build';b.mkdir();(b/'trial-26C91').mkdir();(b/'trial-26C91/trial.json').write_text(json.dumps({'kernel':'surface-mount-staged00'}))
            def mk(n,k):(b/n).mkdir();os.utime(b/n,(k,k))
            mk('surface-mount-staged00',1);mk('surface-mount-eoka7cit',2)
            for i in range(14):mk(f'surface-mount-build{i:03d}',1000+i)
            mk('trial-26C91-surface-mount-build000',5);mk('trial-26C91-surface-mount-build013',5)
            for i in range(9):mk(f'main-backup-2026122{i}-000000',5);mk(f'stick-backup-2026122{i}-000000',5)
            mk('ready-new',5);mk('27.3.1',5);mk('stick-safe',5);mk('ready-26C91',5)
            os.utime(b/'surface-mount-staged00',(1,1));run=lambda *a:subprocess.run(['/bin/bash','tools/clean_old.sh',*a],env={**os.environ,'BLADE_TEST':t},capture_output=True,text=True)
            all_=set(os.listdir(b));r=run();self.assertEqual(r.returncode,0,r.stderr);self.assertEqual(set(os.listdir(b)),all_)
            r=run('--delete');self.assertEqual(r.returncode,0,r.stderr);gone=all_-set(os.listdir(b))
            self.assertEqual(gone,{f'surface-mount-build{i:03d}' for i in range(4)}|{'trial-26C91-surface-mount-build000','ready-new'}|{f'main-backup-2026122{i}-000000' for i in (1,2,3)}|{f'stick-backup-2026122{i}-000000' for i in range(1,7)})
if __name__=='__main__':unittest.main()
