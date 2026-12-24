import ctypes,struct,unittest
from pathlib import Path
R=Path(__file__).resolve().parents[1];LIB=R/'build/nullmoth-metal/bundle/libnvmtl_translate.dylib'
# kernel void k(array_ref<void> list [[buffer(3)]], constant uint &n [[buffer(0)]], device float *out [[buffer(1)]]) { *out = *(device float *)list[n]; }
K='''target triple = "air64-apple-macosx27.0.0"
@size = internal addrspace(2) global i32 0, align 4
define void @k(ptr %0, ptr addrspace(2) "air-buffer-no-alias" %1, ptr addrspace(1) "air-buffer-no-alias" %2) {
  %4 = load i32, ptr addrspace(2) %1, align 4
  %5 = zext i32 %4 to i64
  %6 = getelementptr inbounds ptr addrspace(1), ptr %0, i64 %5
  %7 = load ptr addrspace(1), ptr %6, align 8
  %8 = load float, ptr addrspace(1) %7, align 4
  store float %8, ptr addrspace(1) %2, align 4
  ret void
}
!air.kernel = !{!0}
!0 = !{ptr @k, !1, !2}
!1 = !{}
!2 = !{!3, !4, !5}
!3 = !{i32 0, !"air.buffer", !"air.location_index", i32 3, i32 8, !"air.read_write", !"air.address_space", i32 1, !"air.arg_type_name", !"array_ref<void>", !"air.arg_name", !"list"}
!4 = !{i32 1, !"air.buffer", !"air.location_index", i32 0, i32 1, !"air.read", !"air.address_space", i32 2, !"air.arg_type_size", i32 4, !"air.arg_type_align_size", i32 4, !"air.arg_type_name", !"uint", !"air.arg_name", !"n"}
!5 = !{i32 2, !"air.buffer", !"air.location_index", i32 1, i32 1, !"air.read_write", !"air.address_space", i32 1, !"air.arg_type_size", i32 4, !"air.arg_type_align_size", i32 4, !"air.arg_type_name", !"float", !"air.arg_name", !"out"}
'''
def translate(text):
    f=ctypes.CDLL(str(LIB)).nvmtl_translate;o=ctypes.POINTER(ctypes.c_uint8)();n=ctypes.c_size_t();e=ctypes.create_string_buffer(600)
    code=f(text.encode(),b'kernel',ctypes.byref(o),ctypes.byref(n),e,ctypes.c_size_t(600))
    return code,e.value.decode(),bytes(o[:n.value]) if not code else b''
def instructions(spirv):
    w=struct.unpack(f'<{len(spirv)//4}I',spirv);i=5
    while i<len(w):yield w[i]&65535,w[i+1:i+(w[i]>>16)];i+=w[i]>>16
@unittest.skipUnless(LIB.exists(),'the translator is not built')
class DynamicList(unittest.TestCase):
    def test_a_list_read_with_a_number_known_at_run_time_comes_from_the_address_table(self):
        code,why,spirv=translate(K);self.assertEqual(code,0,why);all_=list(instructions(spirv))
        bindings={a[2]:a[0] for op,a in all_ if op==71 and a[1]==33}
        self.assertIn(640,bindings);self.assertNotIn(3,bindings)          # not what is in buffer 3
        constant={a[1]:a[2] for op,a in all_ if op==43}
        added=[constant.get(x) for op,a in all_ if op==128 for x in a[2:]]
        self.assertGreaterEqual(added.count(3),2)                         # the list begins at the place of buffer 3: both halves of the address
if __name__=='__main__':unittest.main()
