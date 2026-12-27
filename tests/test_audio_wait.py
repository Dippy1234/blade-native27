"""audio/wait.m: a refused connection is tried once a second, not thousands of times; the first try and one after a quiet second go at once."""
import pathlib,subprocess,tempfile,unittest
R=pathlib.Path(__file__).resolve().parents[1]
LIB=r'''
#import <Foundation/Foundation.h>
__attribute__((visibility("default")))@interface PracticeLoop:NSObject{@public dispatch_queue_t q;_Atomic long n;}@end
@implementation PracticeLoop
-(void)handleServerDeath{n++;dispatch_async(q,^{[self handleServerDeath];});}
@end
'''
MAIN=r'''
#import <Foundation/Foundation.h>
@interface PracticeLoop:NSObject{@public dispatch_queue_t q;_Atomic long n;}
-(void)handleServerDeath;@end
int main(void){PracticeLoop*a=[PracticeLoop new];a->q=dispatch_queue_create("q",0);[a handleServerDeath];long first=a->n;usleep(2500000);printf("%d %ld",first>=1,(long)a->n);}
'''
class T(unittest.TestCase):
    def test(self):
        with tempfile.TemporaryDirectory() as t:
            t=pathlib.Path(t);(t/'l.m').write_text(LIB);(t/'m.m').write_text(MAIN)
            c=lambda *a:subprocess.run(['mac-clang','-w','-framework','Foundation',*map(str,a)],check=True)
            c('-dynamiclib',t/'l.m','-o',t/'l.dylib','-install_name',t/'l.dylib');c(t/'m.m',t/'l.dylib','-o',t/'m');c('-dynamiclib','-O2','-DLOOPS="PracticeLoop"',R/'audio/wait.m','-o',t/'w.dylib')
            run=lambda **e:subprocess.run([t/'m'],env=e,capture_output=True,text=True).stdout.split()
            free=run();held=run(DYLD_INSERT_LIBRARIES=str(t/'w.dylib'))
        self.assertGreater(int(free[1]),10000);self.assertEqual(held[0],'1');self.assertIn(int(held[1]),(2,3,4))
if __name__=='__main__':unittest.main()
