"""Reads what `sysctl -b debug.blade_rest_why` wrote (rootprobe/rest_why.h) twice, 20 s apart, into plain lines. python3.12 -I tools/sleep_why.py BEFORE AFTER"""
import struct,sys
LTR='port A,port B,SATA,network,USB,reserved,ME,EVA,port C,sound,CNV,LPSS,port D,port E,camera,eSPI,SCC,ISH,UFS,eMMC,WiGig,touch 0,touch 1,now,together'.split(',')
MAPS=[('clocks still on',{18:'USB2',19:'PCIe/USB3',20:'PCIe Gen3',21:'OPIO',22:'OC',23:'Main',24:'MIPI',25:'crystal',26:'AC ring',27:'MC ring',29:'SATA',31:'crystal USB2'}),
('parts still with power',{0:'CSME',1:'SATA',2:'xHCI',3:'UFSX2',5:'OTG',6:'SPA',7:'SPB',8:'SPC',9:'SPD',10:'SPE',11:'SPF',13:'LSX',14:'P2SB',15:'PSF',16:'SBR',17:'OPIDMI',18:'THC0',19:'THC1',20:'GBETSN',21:'GBE',22:'LPSS',23:'MMP_UFSX2',24:'MMP_UFSX2B',25:'FIA'}),
('not in D3',{0:'ADSP',1:'SATA',2:'xHCI',5:'xDCI',6:'SDX',7:'eMMC',8:'ISH',9:'THC0',10:'THC1',11:'GBE',12:'GBE_TSN'})]
def wait(raw):
    f=lambda h:None if not h>>15&1 else (h&0x3ff)*(1<<5*(h>>10&7)) if (h>>10&7)<6 else None
    return [f(raw&0xffff),f(raw>>16)]
def load(p):
    b=open(p,'rb').read();w=struct.unpack(f'<{len(b)//4}I',b);n,d,t=w[:3];return w[3:3+n],[w[3+n+7*i:10+n+7*i] for i in range(d)],t
def main(a,b):
    (x,_,_),(y,devices,touch)=load(a),load(b)
    print('deepest rest (S0ix):',(y[0]-x[0])*122//1000,'ms in between;',y[0],'ticks since the start')
    print('controller answers' if any(v not in(0,0xffffffff) for v in y[:41]) else 'CONTROLLER DOES NOT ANSWER')
    print('longest wait each part accepts (us; none: no demand):')
    for k,name in enumerate(LTR):
        s=[v for v in wait(y[2+k]) if v is not None]
        if s:print(f'  {name}: {min(s)/1000:g}')
    print('touch controller',f'{touch:08x}',{1:'impatient (50 us)',2:'patient'}.get(touch>>30,'?'),'overlooked wishes',hex(y[1]))
    now=y[33:39]
    for (title,names),v in zip(MAPS,now):print(title+':',', '.join(n for bit,n in names.items() if not v>>bit&1) or 'none')
    print('raw now',' '.join(f'{v:08x}' for v in now),'reached',' '.join(f'{v:08x}' for v in y[27:33]),'allowed',hex(y[39]),'kinds',[y[40+i]-x[40+i] for i in range(8)],'ppfear',' '.join(f'{v:08x}' for v in y[48:51]),'cfg',hex(y[51]))
    print('device: place, number, link rest (0 none, 1 L0s, 2 L1, 3 both), power state')
    for place,number,link,power,able,on,told in devices:
        print(f'  {place>>20}:{place>>15&31}.{place>>12&7} {number&0xffff:04x}:{number>>16:04x}','link -' if link==0xffffffff else f'link {link&3} speed {link>>16&15} width {link>>20&63}{" clock request" if link>>8&1 else ""}','power -' if power==0xffffffff else f'D{power&3}','' if able==0xffffffff else f'deeper rest able {able&31:05b} on {on&15:04b}','' if told==0xffffffff else f'told waits {told:08x}')
if __name__=='__main__':main(*sys.argv[1:3])
