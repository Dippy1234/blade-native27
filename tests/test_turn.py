import unittest
from pathlib import Path

class Turn(unittest.TestCase):
    def test_macos_turns_and_the_driver_does_not(self):
        """CoreDisplay's RunGPUDisplayPipe draws the turned picture in the monitor's own shape; a size on its edge is said with its sides changed over."""
        screen=Path('metal/kext/BladeOutside.cpp').read_text();show=Path('metal/kext/outside_show.inc').read_text()
        self.assertIn('setProperty("IOFBProbeOptions", (uint64_t)0x400, 32)',screen)      # System Settings offers Rotation
        self.assertIn('{0, 0x30, 0x60, 0x50}',screen)
        for own in ('nominalWidth = onEdge(mode) ? fScreen.timing.down : fScreen.timing.across;','nominalHeight = onEdge(mode) ? fScreen.timing.across : fScreen.timing.down;',
            'activeWidth = onEdge(mode) ? fScreen.timing.down : fScreen.timing.across;','activeHeight = onEdge(mode) ? fScreen.timing.across : fScreen.timing.down;','t.horizontalActive = s.across;'):self.assertIn(own,screen)
        self.assertNotIn('bladeTurn',show+screen);self.assertNotIn('bladeOutsideTurn',show+screen)
        # a turned size with a timing is struck off by IOGraphicsLib; with IOFBScalerInfo it would make sizes of its own
        self.assertIn('info->flags = turnOf(mode) && !fAsker.setup(mode) ? 0 : kIODetailedTimingValid;',screen);self.assertNotIn('kIOFBScalerInfoKey',screen)

    def test_a_turned_screen_gets_copies(self):
        """CoreDisplay lets go of a turned picture while it is still shown (seen 24 Dec: "drawn into while shown", glitches when windows move)."""
        screen=Path('metal/kext/BladeOutside.cpp').read_text();show=Path('metal/kext/outside_show.inc').read_text()
        self.assertIn('bladeCopyTurned[fCalls.number & 1] = turnOf(mode) != 0;',screen)
        self.assertIn('if (from && plain && !turned) {',show);self.assertIn('if (turned) fDirectWrong = 0;',show)

    def test_macos_learns_the_refresh_time(self):
        """Without a timing at the setup CoreDisplay took 33.3 ms: 30 pictures a second on a turned screen (27 Dec). Programs still get none."""
        screen=Path('metal/kext/BladeOutside.cpp').read_text();panel=Path('tools/metal_bundle.py').read_text()
        for text,name in ((screen,'mode'),(panel,'displayMode')):
            for own in (f'fAsker.pixels({name});','fAsker.information();',f'!fAsker.setup({name})','kDisplayModeValidForHiResFlag'):self.assertIn(own,text)

    def test_larger_desktops(self):
        """Every larger desktop has the panel's shape to the dot (bladeFit takes no other) and exists upright and turned; 1600x1067 keeps its number."""
        import re
        panel=Path('tools/metal_bundle.py').read_text()
        sizes=[(int(a),int(b)) for a,b in re.findall(r'\{(\d+), (\d+)\}',re.search(r"'kLarger\[\] = \{\{4, 3\}.*?\}\}'",panel)[0])]
        self.assertEqual(sizes[0],(4,3));self.assertLess(len(sizes),10)
        made=[]
        for up,down in sizes:
            w=2400*up//down&~15;h=(w*1600//2400+1)&~1;made.append((w//2,h//2))
            self.assertLessEqual(abs(w*1600-h*2400),w+2400);self.assertLessEqual(max(w,h),4096)
        self.assertEqual(made,[(1600,1067),(1440,960),(1800,1200),(1920,1280)])
        self.assertIn('return 1 + fScaledOwn;',panel)

    def test_three_pictures(self):
        """CoreDisplay makes two pictures for a size that is said to be backed by the accelerator, else three."""
        import metal_bundle
        panel=metal_bundle.changed(metal_bundle.KEXTS/'XnuDisplay/XnuDisplay.cpp',metal_bundle.for_surface(metal_bundle.PANEL))
        self.assertIn('bladeBacked()',Path('metal/kext/BladeOutside.cpp').read_text())
        flags=panel[panel.index('::connectFlags('):];flags=flags[:flags.index('\n}\n')]
        self.assertIn('if (scaledIndex(displayMode) >= 0) {\n		*flags = kDisplayModeValidFlag | kDisplayModeSafeFlag | kDisplayModeBuiltInFlag |\n		    (fAccelerated ? kDisplayModeAcceleratorBackedFlag : 0);',flags)
        self.assertIn('turnedLarger(displayMode) >= 0 ? kDisplayModeAcceleratorBackedFlag : bladeBacked()',flags)      # larger: shrunk by CoreDisplay, or nothing is shown

    def test_a_copy_holds_nobody_up(self):
        """fLock is free while a picture is waited for, copied and turned to; taken again before the transactions are told as shown."""
        import metal_bundle
        text=metal_bundle.changed(metal_bundle.KEXTS/'XnuCpuMetal/XnuCpuMetal.cpp',metal_bundle.for_surface(metal_bundle.ACCELERATOR))
        body=text[text.index('::swapsQueued(OSObject *owner, IOInterruptEventSource *, int)\n{'):]
        body=body[:body.index('\n}\n')]
        out=body.index('IOLockUnlock(self->fLock);\n			const bool drawn');back=body.index('IOLockLock(self->fLock);',out)
        for step in ('waitDrawn(swap.surface)','scanoutSurfaceID(swap.surface)','outsideLatch()'):self.assertTrue(out<body.index(step)<back,step)
        self.assertLess(back,body.index('self->fHeldCount++'))

if __name__=='__main__':unittest.main()
