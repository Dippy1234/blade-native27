"""Attempt strict x86_64 linking in an isolated diagnostic directory. No deployment."""
from pathlib import Path
import subprocess as sp,json,tempfile,re
from inspect_macho import inspect,require
root=Path('build')
ld=Path.home()/'w/dvm/toolchains/linux/toolchain/bin/aarch64-apple-darwin-ld'
flags='''-arch x86_64 -platform_version macos 26.0 26.1 -e __start -static -kernel -add_split_seg_info
-pie -pagezero_size 0x0 -version_load_command -function_starts -headerpad 152
-segaddr __HIB 0xffffff8000100000 -image_base 0xffffff8000200000 -seg_page_size __TEXT 0x200000
-sectalign __TEXT __text 0x1000 -sectalign __DATA __common 0x1000 -sectalign __DATA __bss 0x4000
-sectalign __DATA __percpu 0x1000 -rename_section __DATA __const __DATA_CONST __const
-segprot __DATA_CONST r-- r-- -rename_section __KLD __const __KLDDATA __const
-rename_section __KLD __cstring __KLDDATA __cstring -segprot __KLDDATA rw- rw-
-segprot __KLD r-x r-x -no_zero_fill_sections -undefined error'''.split()
for section in ('__bootPT','__desc','__data','__text','__const','__bss','__common','__cstring'):
    flags+=['-sectalign','__HIB',section,'0x1000']
def diagnose():
    for name,source in [('logging','firehose/logging-control.o'),('research','iig-research/comparison.o')]:
        path=root/source
        meta=inspect(str(path))
        require(meta['arch']=='x86_64' and meta['filetype']==1)
        dest=Path(tempfile.mkdtemp(dir=root,prefix=name+'-link-'))
        cmd=[str(ld),*flags,'-o',str(dest/'kernel.probe'),str(path)]
        run=sp.run(cmd,stdout=sp.PIPE,stderr=sp.STDOUT,text=True)
        (dest/'link.log').write_text(run.stdout)
        unresolved=re.findall(r'^\s+"([^"]+)", referenced from:',run.stdout,re.M)
        data=dict(command=cmd,input_sha256=meta['sha256'],exit_code=run.returncode,undefined=unresolved)
        (dest/'result.json').write_text(json.dumps(data,indent=2))
        print(name,dest,run.returncode,len(unresolved),run.stdout[:225])

if __name__=="__main__":diagnose()
