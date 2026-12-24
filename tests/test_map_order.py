import os,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

class MapOrder(unittest.TestCase):
    def test_rising(self):
        with tempfile.TemporaryDirectory() as d:
            subprocess.run([os.environ.get('MAC_CLANG','mac-clang'),'-O1','-fsanitize=address,undefined','-fno-sanitize=alignment','-Wno-everything',str(ROOT/'tests/map_order.c'),'-o',d+'/t'],check=True)
            self.assertEqual(subprocess.run([d+'/t'],check=True,capture_output=True,text=True,timeout=60).stdout,'ok\n')
