"""Derive a read-only memory survey range from the verified research image."""
from inspect_macho import inspect,require
from entry_dryrun import dryrun
from pathlib import Path
import json
root=Path('build/iig-research')
p=root/'kernel.layout-probe'
m=inspect(str(p))
require(m['sha256']==json.loads((root/'kernel.json').read_text())['sha256'])
layout=dryrun(m,p.read_bytes())
end=layout['simulated_bytes']
import sys
if sys.argv[1:]==["--collection"]:
    from collection_probe import checked_layout
    end=checked_layout()["physical_end"]+8192  # transition and scratch stack
else:require(len(sys.argv)==1)
require(end%4096==0 and end<=256<<20)
print(f'#define BLADE_SURVEY_END {end:#x}ULL')
