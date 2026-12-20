"""A test SSDT that describes USB ports under QEMU's xHCI (\\_SB.PCI0.S10), as laptop firmware does."""

def package(body):
    n=len(body)+1
    if n<=0x3f:return bytes([n])+body
    n+=1
    assert n<=0xfff
    return bytes([0x40|n&15,n>>4])+body

def device(name,body):
    return b'\x5b\x82'+package(name+body)

def name(key,value):
    return b'\x08'+key+value

def table(connector=None,ports=8):
    """connector None leaves _UPC out, so the driver cannot look the port up."""
    byte=lambda n:b'\x0a'+bytes([n])
    body=name(b'_ADR',b'\x00')
    for i in range(1,ports+1):
        port=name(b'_ADR',byte(i))
        if connector is not None:
            port+=name(b'_UPC',b'\x12'+package(b'\x04'+byte(255)+byte(connector)+b'\x00\x00'))
        body+=device(b'PRT%d'%i,port)
    aml=b'\x10'+package(b'\\\x2f\x03_SB_PCI0S10_'+device(b'RHUB',body))
    head=bytearray(b'SSDT'+(36+len(aml)).to_bytes(4,'little')+b'\x02\x00'+b'BLADE '+b'USBPORTS'+b'\x01\0\0\0'+b'BLDN'+b'\x01\0\0\0')
    data=head+aml
    data[9]=-sum(data)&255
    return bytes(data)
