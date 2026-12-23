import subprocess,tempfile,unittest
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
CXX=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
LIBRARY=ROOT/'build/photo-booth-work/facts.metallib'       # tests/facts.metal, compiled by Apple's compiler (make.mm there); not published

class FunctionFacts(unittest.TestCase):
    @unittest.skipUnless(CXX.exists() and LIBRARY.exists(),'no macOS compiler, or no compiled library')
    def test_names_types_and_damage(self):
        with tempfile.TemporaryDirectory() as folder:
            run=Path(folder)/'view'
            subprocess.run([CXX,'-x','objective-c++','-std=c++20','-fobjc-arc','-Wall','-Wextra','-Werror','-Wno-objc-method-access','-Wno-deprecated-declarations','-Wno-switch','-g','-O1',
                '-fsanitize=address,undefined','-fno-sanitize-recover=all','-framework','Foundation','-framework','Metal','-lc++',
                ROOT/'tests/facts_view.mm','-o',run],check=True)
            out=subprocess.run([run,LIBRARY,'colour','warp','deep','nothing','whole','absent'],capture_output=True,text=True,timeout=60)
        self.assertEqual(out.returncode,0,out.stderr[-2000:])
        self.assertEqual(out.stdout.splitlines(),['colour 6 s:6/18 centre:4/18 radius:3/18','warp 4 m:7/18 h:18/18 u:52/18 b:55/18',
            'deep 19 p:1:P{one=4@0;two=29@8;}/29 r:60/28 q:60/28 i:31/18 l:85/18 w:12/18 z:26/18','nothing - t:58/2 s:59/3 a:2/18 x:42/18','whole -','absent -','OK'])

    def test_window_pictures_can_be_written(self):
        """Usage 0 means anything: with writing, except in WindowServer; a later reader gets the same texture."""
        import metal_bundle
        source=metal_bundle.SOURCE/'XnuCpuMetalPlugin.mm'
        if not source.exists():self.skipTest('no plug-in source')
        text=metal_bundle.changed(source,metal_bundle.PLUGIN)
        body=text[text.index('static id xcmDev_newTextureIOSurface('):]
        body=body[:body.index('Two-plane YCbCr')]
        for part in ('desc.usage == MTLTextureUsageUnknown','!xcmIsWindowServer()','MTLTextureUsageShaderWrite'):self.assertIn(part,body)
        self.assertEqual(text.count('(unsigned long)MTLTextureUsageShaderWrite]];'),1)
        self.assertIn('- (BOOL)isDrawable { return _bladeDrawable; }',text)         # else Core Image draws upside down
        self.assertNotIn('- (BOOL)isDrawable { return NO; }',text)

    def test_plugin_changes_fit(self):
        import metal_bundle
        source=metal_bundle.SOURCE/'XnuCpuMetalPlugin.mm'
        if not source.exists():self.skipTest('no plug-in source')
        text=metal_bundle.changed(source,metal_bundle.PLUGIN)
        for part in ('additionalCompilerArguments','function_facts.h','- (id)returnType'):self.assertEqual(text.count(part),1,part)

if __name__=='__main__':unittest.main()
