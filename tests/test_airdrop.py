import hashlib,os,re,unittest
from pathlib import Path
from unittest import mock
import translator_files as T
R=Path(__file__).resolve().parent.parent
PLUGIN=R/'private/ersiter/d2d/awdl_d2d.bundle/Contents/MacOS/awdl_d2d'
IN=re.search(r'blade_tr_d2d_in\[\] = "([^"]+)"',(R/'rootprobe/translator.c').read_text())[1]
class AirDrop(unittest.TestCase):
    def collect(self,t,plugin):
        (t/'out/usr/lib').mkdir(parents=True);(t/'out/usr/lib/dyld').write_bytes(b'x');(t/'embed').mkdir();(t/'embed/manifest.json').write_text('{"files":[]}')
        env={k:v for k,v in os.environ.items() if k!='BLADE_D2D'}|({'BLADE_D2D':str(plugin)} if plugin else {})
        with mock.patch.dict(os.environ,env,clear=True):return T.collect(t/'out',t/'embed',t)[0]
    def setUp(self):
        import tempfile;d=tempfile.TemporaryDirectory();self.addCleanup(d.cleanup);self.t=Path(d.name)
    def test_not_there_unless_asked(self):
        self.assertFalse(any('awdl' in f for f,_,_ in self.collect(self.t,None)))
    @unittest.skipUnless(PLUGIN.exists(),"needs Apple's plug-in")
    def test_the_kernel_looks_where_the_pack_has_it(self):
        files=self.collect(self.t,PLUGIN);self.assertEqual([(m,b) for f,m,b in files if f==IN+'awdl_d2d'],[(0o755,PLUGIN.read_bytes())])
        self.assertIn(b'BLTRFS02',T.pack(files,[]))
    def test_another_file_is_refused(self):
        (self.t/'bad').write_bytes(b'not it')
        with self.assertRaises(ValueError):self.collect(self.t,self.t/'bad')
    @unittest.skipUnless((R/'build/27.3.1/work/embed-26C91/manifest.json').exists(),'needs the slices')
    def test_rapportd_may_start(self):
        """Only the driver's permission goes; it is what macOS kills the program for."""
        import json
        embed=R/'build/27.3.1/work/embed-26C91';x=next(x for x in json.loads((embed/'manifest.json').read_text())['files'] if x['path']=='usr/libexec/rapportd')
        old=(embed/x['stub']).read_bytes();new=T.drop(old,T.WITHOUT[x['path']]);a,b=T.permissions(old),T.permissions(new)
        self.assertEqual(a[:3],b[:3]);self.assertEqual(set(a[3])-set(b[3]),{T.WITHOUT[x['path']]});self.assertLessEqual(set(b[3]),set(a[3]))
        sign=T.slice_facts(old)[2];self.assertEqual(T.slice_facts(new)[2],sign)
        differ=[i for i in range(sign) if old[i]!=new[i]];self.assertLessEqual(len(differ),16)      # only the sizes of the signature
        with self.assertRaises(ValueError):T.drop(new,T.WITHOUT[x['path']])
    @unittest.skipUnless(Path('/'+IN).exists(),'not macOS')
    def test_the_folder_is_in_this_macos(self):self.assertTrue(Path('/'+IN+'awdl_d2d').exists())
