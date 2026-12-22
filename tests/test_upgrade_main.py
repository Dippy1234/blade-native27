"""tools/upgrade_main.sh on pretend volumes: what is copied, what is left alone, and that a second run does not overwrite newer files."""
import os,socket,subprocess,tempfile,unittest
from pathlib import Path
class Upgrade(unittest.TestCase):
    def setUp(self):
        t=tempfile.TemporaryDirectory(dir='/tmp');self.addCleanup(t.cleanup);self.d=Path(t.name);self.a=self.d/'old/Users/dippy';self.b=self.d/'new/Users/dippy'
        def w(p,x):p.parent.mkdir(parents=True,exist_ok=True);p.write_text(x)
        for p,x in {'my docs/a b.txt':'1','.zsh_history':'old','.ssh/key':'k','.cache/x':'c','.Trash/x':'t','Library/Preferences/p':'old','Library/Safari/Bookmarks.plist':'marks','Library/Application Support/Antigravity/s':'s','Pictures/Photos Library.photoslibrary/db':'old','Pictures/cat.png':'cat','Desktop/n':'n'}.items():w(self.a/p,x)
        (self.a/'my docs/link').symlink_to('a b.txt');os.chmod(self.a/'.ssh/key',0o600)
        s=socket.socket(socket.AF_UNIX);self.addCleanup(s.close);(self.a/'.ssh/agent').mkdir();s.bind(str(self.a/'.ssh/agent/s'))
        w(self.d/'old/Applications/My App.app/Contents/x','app');(self.d/'old/Applications/Safari.app').symlink_to('../nowhere');w(self.d/'old/Library/Developer/CommandLineTools/t','t')
        for p,x in {'.zsh_history':'new','Library/Preferences/p':'new','Pictures/Photos Library.photoslibrary/db':'new','arm-hello':'h'}.items():w(self.b/p,x)
        (self.d/'new/Applications').mkdir()
    def go(self,*a):
        r=subprocess.run(['bash','tools/upgrade_main.sh',*a],env={**os.environ,'BLADE_TEST_UP':str(self.d)},capture_output=True,text=True);return r.returncode,r.stdout+r.stderr
    def test_copy(self):
        before=sorted((str(p),p.lstat().st_mtime_ns) for p in (self.d/'old').rglob('*'))
        code,out=self.go();self.assertEqual(code,0,out);self.assertIn('UPGRADED',out);r=lambda p:(self.b/p).read_text()
        self.assertEqual((r('my docs/a b.txt'),r('.zsh_history'),r('.zsh_history.27.3.1'),r('.ssh/key'),r('Pictures/cat.png'),r('arm-hello')),('1','old','new','k','cat','h'))
        self.assertEqual(os.readlink(self.b/'my docs/link'),'a b.txt');self.assertEqual((self.b/'.ssh/key').stat().st_mode&0o777,0o600)
        self.assertEqual((r('Library/Preferences/p'),r('Pictures/Photos Library.photoslibrary/db')),('new','new'));self.assertEqual((r('Library/Safari/Bookmarks.plist'),r('Library/Application Support/Antigravity/s')),('marks','s'))
        for p in ('.Trash','.cache','.ssh/agent'):self.assertFalse((self.b/p).exists(),p)
        self.assertTrue((self.d/'new/Applications/My App.app/Contents/x').exists());self.assertFalse((self.d/'new/Applications/Safari.app').is_symlink());self.assertTrue((self.d/'new/Library/Developer/CommandLineTools/t').exists())
        self.assertEqual(before,sorted((str(p),p.lstat().st_mtime_ns) for p in (self.d/'old').rglob('*')))
        (self.b/'my docs/a b.txt').write_text('newer');self.assertEqual(self.go()[0],0);self.assertEqual(r('my docs/a b.txt'),'newer')
        self.assertEqual(self.go('--again')[0],0);self.assertEqual(r('my docs/a b.txt'),'1')
    def test_blocked(self):
        (self.b/'my docs').write_text('a file in the way');code,out=self.go();self.assertNotEqual(code,0);self.assertIn('STOPPED',out);self.assertNotIn('UPGRADED',out)
if __name__=='__main__':unittest.main()
