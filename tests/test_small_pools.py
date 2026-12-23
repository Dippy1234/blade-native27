"""The smaller graphics pools: only the named bytes change, and a pool that grows never gets two pieces over each other."""
import unittest
import gpu_payload as g
KB,MB=1<<10,1<<20
def pieces(first,most,round_from):
    """anv_block_pool_grow and anv_device_alloc_bo: (place, bytes bound there) of each piece while the pool doubles up to most."""
    size=first;out=[(0,first)]
    while size<most:
        new=min(size*2,most);out.append((size,new-size));size=new
    return [(at,(n+2*MB-1)//(2*MB)*(2*MB) if n>=round_from else n) for at,n in out]
def overlap(p):return any(a+n>b for (a,n),(b,_) in zip(p,p[1:]))
class Pools(unittest.TestCase):
    def test_growth(self):
        for first in (64*KB,256*KB,1*MB,2*MB,4*MB):
            for most in (1*MB,64*MB,1024*MB):
                if first<=most:self.assertFalse(overlap(pieces(first,most,2*MB)),(first,most))
    def test_the_trap(self):                                 # why the second change must go with the first
        self.assertTrue(overlap(pieces(256*KB,64*MB,1*MB)))
        self.assertFalse(overlap(pieces(2*MB,64*MB,1*MB)))   # as Mesa ships it
    def test_flags(self):                                    # anv_slab_bo_alloc refuses these on Xe
        for flags in (0x9003c,0xc1001c,0x43001c,0x41201c,0x410808,0x410800,0x400808,0x600000,0x400408):self.assertTrue(flags&0x46b133)
    @unittest.skipUnless(g.MESA.is_file(),'the library is not here')
    def test_bytes(self):
        old=g.MESA.read_bytes();new=g.small_pools(old);self.assertEqual(len(old),len(new))
        self.assertEqual([i for i in range(0x80000) if old[i]!=new[i]],[0x9d4f,0xb596,0xc3a2,0x7349f,0x734a4])
        self.assertEqual(old[0x80000:],new[0x80000:])
        with self.assertRaises(BaseException):g.small_pools(new)
class Pictures(unittest.TestCase):
    @unittest.skipUnless(g.MESA.is_file(),'the library is not here')
    def test_cache_number(self):                             # only the number for memory from outside, 61 to 2 (both doubled)
        old=g.MESA.read_bytes();new=g.shared_pictures(old);self.assertEqual(len(old),len(new))
        self.assertEqual([(i,old[i],new[i]) for i in range(0xa81800,0xa81a00) if old[i]!=new[i]],[(0xa818e4,122,4)])
        self.assertEqual((old[:0xa81800],old[0xa81a00:]),(new[:0xa81800],new[0xa81a00:]))
        with self.assertRaises(BaseException):g.shared_pictures(new)
if __name__=='__main__':unittest.main()
