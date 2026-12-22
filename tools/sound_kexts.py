"""The Surface's sound: VoodooHDA 3.6.8 (BSD-2, private/sound/voodoohda, built here) drives the HD Audio controller 8086:A0C8 and its
Realtek ALC274 through Apple's IOAudioFamily: speakers, headphones, the headset's and the built-in microphone. private/ is not in git.
The Razer's TGLDmic was tried too and left out: the built-in microphone works through the Realtek chip."""
import hashlib,os,plistlib,shutil,subprocess,sys
from pathlib import Path
from inspect_macho import inspect,require

KEXTS=Path.home()/'xnulinux/x86/kexts'
SOURCE=Path('private/sound/voodoohda/tranc')
IDENT='org.voodoo.driver.VoodooHDA'
VERSION='3.6.8'
# Without LINK_IOGRAPHICSFAMILY: only AMD's HDMI sound uses it.
FILES='''PCMBlitterLibX86.cpp NotificationExtra.cpp Tables.c VoodooHDAUserClient.cpp VoodooHDAEngine.cpp VoodooHDADevice.cpp Parser.cpp
AppleALCPinConfigs.cpp VoodooHDAFramebufferNotifier.cpp PCMBlitterLib.cpp TigerAdditionals.cpp AppleAudioClip.cpp'''.split()
# The SDK's PCI header puts this macro where the kernel's own headers leave it undefined.
FIRST='''#define MULTICHANNEL 1
#define DP_AUDIO 1
#include <os/availability.h>
#undef API_DEPRECATED_WITH_REPLACEMENT
#define API_DEPRECATED_WITH_REPLACEMENT(...)
'''
# The device class is over 16 KB, more than the kernel's own typed allocator takes; Apple's public headers give outside
# drivers this plain form (OSMetaClass.h).
EDITS={'VoodooHDADevice.cpp':[('OSDefineMetaClassAndStructors(VoodooHDADevice, IOAudioDevice)','''#undef OSDefineOperatorMethods
#define OSDefineOperatorMethods(className) \\
	void * className::operator new(size_t size) { return OSObject::operator new(size); } \\
	void className::operator delete(void *mem, size_t size) { return OSObject::operator delete(mem, size); }
OSDefineMetaClassAndStructors(VoodooHDADevice, IOAudioDevice)''')],
    # macOS's input slider moved only the headset jack's boost: the built-in microphone stayed at +20 dB boost and +28 dB gain.
    # Now it moves the recording level of the input's own converter (-17 to +30 dB). Unmuting before the first change keeps the level.
    'VoodooHDAEngine.cpp':[
        ('SOUND_MIXER_VOLUME:\n\t\tSOUND_MIXER_MIC;', 'SOUND_MIXER_VOLUME:\n\t\tSOUND_MIXER_RECLEV;'),
        ('SOUND_MIXER_VOLUME:\n\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\tSOUND_MIXER_MIC;', 'SOUND_MIXER_VOLUME:\n\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\tSOUND_MIXER_RECLEV;'),
        ('\t\t\tcase SOUND_MIXER_MIC:\n', '\t\t\tcase SOUND_MIXER_RECLEV:\n'),
        ('\t\tinitOssDev = SOUND_MIXER_MIC;\n\t\tinitOssMask = SOUND_MASK_MIC | SOUND_MASK_MONITOR;\n', '\t\tinitOssDev = SOUND_MIXER_RECLEV;\n\t\tinitOssMask = SOUND_MASK_RECLEV;\n'),
        ('\tidupper = mChannel->streamId << 16;\n', '\tidupper = mChannel->streamId << 16;\n\toldInputGain = mDevice->mMixerDefaults[SOUND_MIXER_RECLEV];\n\toldOutVolumeLeft = oldOutVolumeRight = mDevice->mMixerDefaults[SOUND_MIXER_VOLUME];\n')]}

def info():
    about=plistlib.loads((SOURCE/'Info-LE.plist').read_bytes())
    about.update(CFBundleExecutable='VoodooHDA',CFBundleName='VoodooHDA',CFBundleIdentifier=IDENT,CFBundleVersion=VERSION,
        CFBundleShortVersionString=VERSION,OSBundleRequired='Root')
    ours=about['IOKitPersonalities']['VoodooHDA']
    require(ours['IONameMatch']=='HDAS')
    ours['NodesToPatch']=[]                         # its two rows are examples for other machines
    # percent: recording level 60 = +11 dB, and one step of three (+10 dB) of the microphones' own boost
    ours['MixerValues'].update(Rec=60,Mic=33,Monitor=33)
    about['IOKitPersonalities']={'VoodooHDA':ours}  # not AMD's HDMI
    del about['OSBundleLibraries']['com.apple.iokit.IOGraphicsFamily']
    return about

def speakers(folder):
    source=Path(folder)/'VoodooHDA.source'
    source.mkdir()
    for header in SOURCE.glob('*.h'):
        if header.name!='float.h':shutil.copyfile(header,source/header.name)
    for name in FILES:
        text=(SOURCE/name).read_text()
        for old,new in EDITS.get(name,()):
            require(text.count(old)==1)
            text=text.replace(old,new)
        (source/name).write_text(FIRST+f'#line 1 "{name}"\n'+text)
    about=info()
    (source/'Info.plist').write_bytes(plistlib.dumps(about))
    llvm=str(Path(shutil.which('clang')).parent) if sys.platform=='darwin' else '/usr/bin'
    subprocess.run([sys.executable,KEXTS/'build.py',folder,source],check=True,env=dict(os.environ,LLVM21_BIN=llvm,DVM=str(Path.home()/'w/dvm')))
    return row(Path(folder)/'VoodooHDA.kext')

def row(bundle):
    about=plistlib.loads((bundle/'Contents/Info.plist').read_bytes())
    data=inspect(str(bundle/'Contents/MacOS'/about['CFBundleExecutable']))
    require((data['arch'],data['filetype'])==('x86_64',11))
    return bundle,about['CFBundleIdentifier'],dict(path=bundle.name+'/Contents/Info.plist',state='Intel slice',
        dependencies=about['OSBundleLibraries'],version=about['CFBundleVersion'],sha256=data['sha256'])

def kexts(folder):
    """Returns their rows for collection_probe.build(own=...)."""
    return [speakers(folder)]

if __name__=='__main__':
    for r in kexts(sys.argv[1]):print(r[1],r[2]['version'])
