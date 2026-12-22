"""tools/remove_old.sh on two pretend volumes: what it lists, and that only the exact word goes on."""
import os,subprocess,tempfile,unittest
from pathlib import Path
class Remove(unittest.TestCase):
    def run_it(self,*args,word=''):
        with tempfile.TemporaryDirectory() as d:
            for side,names in (('old',('a','Pictures/P.photoslibrary/x','only')),('new',('a',))):
                for n in names:
                    p=Path(d)/side/'Users/dippy'/n;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(n)
            r=subprocess.run(['bash','tools/remove_old.sh',*args],input=word,text=True,capture_output=True,env=dict(os.environ,BLADE_TEST_OLD=d))
            return r,(Path(d)/'old-system-look.txt').read_text().split('\n')[:-1]
    def test_looks(self):
        r,found=self.run_it();self.assertEqual(r.returncode,0,r.stderr);self.assertIn('nothing was changed',r.stdout);self.assertIn('P.photoslibrary',r.stdout)
        self.assertEqual(found,['Users/dippy/Pictures/P.photoslibrary/x','Users/dippy/only'])
    def test_words(self):
        for word in ('','yes\n','wipe\n'):
            r,_=self.run_it('--wipe',word=word);self.assertNotEqual(r.returncode,0);self.assertNotIn('would delete',r.stdout)
        self.assertIn('would delete',self.run_it('--wipe',word='WIPE\n')[0].stdout)
if __name__=='__main__':unittest.main()
