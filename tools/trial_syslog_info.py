import struct,uuid,sys,plistlib,glob,datetime
A=sys.argv[1];b=[]
for f in sorted(glob.glob(A+'/timesync/*.timesync')):
    d=open(f,'rb').read();i=0
    while i<len(d):
        s=struct.unpack_from('<H',d,i)[0]
        if s==0xbbb0:
            h=struct.unpack_from('<H',d,i+2)[0];u=str(uuid.UUID(bytes=d[i+8:i+24])).upper();n,dn,w=struct.unpack_from('<IIq',d,i+24);b.append([u,n,dn,w,[]]);i+=h
        elif d[i:i+2]==b'Ts':
            h=struct.unpack_from('<H',d,i+2)[0];c,w=struct.unpack_from('<QQ',d,i+8);b[-1][4].append((c,w));i+=h
        else:break
for x in b:print(datetime.datetime.fromtimestamp(x[3]/1e9),'to',datetime.datetime.fromtimestamp(x[4][-1][1]/1e9) if x[4] else '')
f=b[0];l=b[-1];o={'ContinuousTime':0,'UUID':f[0],'WallTime':f[3]};c,w=l[4][-1] if l[4] else (0,l[3])
e={'ContinuousTime':c+600*10**9,'UUID':l[0],'WallTime':w+600*10**9};m={'OldestTimeRef':o}
plistlib.dump({'ArchiveIdentifier':str(uuid.uuid4()).upper(),'OSArchiveVersion':5,'OSLoggingSupportProject':'LoggingSupport','OSLoggingSupportVersion':'1','EndTimeRef':e,'HighVolumeMetadata':m,'PersistMetadata':m,'SignpostMetadata':m,'LiveMetadata':m,'SpecialMetadata':dict(m,TTL={'1':1,'3':1,'7':1,'14':1,'30':1})},open(A+'/Info.plist','wb'))
