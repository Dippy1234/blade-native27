import unittest,struct
from pid1 import trace,loads

class Pid1(unittest.TestCase):
    def test_experimental_dependencies(self):
        data=trace()
        self.assertFalse(data['executed'] or data['installed'])
        self.assertEqual(data['images'],61)
        self.assertEqual(data['references'],523)
        self.assertIn('/usr/lib/hao/libhao.dylib',data['edges']['/sbin/launchd'])
        self.assertIn('/usr/lib/hao/libhao_identity.dylib',data['edges']['/sbin/launchd'])
        self.assertEqual(data['missing'],{'/usr/lib/libobjc-env.dylib':[
            {'parent':'/usr/lib/libobjc.A.dylib','weak':True}]})
    def test_load_bounds(self):
        head=struct.pack('<8I',0xfeedfacf,0x1000007,3,6,1,32,0,0)
        cmd=struct.pack('<6I8s',12,32,24,0,0,0,b'/x')
        self.assertEqual(loads(head+cmd,6),{'/x':False})
        for bad in (cmd[:-1],cmd[:8]+bytes(4)+cmd[12:],cmd[:24]+b'a'*8):
            with self.assertRaises(ValueError):loads(head+bad,6)
