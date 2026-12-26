from struct import pack
from pathlib import Path
def cells(*values):
    return pack('>'+len(values)*'I',*values)
def aligned(b):
    return b+b'\0'*(-len(b)%4)
def node(name):
    return cells(1)+aligned(name+b'\0')
def prop(i,v):
    return cells(3,len(v),i)+aligned(v)
names=b'compatible\0ranges\0reg\0'
s=node(b'')+prop(0,b'apple,j700\0')+node(b'soc')+prop(11,b'')
s+=node(b'interrupt-controller@301000000')+prop(0,b'apple,t8140-aic3\0')
s+=prop(18,cells(3,0x1000000,0,0x1cc000,3,0x1040000,0,0x4000))+cells(2,2,2,9)
b=cells(0xd00dfeed,56+len(s)+len(names),56,56+len(s),40,17,16,0,len(names),len(s))+bytes(16)+s+names
Path('build/tree.inc').write_text('static UINT8 tree[]={'+','.join(map(str,b))+'};')
