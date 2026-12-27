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
        self.assertIn('info->flags = turnOf(mode) ? 0 : kIODetailedTimingValid;',screen);self.assertNotIn('kIOFBScalerInfoKey',screen)

    def test_a_turned_screen_gets_copies(self):
        """CoreDisplay lets go of a turned picture while it is still shown (seen 24 Dec: "drawn into while shown", glitches when windows move)."""
        screen=Path('metal/kext/BladeOutside.cpp').read_text();show=Path('metal/kext/outside_show.inc').read_text()
        self.assertIn('bladeCopyTurned[fCalls.number & 1] = turnOf(mode) != 0;',screen)
        self.assertIn('if (from && plain && !turned) {',show);self.assertIn('if (turned) fDirectWrong = 0;',show)

if __name__=='__main__':unittest.main()
