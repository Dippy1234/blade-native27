"""Shared, ordered inputs to the two isolated research links."""
import json
from pathlib import Path
from verify_types import records
from inspect_macho import inspect,require

def link_inputs(b,out):
    key='libkern__c++__OSKext.cpp'
    new=out/'OSKext.o'
    members=list(map(Path,(b/'abi-control.members').read_text().splitlines()))
    old=b/'kernel-cpp'/(key+'.o')
    for var in (False,True):require(records(old,True,var)==records(new,True,var))
    members[members.index(old)]=new
    last=b/'native-extra/lastkernelconstructor.o'
    members.remove(last)
    def add(path,data):
        require(inspect(str(path))['sha256']==data['sha256'])
        members.append(path)
    add(b/'firehose/firehose.o',json.loads((b/'firehose/report.json').read_text()))
    add(b/'kernel-cpp/iokit__Kernel__IONVRAM.cpp.o',json.loads((b/'nvram-probe.json').read_text()))
    for name,data in json.loads((out/'inventory.json').read_text()).items():
        add(out/(name+'.cpp.o'),data)
    members.append(last)
    require(len(set(members))==len(members) and b/'rootprobe/IOKitBSDInit.o' in members)
    require(all(p.resolve().is_relative_to(b) and p.suffix=='.o' for p in members))
    return members
