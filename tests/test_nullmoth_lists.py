import subprocess,tempfile,unittest
from pathlib import Path
R=Path(__file__).resolve().parents[1]
MAIN='''#import <Foundation/Foundation.h>
#include "%s"
int main(void){@autoreleasepool{NSData*d=[[NSFileHandle fileHandleWithStandardInput] readDataToEndOfFile];fputs(blade_plain_lists([[NSString alloc] initWithData:d encoding:4]).UTF8String,stdout);}return 0;}
'''
A='''define void @a(ptr %0, ptr addrspace(1) %1) {
  %8 = addrspacecast ptr %0 to ptr addrspace(8)
  store ptr addrspace(8) %8, ptr %80, align 8
  %9 = addrspacecast ptr addrspace(8) %8 to ptr
  call void @b(ptr addrspace(8) %8, ptr %9)
  %10 = addrspacecast ptr addrspace(1) %1 to ptr addrspace(8)
}
define void @c(ptr %8) {
  call void @b(ptr addrspace(8) %8, ptr null)
}
'''
B='''define void @a(ptr %0, ptr addrspace(1) %1) {
  %8 = bitcast ptr %0 to ptr
  store ptr %0, ptr %80, align 8
  %9 = bitcast ptr %0 to ptr
  call void @b(ptr %0, ptr %0)
  %10 = addrspacecast ptr addrspace(1) %1 to ptr
}
define void @c(ptr %8) {
  call void @b(ptr %8, ptr null)
}
'''
class Lists(unittest.TestCase):
    def test_lists(self):
        with tempfile.TemporaryDirectory() as d:
            d=Path(d);(d/'t.m').write_text(MAIN%(R/'nullmoth/lists.m'))
            subprocess.run([Path.home()/'xnu86-kit/gpu-build/bin/mac-clang','-w','-fobjc-arc',d/'t.m','-o',d/'t','-framework','Foundation'],check=True)
            run=lambda s:subprocess.run([d/'t'],input=s,capture_output=True,text=True,check=True).stdout
            self.assertEqual(run(A),B);self.assertEqual(run(B),B)
if __name__=='__main__':unittest.main()
