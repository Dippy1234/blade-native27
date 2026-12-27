#!/usr/bin/env python3
"""Where the kernel spends its time (boot-arg blade-prof=1). For the owner:  sudo python3.12 tools/kernel_time.py SECONDS KERNEL_FILE > report
Reads only addresses and counts: no names of programs, no data. KERNEL_FILE is the running kernel's build/surface-mount-*/kernel.mount-probe."""
import bisect,collections,struct,subprocess,sys,time

def names(nm):
    rows=sorted((int(l[0],16),l[2].lstrip('_')) for l in (x.split() for x in nm.splitlines()) if len(l)==3 and l[1] in 'tT')
    return [a for a,_ in rows],[n for _,n in rows]
def name(table,a):
    at,n=table;i=bisect.bisect(at,a|0xffffff8000000000)-1
    return n[i] if i>=0 and (a|0xffffff8000000000)-at[i]<1<<20 else '(a driver)'
def report(raw,table):
    kernel,user,rest,seconds=struct.unpack_from('<4I',raw);n=(len(raw)-16)//16;busy=kernel+user or 1
    out=[f'{seconds} s: in programs {user}, in the kernel {kernel} ({100*kernel/busy:.0f} % of the busy time), at rest {rest}']
    own,within,pairs=(collections.Counter() for _ in range(3))
    for i in range(n):
        f=[name(table,a) for a in struct.unpack_from('<4I',raw,16+16*i) if a]
        own[f[0]]+=1;pairs[' < '.join(f[:3])]+=1
        for x in set(f):within[x]+=1
    for title,c,k in (('its own time',own,45),('with what it calls (4 deep)',within,30),('who called it',pairs,40)):
        out+=['','-- '+title]+[f'{100*v/max(n,1):5.1f} %  {x}' for x,v in c.most_common(k)]
    return '\n'.join(out)
def main():
    seconds=int(sys.argv[1]);nm=subprocess.run([sys.argv[3] if len(sys.argv)>3 else 'llvm-nm',sys.argv[2]],capture_output=True,text=True).stdout
    import ctypes
    libc=ctypes.CDLL(None,use_errno=True);v=ctypes.c_int(seconds)
    if libc.sysctlbyname(b'debug.blade_prof',None,None,ctypes.byref(v),ctypes.c_size_t(4)):sys.exit(f'the kernel refused ({ctypes.get_errno()}): is blade-prof=1 set, and is this run with sudo?')
    time.sleep(seconds+1)
    size=ctypes.c_size_t(16+65536*16);b=ctypes.create_string_buffer(size.value)
    for _ in range(60):                                         # a busy laptop measures a little longer than SECONDS
        size.value=len(b)
        if not libc.sysctlbyname(b'debug.blade_prof',b,ctypes.byref(size),None,ctypes.c_size_t(0)):break
        if ctypes.get_errno()!=16:sys.exit(f'could not read it ({ctypes.get_errno()})')
        time.sleep(1)
    else:sys.exit(f'could not read it ({ctypes.get_errno()})')
    print(report(b.raw[:size.value],names(nm)))
if __name__=='__main__':main()
