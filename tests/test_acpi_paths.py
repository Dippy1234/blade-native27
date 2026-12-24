"""The limit of 4 letters for a firmware name (tools/collection_probe.py acpi_paths)."""
import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from collection_probe import acpi_paths,NAME_LIMIT
class AcpiPaths(unittest.TestCase):
    def test_one_number(self):
        data=b'before'+NAME_LIMIT+b'after';new=acpi_paths(data)
        self.assertEqual([(a,b) for a,b in zip(data,new) if a!=b],[(4,96)]);self.assertEqual(len(data),len(new))
    def test_anything_else_is_refused(self):
        for data in (b'',NAME_LIMIT*2):
            with self.assertRaises(ValueError):acpi_paths(data)
if __name__=='__main__':unittest.main()
