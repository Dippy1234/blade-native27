"""Makes a colour profile from what the panel says of itself: panel_profile.py [FILE.icc]
The numbers come from the driver's property BladePanelEDID (rootprobe/panel.inc): the panel type's colours, white and gamma, as its
maker wrote them into it. They are not a measurement of this one screen. Without FILE it goes to ~/Library/ColorSync/Profiles."""
import plistlib,struct,subprocess,sys
from pathlib import Path

NAME='Surface Laptop Studio'
D50=(0.9642,1.0,0.8249)
BRADFORD=((0.8951,0.2664,-0.1614),(-0.7502,1.7135,0.0367),(0.0389,-0.0685,1.0296))

def colours(edid):
    """((red x,y), green, blue, white), gamma or None."""
    if len(edid)<128 or edid[:8]!=bytes((0,255,255,255,255,255,255,0)):raise SystemExit('this is not a panel description')
    low=edid[25]<<8|edid[26]
    v=[(edid[27+i]<<2|low>>(14-2*i)&3)/1024 for i in range(8)]
    points=tuple(zip(v[::2],v[1::2]))
    area=abs((points[1][0]-points[0][0])*(points[2][1]-points[0][1])-(points[2][0]-points[0][0])*(points[1][1]-points[0][1]))/2
    if not all(0<x<.8 and 0<y<.9 and x+y<=1.001 for x,y in points) or area<.05 or not(.25<points[3][0]<.4 and .25<points[3][1]<.42):
        raise SystemExit('the panel names no usable colours')
    return points,None if edid[23]==255 else edid[23]/100+1

def times(a,b):return tuple(tuple(sum(a[i][k]*b[k][j] for k in range(3)) for j in range(len(b[0]))) for i in range(3))
def inverse(m):
    (a,b,c),(d,e,f),(g,h,i)=m;q=a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g)
    return tuple(tuple(x/q for x in r) for r in ((e*i-f*h,c*h-b*i,b*f-c*e),(f*g-d*i,a*i-c*g,c*d-a*f),(d*h-e*g,b*g-a*h,a*e-b*d)))
def light(p):return (p[0]/p[1],1.0,(1-p[0]-p[1])/p[1])

def matrices(points):
    """The colorants under D50, and the step from the panel's white to it."""
    white=light(points[3])
    raw=tuple(zip(*(light(p) for p in points[:3])))
    amount=times(inverse(raw),tuple((w,) for w in white))
    raw=tuple(tuple(raw[i][j]*amount[j][0] for j in range(3)) for i in range(3))
    here,there=(times(BRADFORD,tuple((w,) for w in q)) for q in (white,D50))
    scale=tuple(tuple(there[i][0]/here[i][0] if i==j else 0 for j in range(3)) for i in range(3))
    step=times(inverse(BRADFORD),times(scale,BRADFORD))
    return times(step,raw),step

def profile(edid):
    points,gamma=colours(edid)
    colorants,step=matrices(points)
    fixed=lambda *v:b''.join(struct.pack('>i',round(x*65536)) for x in v)
    def words(t):
        t=t.encode('utf-16-be');return b'mluc'+bytes(4)+struct.pack('>II2s2sII',1,12,b'en',b'US',len(t),28)+t
    xyz=lambda v:b'XYZ '+bytes(4)+fixed(*v)
    curve=b'para'+bytes(8)+fixed(gamma or 2.2)
    tags=[(b'desc',words(NAME)),(b'cprt',words('Made from the panel\'s own description')),(b'wtpt',xyz(D50)),
          (b'chad',b'sf32'+bytes(4)+fixed(*(x for r in step for x in r))),
          *((k,xyz([colorants[i][j] for i in range(3)])) for j,k in enumerate((b'rXYZ',b'gXYZ',b'bXYZ'))),
          (b'rTRC',curve),(b'gTRC',curve),(b'bTRC',curve)]
    table,body,seen=b'',b'',{}
    start=132+12*len(tags)
    for key,data in tags:
        if data not in seen:
            seen[data]=start+len(body);body+=data+bytes(-len(data)%4)
        table+=key+struct.pack('>II',seen[data],len(data))
    head=struct.pack('>I4sI4s4s4s6H4s4sI4s4sQI',start+len(body),b'appl',0x04200000,b'mntr',b'RGB ',b'XYZ ',2026,12,22,0,0,0,b'acsp',b'APPL',0,bytes(4),bytes(4),0,0)+fixed(*D50)
    return head.ljust(128,b'\0')+struct.pack('>I',len(tags))+table+body

def panel():
    found=plistlib.loads(subprocess.run(['/usr/sbin/ioreg','-a','-rn','blade-panel','-d','1'],capture_output=True,check=True).stdout or b'<plist><array/></plist>')
    if not found or 'BladePanelEDID' not in found[0]:raise SystemExit('the panel\'s description is not there: this needs the kernel with rootprobe/panel.inc')
    return found[0]['BladePanelEDID']

if __name__=='__main__':
    data=panel();points,gamma=colours(data)
    to=Path(sys.argv[1]) if len(sys.argv)>1 else Path.home()/'Library/ColorSync/Profiles'/(NAME+'.icc')
    to.parent.mkdir(parents=True,exist_ok=True)
    to.write_bytes(profile(data))
    print('red %.3f %.3f  green %.3f %.3f  blue %.3f %.3f  white %.3f %.3f'%tuple(x for p in points for x in p),' gamma',gamma or '2.2 (not named)')
    print('DONE:',to)
