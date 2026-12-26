"""Unpublished ACPI 6.5 candidate tables for the WinNeo EL2 profile."""
from struct import pack,pack_into,unpack_from
from pathlib import Path

def table(sig,rev,body):
    raw=bytearray(pack('<4sIBB6s8sI4sI',sig,36+len(body),rev,0,b'WNTEST',b'NEOJ700 ',1,b'WNEO',1)+body)
    raw[9]=(-sum(raw))&255
    assert sum(raw)%256==0 and unpack_from('<I',raw,4)[0]==len(raw)
    Path('build',sig.decode()+'.bin').write_bytes(raw)

madt=bytearray(8)
for uid,aff in enumerate([0,1,2,3,0x10100,0x10101]):
    cpu=bytearray(82)
    pack_into('<BBHIII',cpu,0,11,82,0,0,uid,1)
    pack_into('<QB',cpu,68,aff,int(uid>=4))
    madt+=cpu
madt+=pack('<BBHIQIB3x',12,24,0,0,0xf00000000,0,3)
madt+=pack('<BBHQI',14,16,0,0xf10000000,6*0x20000)
table(b'APIC',6,madt)
timer=bytearray(68)
pack_into('<q',timer,0,-1)
pack_into('<IIII',timer,20,17,0,18,0)
pack_into('<q',timer,44,-1)
table(b'GTDT',3,timer)
