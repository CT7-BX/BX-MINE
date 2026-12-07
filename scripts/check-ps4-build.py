#!/usr/bin/env python3
"""Inspect ELF, Orbis dynamic symbols and fake SELF; not a hardware test."""
import base64
import hashlib
from pathlib import Path
import struct
import sys

REQUIRED=['plugin_load','plugin_unload','g_pluginName','g_pluginDesc','g_pluginAuth','g_pluginVersion']
def elf(data):
    assert data[:7]==b'\x7fELF\x02\x01\x01','Expected little-endian ELF64'
    h=struct.unpack_from('<16sHHIQQQIHHHHHH',data)
    assert h[2]==62,'Expected x86-64'
    ph=[struct.unpack_from('<IIQQQQQQ',data,h[5]+i*h[9]) for i in range(h[10])]
    for p in ph:assert p[2]+p[5]<=len(data),'Program segment outside file'
    return h,ph

def nid(name):
    digest=hashlib.sha1(name.encode()+bytes.fromhex('518D64A635DED8C1E6B039B1C3E55230')).digest()
    return base64.b64encode(digest[:8][::-1]).decode().rstrip('=').replace('/','-')

def inspect(elf_path,oelf_path,prx_path):
    b=Path(elf_path).read_bytes();h,ph=elf(b)
    assert h[1]==3 and h[4]>0,'ELF missing PIE or CRT entrypoint'
    o=Path(oelf_path).read_bytes();h,ph=elf(o)
    assert h[1]==0xfe18,'Expected Orbis dynamic library'
    dynlib=next(p for p in ph if p[0]==0x61000000)
    dynamic=next(p for p in ph if p[0]==2)
    tags=dict(struct.unpack_from('<qQ',o,i) for i in range(dynamic[2],dynamic[2]+dynamic[5],16))
    data=o[dynlib[2]:dynlib[2]+dynlib[5]]
    strings=data[tags[0x61000035]:tags[0x61000035]+tags[0x61000037]]
    exports={}
    assert tags[0x6100003b]==24,'Unexpected SCE symbol entry size'
    for i in range(tags[0x61000039],tags[0x61000039]+tags[0x6100003f],24):
        name,info,other,index,value,size=struct.unpack_from('<IBBHQQ',data,i)
        symbol=strings[name:].split(b'\0')[0].decode('ascii')
        if value and index:exports[symbol]=value
    for name in REQUIRED:
        assert any(k.startswith(nid(name)+'#') for k in exports),'Missing Orbis export: '+name
    prx=Path(prx_path).read_bytes()
    assert struct.unpack_from('<I',prx)[0]==0x1d3d154f,'Missing SELF magic'
    # SELF header's total file size must agree with the actual artifact.
    assert struct.unpack_from('<Q',prx,16)[0]==len(prx),'SELF length mismatch'
    return {'format':'Orbis dynamic library / fake SELF','architecture':'x86-64',
        'size':len(prx),'sha256':hashlib.sha256(prx).hexdigest(),
        'required_exports':REQUIRED,'static_checks_passed':True,'hardware_validated':False}

if __name__=='__main__':
    import json
    print(json.dumps(inspect(*sys.argv[1:]),indent=2))
