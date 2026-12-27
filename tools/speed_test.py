#!/usr/bin/env python3
"""How much energy and heat the processor's speed costs: the same work at several speed limits. For the owner, on the charger:
sudo python3.12 tools/speed_test.py      about 80 s. Leaves the speed as it was. Result: build/speed-test.txt"""
import ctypes,os,struct,subprocess,sys,time
from pathlib import Path
libc=ctypes.CDLL(None,use_errno=True);NAME=b'debug.blade_speed'
SETTINGS=[(43,128),(38,128),(33,128),(28,128),(23,128),(43,200),(33,200)]
LOOP='$x=0;$x+=$_*3 for 1..%d;'
def number(name):
    v=ctypes.c_int(0);s=ctypes.c_size_t(4)
    if libc.sysctlbyname(name,ctypes.byref(v),ctypes.byref(s),None,ctypes.c_size_t(0)):raise OSError(ctypes.get_errno(),name.decode())
    return v.value
def put(value):
    v=ctypes.c_int(value)
    if libc.sysctlbyname(NAME,None,None,ctypes.byref(v),ctypes.c_size_t(4)):raise OSError(ctypes.get_errno(),'setting the speed')
def energy():                                                   # joules of the whole chip
    b=ctypes.create_string_buffer(256);s=ctypes.c_size_t(256)
    if libc.sysctlbyname(b'debug.blade_power',b,ctypes.byref(s),None,ctypes.c_size_t(0)):raise OSError(ctypes.get_errno(),'energy')
    v=struct.unpack_from('<3Q',b.raw);return (v[2]&0xffffffff)/(1<<(v[1]>>8&31))
def used(a,b,unit=1<<32,scale=None):return b-a if b>=a else b-a+scale
def work(n,times):
    t=time.time();p=[subprocess.Popen(['/usr/bin/perl','-e',LOOP%times]) for _ in range(n)]
    for x in p:x.wait()
    return time.time()-t
def line(name,one,many,j1,j2,heat):return f'{name:22} one task {one:5.2f} s {j1:6.1f} J | all cores {many:5.2f} s {j2:6.1f} J {j2/many:5.1f} W | {heat} degrees'
def main():
    if os.geteuid():sys.exit('STOPPED: run it with sudo.')
    try:before=number(NAME)
    except OSError:sys.exit('STOPPED: the running version has no speed switch yet. Install the new one first.')
    if not before:sys.exit('STOPPED: the speed cannot be set on this start.')
    b=ctypes.create_string_buffer(256);s=ctypes.c_size_t(256);libc.sysctlbyname(b'debug.blade_power',b,ctypes.byref(s),None,ctypes.c_size_t(0));wrap=(1<<32)/(1<<(struct.unpack_from('<2Q',b.raw)[1]>>8&31))
    out=[f'before: {before}']
    try:
        for most,save in SETTINGS:
            put(most*1000+save);time.sleep(3)
            a=energy();one=work(1,40_000_000);c=energy();many=work(8,24_000_000);d=energy()
            out.append(line(f'{most/10:.1f} GHz, thrift {save}',one,many,used(a,c,scale=wrap),used(c,d,scale=wrap),number(b'debug.blade_fan_heat')));print(out[-1],flush=True)
    finally:put(before)
    p=Path(__file__).resolve().parents[1]/'build/speed-test.txt';p.write_text('\n'.join(out)+'\n')
    if os.environ.get('SUDO_UID'):os.chown(p,int(os.environ['SUDO_UID']),int(os.environ.get('SUDO_GID','20')))
    print('DONE. The speed is as before. Tell Claude: done')
if __name__=='__main__':main()
