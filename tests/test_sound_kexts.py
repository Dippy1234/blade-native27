import hashlib,sys,unittest
from pathlib import Path
sys.path.insert(0,'tools')
import sound_kexts as K
HERE=K.SOURCE.exists()
@unittest.skipUnless(HERE,'private/ is not in git')
class Sound(unittest.TestCase):
    def test_speakers_match_only_the_surface_controller(self):
        about=K.info();rows=about['IOKitPersonalities']
        self.assertEqual(list(rows),['VoodooHDA']);self.assertEqual(rows['VoodooHDA']['IONameMatch'],'HDAS')
        self.assertEqual(rows['VoodooHDA']['NodesToPatch'],[])
        self.assertIn('com.apple.iokit.IOAudioFamily',about['OSBundleLibraries'])
        self.assertNotIn('com.apple.iokit.IOGraphicsFamily',about['OSBundleLibraries'])
    def test_edits_still_fit_the_source(self):
        for name,edits in K.EDITS.items():
            for old,_ in edits:self.assertEqual((K.SOURCE/name).read_text().count(old),1)
    def test_input_slider_moves_the_recording_level(self):
        text=(K.SOURCE/'VoodooHDAEngine.cpp').read_text()
        for old,new in K.EDITS['VoodooHDAEngine.cpp']:text=text.replace(old,new)
        code=[l for l in text.split('\n') if 'SOUND_MIXER_MIC' in l and not l.strip().startswith('//')]
        self.assertEqual(code,[]);self.assertEqual(text.count('SOUND_MIXER_RECLEV'),5)
        level=lambda percent,steps:(percent*steps+50)//100          # VoodooHDADevice::audioCtlOssMixerSet
        values=K.info()['IOKitPersonalities']['VoodooHDA']['MixerValues']
        self.assertEqual((level(values['Rec'],63)-23)*.75,11.25);self.assertEqual(level(values['Monitor'],3)*10,10)
if __name__=='__main__':unittest.main()
