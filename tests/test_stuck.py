"""What a start that stands still notes must reach the log file: blade_say, not printf (27 Dec 2026: printf's lines were only on the screen)."""
import unittest
from pathlib import Path
class Stuck(unittest.TestCase):
    def test_saved(self):
        w=Path('rootprobe/darwin27/watch.inc').read_text();b=w[w.index('blade_stuck_say(void)\n'):w.index('blade_first_thread(')]
        p=Path('rootprobe/probe.inc').read_text();i=p.index('blade_tree_say(void)\n');c=p[i:p.index('\n}\n',i)]
        for x in (b,c):
            self.assertIn('blade_say(',x);self.assertNotIn('printf(',x.replace('scnprintf(',''))
if __name__=='__main__':unittest.main()
