"""tools/app_list.sh on a pretend volume: only the app lists are renamed, and --undo brings them back."""
import os,subprocess,tempfile,unittest
from pathlib import Path
class AppList(unittest.TestCase):
    def test_aside_and_back(self):
        with tempfile.TemporaryDirectory() as t:
            t=Path(t);dv=t/'private/var/folders/bb/x y/0/com.apple.LaunchServices.dv';dv.mkdir(parents=True);other=dv.parent/'other';other.mkdir()
            for f in (dv/'a-v2.csstore',dv/'System a.csstore',dv/'keep.txt',other/'b.csstore'):f.write_text(f.name)
            state=lambda:sorted((p.relative_to(t).as_posix(),p.read_text()) for p in t.rglob('*') if p.is_file());before=state()
            run=lambda *a:subprocess.run(['bash','tools/app_list.sh',*a],env={**os.environ,'BLADE_TEST_VOLUME':str(t)},capture_output=True,text=True)
            r=run();self.assertEqual(r.returncode,0,r.stdout+r.stderr);self.assertEqual(sorted(p.name for p in dv.iterdir()),['System a.csstore.before-blade','a-v2.csstore.before-blade','keep.txt'])
            self.assertTrue((other/'b.csstore').exists());self.assertNotEqual(run().returncode,0)
            (dv/'a-v2.csstore').write_text('new');r=run('--undo');self.assertEqual(r.returncode,0,r.stdout+r.stderr);self.assertEqual(state(),before)
if __name__=='__main__':unittest.main()
