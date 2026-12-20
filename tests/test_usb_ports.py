import sys,unittest
from pathlib import Path
sys.path.insert(0,'tools')
import micron_stage,usb_acpi

class UsbPorts(unittest.TestCase):
    def test_laptop_kernel_has_only_the_blade_lists(self):
        data=(micron_stage.PAIRED/'IOStartIOKit.o').read_bytes()
        self.assertIn(b'0x9a178086',data)      # USB-C controller that carries the Micron
        self.assertIn(b'0x43ed8086',data)
        self.assertNotIn(b'0x000d1b36',data)   # QEMU
        for text in (b'jammed on purpose',b'blade-wait',b'blade-bsd-wait'):
            self.assertNotIn(text,data)        # VM-only test switches

    def test_fixture_table(self):
        for connector in (None,3,9):
            table=usb_acpi.table(connector)
            self.assertEqual(table[:4],b'SSDT')
            self.assertEqual(int.from_bytes(table[4:8],'little'),len(table))
            self.assertEqual(sum(table)&255,0)
            self.assertEqual(table.count(b'_UPC'),0 if connector is None else 8)

if __name__=='__main__':
    unittest.main()
