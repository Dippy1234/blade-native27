"""Lighting an outside monitor: the numbers, and that nothing of the built-in screen is written."""
import re,subprocess,tempfile,unittest
from pathlib import Path
CLANG=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
def edid(khz,h,hb,hs,hw,v,vb,vs,vw,flags):
    c=khz//10
    return bytes(54)+bytes([c&255,c>>8,h&255,hb&255,h>>8<<4|hb>>8,v&255,vb&255,v>>8<<4|vb>>8,hs&255,hw&255,(vs&15)<<4|vw&15,
        hs>>8<<6|hw>>8<<4|vs>>4<<2|vw>>4,0,0,0,0,0,flags])+bytes(56)
def run(main):
    with tempfile.TemporaryDirectory() as d:
        Path(d,'a.cpp').write_text('#include "light_words.h"\n#include "monitor_words.h"\n#include "supply.h"\n#include <stdio.h>\nint main(){'+main+'}')
        subprocess.run([CLANG,'-x','c++','-std=c++17','-Wall','-Werror','-Ithunder/kext','-Irootprobe/gpu',d+'/a.cpp','-o',d+'/a'],check=True)
        return subprocess.run([d+'/a'],capture_output=True,text=True,check=True).stdout.splitlines()
@unittest.skipUnless(CLANG.exists(),'no compiler for macOS programs')
class Words(unittest.TestCase):
    def test_timing_and_link(self):
        # 3440x1440 at 100, short gaps (CVT-RB): 3600x1510; 1920x1080 at 60
        lists=[edid(543500,3440,160,48,32,1440,70,3,10,0x1a),edid(148500,1920,280,88,44,1080,45,4,5,0x1e),edid(148500,1920,280,88,44,1080,45,4,5,0x9e)]
        out=run('static const uint8_t e[3][128]={%s};'%','.join('{'+','.join(map(str,x))+'}' for x in lists)+
            'uint8_t caps[16]={0x12,0x14,0xc4};for(int i=0;i<3;i++){LightTiming t={};LightLink l={};bool a=lightTiming(e[i],&t);bool b=lightLink(caps,t.khz,&l);'
            'supply_screen s={t.khz,t.across_all,t.down_all-t.down};uint32_t m=supply_level(&s,t.across,1024,40);'
            'printf("%d %u %u %u %u %u %u %u %u %u %d %d|%d %u %u %d %d %u %u %u %u|%u %u %u\\n",a,t.khz,t.across,t.across_all,t.sync_at,t.sync_end,t.down,t.down_all,t.down_sync_at,'
            't.down_sync_end,t.sync_up,t.down_sync_up,b,l.khz,l.lanes,l.framing,l.third,l.data_m,l.data_n,l.link_m,l.link_n,m>>31,m>>14&0x1fff,m&0xfff);}'
            'LightLink l;caps[2]=0xc2;printf("%d\\n",lightLink(caps,543500,&l));caps[1]=0x1e;caps[2]=0xc4;printf("%d %u\\n",lightLink(caps,543500,&l),l.khz);')
        a,b,c=out[0].split('|')
        self.assertEqual(a,'1 543500 3440 3600 3488 3520 1440 1510 1443 1453 1 0')
        ok,khz,lanes,framing,third,dm,dn,lm,ln=map(int,b.split());self.assertEqual((ok,khz,lanes,framing,third),(1,540000,4,1,1))
        self.assertAlmostEqual(dm/dn,543500*3/(540000*4),5);self.assertAlmostEqual(lm/ln,543500/540000,5);self.assertTrue(max(dm,dn,lm,ln)<1<<24)
        on,lines,blocks=map(int,c.split());self.assertEqual((on,lines),(1,7));self.assertEqual(blocks,7*28+1)
        self.assertTrue(out[1].startswith('1 148500 1920 2200 2008 2052 1080 1125 1084 1089 1 1|1 '));self.assertTrue(out[2].startswith('0 '))      # interlaced: no
        self.assertEqual(out[3:],['0','1 540000'])                                                                                  # two lanes are too few
    def test_training(self):
        out=run('uint8_t s[6]={0x11,0x11,0,0,0x66,0x26},set[4];printf("%d %d\\n",lightClockRight(s,4),lightAllRight(s,4));lightAdjust(s,4,set);'
            'printf("%x %x %x %x\\n",set[0],set[1],set[2],set[3]);uint8_t t[6]={0x77,0x77,1,0,3,0};printf("%d %d\\n",lightAllRight(t,4),lightClockRight(t,4));t[2]=0;'
            'lightAdjust(t,1,set);printf("%d %x %x\\n",lightAllRight(t,4),set[0],set[1]);uint32_t w[5];uint8_t d[5]={0x21,1,2,3,4};'
            'uint32_t n=auxTell(w,0x102,5,d);printf("%u %08x %08x %08x\\n",n,w[0],w[1],w[2]);printf("%x %x %x\\n",lightDot(0,9,800,600),lightDot(150,9,800,600),lightDot(799,9,800,600));')
        self.assertEqual(out,['1 0','a a a a','1 1','0 7 0','9 80010204 21010203 04000000','ffffff ffff00 ffffff'])
class Rules(unittest.TestCase):
    def test_built_in_screen_is_only_read(self):
        code=Path('thunder/kext/light.inc').read_text()
        names=dict(re.findall(r'\b([A-Z][A-Z_0-9]+) = (0x[0-9a-f]+)',code))
        for target in re.findall(r'g\.write\(([A-Za-z_0-9]+)',code):
            at=int(names.get(target,target),16) if target in names or target.startswith('0x') else None
            if at is None:self.assertIn(target,('HOT_TBT','HOT_TC','WELLS','WELLS_AUX','buffer','select','control'));continue
            self.assertFalse(0x70000<=at<0x71000 or 0x60000<=at<0x61000 or at in (0x45008,0x46000,0x46140,0x45270,0x420c0,0x64000,0x138124),hex(at))
        self.assertNotIn('g.write(SLICE_1',code)
    def test_every_way_out_puts_back(self):
        code=Path('thunder/kext/light.inc').read_text();on=code[code.index('\nlightOn(LightState &s, bool go,'):]
        body=on[on.index('const uint32_t state = g.read(HOT_STATE)'):on.index('const bool runs')]
        for m in re.finditer(r'\n\t\treturn [^;]+;',body):self.assertIn('lightOff(s);',body[max(0,m.start()-60):m.start()+1])
        off=code[code.index('\nlightOff(LightState &s)'):];self.assertLess(off.index('s.stuck = true'),off.index('picture->release()'));self.assertLess(off.index('s.stuck = true'),off.index('lightTable('))
        self.assertLess(on.index('!go'),on.index('lightPicture(s, g'))
    def test_slower_picture_for_a_slow_line(self):
        out=run('uint8_t caps[16]={0x12,0x0a,0xc4};LightLink l={};LightTiming t={};t.khz=543500;t.across=3440;t.down=1440;bool a=lightLink(caps,t.khz,&l);'
            'bool s=lightSlower(&t);bool b=lightLink(caps,t.khz,&l);printf("%d %d %d %u %ux%u %u-%u %u-%u %d%d\\n",a,s,b,t.khz,t.across_all,t.down_all,t.sync_at,t.sync_end,t.down_sync_at,t.down_sync_end,t.sync_up,t.down_sync_up);'
            't.khz=700000;t.across=1920;t.down=1080;s=lightSlower(&t);printf("%d %u %ux%u %u\\n",s,t.khz,t.across_all,t.down_all,t.down_sync_end);s=lightSlower(&t);printf("%d",s);')
        self.assertEqual(out,['0 1 1 319750 3600x1481 3488-3520 1443-1453 10','1 138500 2080x1111 1088','0'])
    def test_screen_hangs_below_the_chip(self):
        code=Path('thunder/kext/BladeThunder.cpp').read_text();self.assertNotIn('attach(getPlatform())',code);self.assertLess(code.index('attach(outside_chip)'),code.index('made->registerService('))
    def test_shown_is_told_after_the_chip_has_turned(self):
        import sys;sys.path.insert(0,'tools');import metal_bundle
        new=next(b for a,b,_ in metal_bundle.ACCELERATOR if 'self->outsideLatch();' in b)
        order=[new.index(x) for x in ('scanoutSurfaceID','IOLockUnlock','outsideLatch()','IOLockLock','newerSurface','fHeld[self','fHeldCount = 0')];self.assertEqual(order,sorted(order))
        show=Path('metal/kext/outside_show.inc').read_text();self.assertLess(show.index('bladeForget(from'),show.index('].direct('));self.assertIn('if (from && plain && !turned)',show)
        light=Path('thunder/kext/light.inc').read_text();off=light[light.index('\nlightOff(LightState &s)'):];self.assertLess(off.index('s.stuck = true'),off.index('outsideDrop('))
    def test_built_in_pipe_never_asks_for_the_console_again(self):
        import sys;sys.path.insert(0,'tools');import metal_bundle as m
        code=m.changed(Path.home()/'xnulinux/x86/kexts/XnuCpuMetal/XnuCpuMetal.cpp',m.ACCELERATOR);self.assertEqual(code.count('getConsoleInfo('),1)
        ask=code[code.index('::builtIn(PE_Video *to)\n'):];ask=ask[:ask.index('\n}\n')]
        self.assertIn('getConsoleInfo(',ask);self.assertLess(ask.index('fOutsideThere'),ask.index('getConsoleInfo('))
        self.assertIn('if (fAccel->builtIn(&fVideo)) {',code)
    def test_built_in_screen_keeps_its_own_size(self):
        import metal_bundle as m
        text=m.changed(m.KEXTS/'XnuDisplay/XnuDisplay.cpp',m.PANEL)
        begin=text[text.index('::start(IOService *provider)'):];begin=begin[:begin.index('return IOFramebuffer::start(provider);')]
        self.assertIn('getConsoleInfo(&fVideo)',begin)
        self.assertEqual(text.count('getConsoleInfo'),2);self.assertIn('(!fVideo.v_baseAddr && platform->getConsoleInfo(&fVideo)',text)
        both=m.changed(m.KEXTS/'XnuCpuMetal/XnuCpuMetal.cpp',m.ACCELERATOR);self.assertEqual(both.count('getConsoleInfo'),1)

    def test_automatic_start_leaves_ways_out(self):
        code=Path('thunder/kext/BladeThunder.cpp').read_text();go=code[code.index('\nBladeThunder::start('):code.index('\nBladeThunder::free()')]
        self.assertLess(go.index('PE_parse_boot_argn("-v"'),go.index('kernel_thread_start(automatic'));self.assertIn('"blade-outside"',go)
        late=go[go.index('::automatic('):];self.assertLess(late.index('waitForMatchingService(match)'),late.index('offerAll()'))
        screen=Path('metal/kext/BladeOutside.cpp').read_text();begin=screen[screen.index('::start(IOService'):];self.assertLess(begin.index('fPeriod = 16666667'),begin.index('IOFramebuffer::start('))
    def test_serial_number_goes(self):
        out=run('uint8_t e[128]={};for(int i=0;i<128;i++)e[i]=(uint8_t)(i*7);for(int a=54;a<126;a+=18){e[a]=e[a+1]=e[a+2]=0;e[a+3]=a==72?0xff:0xfc;}e[126]=1;'
            'lightNameless(e);uint8_t s=0;for(int i=0;i<128;i++)s+=e[i];printf("%u %u%u%u%u %x %x %u %u %u",s,e[12],e[13],e[14],e[15],e[75],e[57],e[126],e[76]|e[89],e[58]);')
        self.assertEqual(out,['0 0000 10 fc 0 0 %d'%(58*7&255)])
    def test_pictures_have_room_of_their_own(self):
        light=Path('thunder/kext/light.inc').read_text();out=Path('thunder/kext/outside.inc').read_text();flip=Path('rootprobe/flip.inc').read_text()
        n=lambda name,text:int(re.search(r'\b'+name+r' = (0x[0-9a-f]+|\d+)',text)[1],0)
        first=n('LIGHT_AT',light);last=first+n('LIGHTS',light)*n('LIGHT_PICTURES',light)*n('LIGHT_ROOM',light)
        self.assertGreaterEqual(first,n('FLIP_AT',flip)+n('FLIP_PICTURES',flip)*n('FLIP_STEP',flip));self.assertLessEqual(last,1<<32)
        window=n('WINDOW_AT',out);self.assertGreater(window,2560*1600*4);self.assertLess(window+n('LIGHTS',light)*n('WINDOW_SIZE',out),0x10000000+1)
        self.assertGreaterEqual(n('WINDOW_SIZE',out),5120*4*2160)
    def test_the_laptops_direct_pictures_are_behind_the_monitors(self):
        out=Path('thunder/kext/outside.inc').read_text();light=Path('thunder/kext/light.inc').read_text();flip=Path('rootprobe/flip.inc').read_text()
        n=lambda name,text:int(re.search(r'\b'+name+r' = (0x[0-9a-f]+|\d+)',text)[1],0)
        self.assertGreaterEqual(n('TAKE_AT',flip),n('DIRECT_AT',out)+n('LIGHTS',light)*n('DIRECT_PLACES',out)*n('LIGHT_ROOM',light))
        self.assertLess(n('TAKE_AT',flip)+n('TAKE_PLACES',flip)*n('TAKE_STEP',flip),0xfe000000)
        self.assertIn('if (!blade_panel_direct || blade_planes_off',flip)       # off at every start
    def test_nobody_draws_into_pictures_that_go(self):
        light=Path('thunder/kext/light.inc').read_text();off=light[light.index('\nlightOff(LightState &s)'):];self.assertLess(off.index('outsideClose(s.number);'),off.index('g.write('))
        out=Path('thunder/kext/outside.inc').read_text();watch=out[out.index('\noutsideWatch(uint32_t number)'):];gone=watch[watch.index('is gone'):]
        self.assertLess(gone.index('outsideClose(number);'),gone.index('outsideTell(number);'));self.assertLess(gone.index('outsideTell(number);'),gone.index('lightOff(s);'))
        self.assertNotIn('g.write(0x70',out)
    def test_macos_side(self):
        import sys;sys.path.insert(0,'tools');import metal_bundle as m
        kexts=m.KEXTS;text=m.changed(kexts/'XnuCpuMetal/XnuCpuMetal.cpp',m.for_surface(m.ACCELERATOR))
        self.assertEqual(text.count('screenNumber(in, inSize)'),1);self.assertIn('memcpy(dst + 0x3c + 8 * more, &fbPtr',text);self.assertIn('if (!outside) break;',text)
        screen=Path('metal/kext/BladeOutside.cpp').read_text();enable=screen[screen.index('::enableController()'):]
        # set only here, after IOGraphics made the screen's own controller: earlier, its place 0 would stay empty and the kernel would stop
        self.assertEqual(screen.count('setProperty(kIOFBDependentIndexKey'),1);self.assertIn('setProperty(kIOFBDependentIndexKey',enable[:enable.index('\n}')])
        self.assertEqual(screen.count('setProperty(kIOFBDependentIDKey'),1)
    def test_script_goes_dark(self):
        s=Path('tools/thunderbolt.sh').read_text();part=s[s.index('= light ]'):];self.assertLess(part.index('trap'),part.index('thunder_ask" light'));self.assertIn('thunder_ask" dark',part)
if __name__=='__main__':unittest.main()
