"""Our own drivers of one built kernel as a zip for a release: nothing of Apple's or of other projects, no names of the build machine.
python3.12 tools/pack_kexts.py build/surface-mount-NAME build/release/NAME.zip"""
import hashlib,plistlib,re,shutil,subprocess,sys,tempfile,zipfile
from pathlib import Path
from inspect_macho import inspect
OURS=('BladeBattery','BladeLight','BladeLid','BladeTouch','BladeCamera','BladeBluetooth','BladeThunder')
def clean(b,user):
    """The build folder's user name is overwritten with x, the length stays; the signature is made anew afterwards."""
    return b.replace(b'/Users/'+user+b'/',b'/Users/'+b'x'*len(user)+b'/')
def main(kernel,out):
    user=Path.home().name.encode();out=Path(out);out.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory() as d:
        top=Path(d)/out.stem;top.mkdir()
        for name in OURS:
            shutil.copytree(Path(kernel)/f'{name}.kext',top/f'{name}.kext',ignore=shutil.ignore_patterns('_CodeSignature','.DS_Store'))
            p=top/f'{name}.kext/Contents/MacOS/{name}';p.write_bytes(clean(p.read_bytes(),user));subprocess.run(['/usr/bin/codesign','-f','-s','-',str(p.parent.parent.parent)],check=True,capture_output=True)
            i=plistlib.loads((top/f'{name}.kext/Contents/Info.plist').read_bytes());f=inspect(str(p))
            if i['CFBundleIdentifier']!=f'local.blade.{name}' or (f['arch'],f['filetype'])!=('x86_64',11):raise SystemExit(f'{name} is not ours')
            print(name,i['CFBundleVersion'],p.stat().st_size,'needs',[k for k in i['OSBundleLibraries'] if not k.startswith('com.apple.kpi')])
        for text in ('LICENSE',):shutil.copy(text,top/'LICENSE-Blade-Native.txt')
        shutil.copy('bluetooth/kext/LICENSE',top/'LICENSE-GPL-2.0.txt')
        for p in top.rglob('*'):
            if p.is_file() and (re.search(rb'/Users/(?!x+/)|@gmail|([0-9a-fA-F]{2}:){5}[0-9a-fA-F]{2}',p.read_bytes()) or (user.lower() in p.read_bytes().lower() and 'LICENSE' not in p.name)):raise SystemExit(f'private text in {p.name}')
        with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED) as z:
            for p in sorted(top.rglob('*')):
                if p.is_file():z.write(p,p.relative_to(d))
    print(hashlib.sha256(out.read_bytes()).hexdigest(),out.stat().st_size)
if __name__=='__main__':main(*sys.argv[1:3])
