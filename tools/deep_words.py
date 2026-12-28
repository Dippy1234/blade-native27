"""Reads what `sysctl -b debug.blade_screen_deep_file` wrote (rootprobe/screen_deep.inc) into plain lines. python3.12 -I tools/deep_words.py FILE"""
import struct,sys
if sys.argv[1]=='--give':                                       # the firmware file into the kernel (root)
    import ctypes,os
    b=open(sys.argv[2],'rb').read();c=ctypes.CDLL(None,use_errno=True)
    c.sysctlbyname.argtypes=[ctypes.c_char_p,ctypes.c_void_p,ctypes.c_void_p,ctypes.c_char_p,ctypes.c_size_t]
    if c.sysctlbyname(b'debug.blade_screen_deep_file',None,None,b,len(b)):sys.exit(os.strerror(ctypes.get_errno()))
    sys.exit()
w=struct.unpack('<48I',open(sys.argv[1],'rb').read());c=struct.pack('<4I',*w[4:8]);x=w[8:26]
print('screen chip: trial',w[0]&7,'firmware','loaded' if w[0]>>8&1 else 'not loaded','GAVE UP' if w[0]>>9&1 else '','SCREEN DID NOT COME BACK' if w[0]>>10&1 else '','wrong words',w[1],'changed',bin(w[2]))
print('  rests entered: DC5',x[2],'DC6',x[3],'DC3CO',x[4],' allowed now',hex(x[0]),' supplies',hex(x[5]),hex(x[6]),'aux',hex(x[7]),hex(x[8]),'ports',hex(x[9]),hex(x[10]))
print('  panel: shows by itself (0 no, 1 PSR, 2 or more PSR2):',c[0] if w[4]!=0xffffffff else 'NO ANSWER',' caps',c[:4].hex(),'edp',c[4:8].hex(),'on',c[8:9].hex(),'link',c[12:16].hex())
print('  self refresh',hex(x[11]),hex(x[12]),hex(x[13]),'chicken',hex(x[14]),'program',hex(x[15]),hex(x[16]),hex(x[17]),'watch now',' '.join(f'{v:x}' for v in w[32:40]),'before',' '.join(f'{v:x}' for v in w[40:48]))
print('  really off: step',w[48],'tries',w[49],'clock',w[50],'lanes',w[51],'status',hex(w[52]),'written again',w[54],'back after',w[55],'ms')
