"""Compiles the Intel Wi-Fi driver (private/ersiter/airportitlwm, GPL-2.0, github.com/Ersiter/Eric-AirportItlwm) as its project's target
AirportItlwm-Tahoe, Release, does, with our own compiler instead of Xcode. Result: build/airportitlwm/AirportItlwm.kext. Nothing is installed.
    PYTHONPATH=tools python3.12 tools/airportitlwm_build.py"""
import concurrent.futures as cf,os,plistlib,re,shutil,subprocess,sys
from pathlib import Path
ROOT=Path.cwd();SRC=ROOT/'private/ersiter/airportitlwm';OUT=ROOT/'build/airportitlwm'
BIN=Path.home()/'.local/blade-toolchain/bin';SDK=SRC/'MacKernelSDK'
VERSION='2.4.0';COMMIT=subprocess.run([BIN/'git','-C',SRC,'rev-parse','--short=9','HEAD'],capture_output=True,text=True).stdout.strip();DATE='20261221'
def q(s):return '\\"'+s+'\\"'
DEFINES=['ITL_AWDL_TARGET','AIRPORT_WCL','AIRPORT_VTD','__IO80211_TARGET=__MAC_26_0','AIRPORT','__PRIVATE_SPI__','IO80211FAMILY_V2',
    f'ITLWM_VERSION="{VERSION}"',f'GIT_COMMIT="{COMMIT}"',f'GIT_COMMIT_DATE="{DATE}"',f'AIRPORTITLWM_BUILD="_{DATE}-{COMMIT}"',
    'KERNEL','KERNEL_PRIVATE','DRIVER_PRIVATE','APPLE','NeXT']
FLAGS=['-target','x86_64-apple-macos10.15','-x','c++','-std=gnu++14','-Os','-mkernel','-fapple-kext','-nostdinc','-nostdinc++','-fno-builtin','-fno-common',
    '-fno-exceptions','-fno-rtti','-fno-use-cxa-atexit','-mllvm','-disable-atexit-based-global-dtor-lowering','-fno-threadsafe-statics','-fno-asynchronous-unwind-tables','-msoft-float','-w','-Wno-c++11-narrowing','-Werror=return-type','-g0',
    *[f'-D{d}' for d in DEFINES],'-include',str(SRC/'itlwm/PrivateSPI.pch'),
    *[x for d in ('itl80211/openbsd','itl80211','include','include/Airport','itl80211/linux','include/HAL','itlwm','itlwm/hal_iwx','itlwm/hal_iwm','itlwm/hal_iwn','AirportItlwm','AirportItlwm/WCL','include/ClientKit') for x in ('-I',str(SRC/d))],'-isystem',str(SDK/'Headers')]
def sources():
    rows=[l.split(' |') for l in (ROOT/'build/itlwm-sources.txt').read_text().splitlines() if ' |' in l]
    return [(r[0],r[1].split()) for r in rows if not r[0].endswith('.a')]
def one(row):
    name,extra=row;obj=OUT/'obj'/(name.replace('/','__')+'.o')
    deps=[SRC/name]
    if obj.exists() and obj.stat().st_mtime>max(d.stat().st_mtime for d in deps):return name,0,''
    p=subprocess.run([BIN/'clang++',*FLAGS,*extra,'-I',str((SRC/name).parent),'-c',str(SRC/name),'-o',str(obj)],capture_output=True,text=True)
    return name,p.returncode,p.stderr
def main():
    (OUT/'obj').mkdir(parents=True,exist_ok=True)
    fw=SRC/'include/FwBinary.cpp'
    if not fw.exists():subprocess.run([sys.executable,'-I',SRC/'scripts/zlib_compress_fw.py',fw,SRC/'itlwm/firmware'],check=True)
    bad=0
    with cf.ThreadPoolExecutor(4) as pool:
        for name,code,err in pool.map(one,sorted(sources(),key=lambda r:-(SRC/r[0]).stat().st_size)):
            if code:
                bad+=1;print('FAILED',name);print('\n'.join([l[:260] for l in err.splitlines() if 'error' in l][:6]))
    print(len(sources()),'files,',bad,'failed')
    if bad:raise SystemExit(1)
    link()

def link():
    info=OUT/'obj/AirportItlwm_info.c'
    info.write_text(f'#include <mach/mach_types.h>\nextern "C" {{\nextern kern_return_t _start(kmod_info_t *,void *);extern kern_return_t _stop(kmod_info_t *,void *);\n'
        '__attribute__((visibility("default"))) KMOD_EXPLICIT_DECL(com.zxystd.AirportItlwm,"%s",_start,_stop)\n'
        '__private_extern__ kmod_start_func_t *_realmain=0;__private_extern__ kmod_stop_func_t *_antimain=0;__private_extern__ int _kext_apple_cc=__APPLE_CC__;\n}\n'%VERSION)
    obj=OUT/'obj/AirportItlwm_info.o'
    subprocess.run([BIN/'clang++',*FLAGS,'-c',info,'-o',obj],check=True)
    bundle=OUT/'AirportItlwm.kext';shutil.rmtree(bundle,ignore_errors=True);(bundle/'Contents/MacOS').mkdir(parents=True)
    exe=bundle/'Contents/MacOS/AirportItlwm'
    ld=Path.home()/'w/dvm/toolchains/linux/toolchain/bin/aarch64-apple-darwin-ld'
    objs=[OUT/'obj'/(n.replace('/','__')+'.o') for n,_ in sources()]
    subprocess.run([ld,'-arch','x86_64','-kext','-platform_version','macos','26.0','26.0','-o',exe,obj,*objs,SDK/'Library/x86_64/libkmod.a'],check=True)
    text=(SRC/'AirportItlwm/WCL/Info.plist').read_text()
    for k,v in dict(DEVELOPMENT_LANGUAGE='en',EXECUTABLE_NAME='AirportItlwm',PRODUCT_BUNDLE_IDENTIFIER='com.zxystd.AirportItlwm',PRODUCT_NAME='AirportItlwm',
            PRODUCT_BUNDLE_PACKAGE_TYPE='KEXT',MODULE_VERSION=VERSION,AIRPORTITLWM_BUILD=f'_{DATE}-{COMMIT}').items():text=text.replace(f'$({k})',v)
    if '$(' in text:raise SystemExit('unknown setting in Info.plist')
    (bundle/'Contents/Info.plist').write_text(text);plistlib.loads(text.encode())
    family=Path.home()/'w/kdk-x86-kexts-25G342/System/Library/Extensions/IO80211Family.kext/Contents/MacOS/IO80211Family'
    check=[sys.executable,SRC/'scripts/verify_abi_vtable.py'];base=OUT/'baseline-25G342'
    subprocess.run([*check,'--extract',family,'--out',base],check=True,stdout=subprocess.DEVNULL)
    result=subprocess.run([*check,'--target','AirportItlwm-Tahoe','--kext',exe,'--baseline',base],capture_output=True,text=True)
    print(result.stdout[-900:])
    if result.returncode or result.stdout.count('MISALIGNED 0')!=4:
        shutil.rmtree(bundle);raise SystemExit('the driver does not fit our IO80211Family')
    print(bundle,exe.stat().st_size)
if __name__=='__main__':main()
