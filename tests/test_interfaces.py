import unittest
from pathlib import Path
from stage_runtime import destination
from inspect_macho import inspect

class Interfaces(unittest.TestCase):
    def test_routes(self):
        self.assertEqual(destination('sys/sbin/launchd'),Path('SystemRoot/sbin/launchd'))
        self.assertNotEqual(destination('os/a'),destination('app/a'))
        for s in ('new/Users/file','sys/../etc','sys//root','/abs','app/.','other/usr/lib'):
            with self.assertRaises(ValueError):destination(s)
    def test_generated(self):
        paths=Path('build/generated/members').read_text().splitlines()
        self.assertEqual(len(set(paths)),42)
        for p in paths:
            d=inspect(p)
            self.assertEqual((d['arch'],d['filetype']),('x86_64',1))
    def test_interface_link(self):
        names=Path('build/interfaces.nm').read_text()
        for symbol in ('_mach_vm_subsystem','_nsysent','_sysent','_IOFindBSDRoot'):
            self.assertRegex(names,r'(?m)^[0-9a-f]+ [SsTt] '+symbol+'$')
        self.assertNotRegex(names,r' U _(fki_|xnulinux)')
