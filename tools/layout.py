"""Extract layout from Apple headers with the same target flags as entry_probe."""
from pathlib import Path
import subprocess as sp,json,re
from inspect_macho import require
root=Path('build/entry')
flags=json.loads((root/'flags.json').read_text())
require(flags[0]=='clang' and all(s in ['clang','-target','x86_64-apple-macos26','-nostdinc','-ffreestanding','-mkernel','-mno-red-zone','-msoft-float','-fblocks','-fno-common','-O2'] or s.startswith(('-D','-I')) for s in flags))
names='Revision Version efiMode CommandLine MemoryMap MemoryMapSize MemoryMapDescriptorSize MemoryMapDescriptorVersion deviceTreeP deviceTreeLength kaddr ksize efiSystemTable kslide Video KC_hdrs_vaddr'.split()
source='#include <pexpert/i386/boot.h>\n_Static_assert(sizeof(boot_args)==4096,"size");\n'
for field in names:
    source+=f'const unsigned field_{field}=__builtin_offsetof(boot_args,{field});\n'
ir=sp.check_output(flags+['-include','meta_features.h','-S','-emit-llvm','-x','c','-','-o','-'],input=source,text=True)
fields={k:int(v) for k,v in re.findall(r'@field_(\w+) = .*?constant i32 (\d+)',ir)}
require(set(fields)==set(names))
print(json.dumps(fields,indent=2))
