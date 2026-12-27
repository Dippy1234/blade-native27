"""Who is refused graphics memory: a program that takes too much, not the desktop (rootprobe/gpu/drm_core.h)."""
import pathlib,re,subprocess,tempfile,unittest
R=pathlib.Path(__file__).resolve().parents[1];S=(R/'rootprobe/gpu/drm_core.h').read_text()
class T(unittest.TestCase):
    def test_rules(self):
        a=S.index('#define GPU_FOR_SCREEN');b=S.index('static int\ngpu_call_create')
        with tempfile.TemporaryDirectory() as t:
            (pathlib.Path(t)/'gpu_may_take.inc').write_text(S[a:b])
            subprocess.run(['mac-clang++','-std=c++20','-w','-I',t,str(R/'tests/screen_memory.cpp'),'-o',t+'/a'],check=True)
            r=subprocess.run([t+'/a'],capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stdout);self.assertIn('all checks passed',r.stdout)
    def test_every_change_of_the_sum_counts_the_desktop_too(self):
        lines=S.split('\n');at=[i for i,l in enumerate(lines) if re.match(r'\s+gpu_total [-+]= ',l)];self.assertEqual(len(at),4)
        for i in at:self.assertRegex(lines[i+1],r'gpu_screen_total '+re.escape(lines[i].split()[1]))
    def test_real_core_counts_right(self):
        with tempfile.TemporaryDirectory() as t:
            subprocess.run(['mac-clang++','-std=c++20','-w','-fsanitize=undefined','-fsanitize-trap=undefined',str(R/'tests/gpu/memory_share.cpp'),'-o',t+'/a'],check=True)
            r=subprocess.run([t+'/a'],capture_output=True,text=True);self.assertEqual((r.returncode,r.stdout),(0,'memory share passed\n'))
if __name__=='__main__':unittest.main()
