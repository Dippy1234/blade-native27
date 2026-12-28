import subprocess,tempfile,unittest
from pathlib import Path
R=Path(__file__).resolve().parent.parent
class DarkApps(unittest.TestCase):
    def test_pause_and_refusal(self):
        with tempfile.TemporaryDirectory() as d:
            r=subprocess.run(['mac-clang','-std=gnu11','-O1','-Wall','-Wextra','-Werror','-Wno-missing-field-initializers','-fsanitize=undefined','-fsanitize-trap=undefined',str(R/'tests/dark_apps.c'),'-o',d+'/t'],capture_output=True,text=True)
            self.assertEqual(r.returncode,0,r.stderr[-2500:]);r=subprocess.run([d+'/t'],capture_output=True,text=True,timeout=60);self.assertEqual((r.returncode,r.stdout),(0,'right\n'))
    def test_order(self):
        s=(R/'rootprobe/backlight.inc').read_text();self.assertLess(s.index('__atomic_store_n(&blade_bl_dark, false'),s.index('\t\tblade_apps_lit();'))
        x=(R/'src/xnu/bsd/kern/kern_exec.c').read_text();self.assertEqual(x.count('\tassert(spawn_no_exec || exec_failure_reason == NULL);\n\treturn error;\n'),1)
if __name__=='__main__':unittest.main()
