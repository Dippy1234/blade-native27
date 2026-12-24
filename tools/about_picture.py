"""Makes "Surface Laptop Studio.app": it tells macOS what the computer model MSFT0,2 is called and looks like (About This Mac, System Settings).
macOS itself is not touched: any app may describe a kind of file or device it knows (UTExportedTypeDeclarations), and Apple describes its own
computers in the same way (CoreTypes.bundle). The app does nothing when opened.  about_picture.py ICNS FOLDER"""
import plistlib,shutil,subprocess,sys
from pathlib import Path
NAME='Surface Laptop Studio'

def info(models=('MSFT0,2','SurfaceLaptopStudio1964,1')):        # the firmware's own, and the one tools/trial_stage.py gives
    return {'CFBundleExecutable':'surface','CFBundleIdentifier':'local.blade.surface-picture','CFBundleInfoDictionaryVersion':'6.0','CFBundleName':NAME,
        'CFBundleIconFile':'surface','CFBundlePackageType':'APPL','CFBundleShortVersionString':'1.0','CFBundleVersion':'1','LSUIElement':True,
        'LSMinimumSystemVersion':'26.0','UTExportedTypeDeclarations':[{'UTTypeIdentifier':'local.blade.surface-laptop-studio',
            'UTTypeDescription':NAME,'UTTypeConformsTo':['com.apple.mac.laptop'],'UTTypeIconFile':'surface.icns',
            'UTTypeIcons':{'UTTypeIconFile':'surface.icns'},'UTTypeTagSpecification':{'com.apple.device-model-code':list(models)}}]}

def make(icon,folder,cc=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'):
    app=Path(folder)/f'{NAME}.app';inside=app/'Contents'
    for d in('MacOS','Resources'):(inside/d).mkdir(parents=True,exist_ok=True)
    (inside/'Info.plist').write_bytes(plistlib.dumps(info()));shutil.copyfile(icon,inside/'Resources/surface.icns')
    subprocess.run([cc,'-xc','-','-o',inside/'MacOS/surface'],input=b'int main(void){return 0;}\n',check=True)
    subprocess.run(['/usr/bin/codesign','-s','-','-f',app],check=True,capture_output=True)
    return app
if __name__=='__main__':print(make(*sys.argv[1:]))
