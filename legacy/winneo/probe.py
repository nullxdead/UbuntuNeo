import plistlib, subprocess, json
def node(name):
    return plistlib.loads(subprocess.check_output(
        ['ioreg','-a','-p','IODeviceTree','-r','-n',name,'-d','1']))[0]
def num(n,key):
    return int.from_bytes(n[key],'little')
def ident(n):
    return n['compatible'].split(b'\0')[0].decode()
a=node('aic')
facts=dict(board=ident(node('device-tree')),soc=ident(node('arm-io')),controller=ident(a),
           cap=num(a,'cap0-offset'),maximum=num(a,'maxnumirq-offset'),event=num(a,'aic-iack-offset'))
print(json.dumps(facts,indent=2))
if facts != dict(board='J700AP',soc='arm-io,t8140',controller='aic,3',cap=4,maximum=12,event=262144):
    raise SystemExit('Unexpected ADT')

import struct
chosen=node('chosen')
ranges=list(struct.iter_unpack('<QQQ',node('arm-io')['ranges']))
def translate(n):
    off,size=struct.unpack_from('<QQ',n['reg'])
    matches=[base+off-start for start,base,length in ranges
             if start<=off and off+size<=start+length]
    if len(matches)!=1: raise ValueError('ambiguous device range')
    return matches[0],size
ram=num(chosen,'dram-base')
end=ram+num(chosen,'dram-size')
freq=int(subprocess.check_output(['sysctl','-n','hw.tbfrequency']))
print('DRAM',hex(ram),hex(end),'timebase',freq)
for label,n,expected in [('AIC3',a,0x301000000),('UART',node('uart0'),0x385200000)]:
    base,size=translate(n)
    print(label,hex(base),hex(size))
    if base!=expected or not size or (base<end and ram<base+size):
        raise ValueError(label)
    if label=='AIC3' and size!=0x1cc000: raise ValueError('AIC size')
for key,expected in [('extint-baseaddress',65536),('intmaskset-stride',0x4a00),
                     ('intmaskclear-stride',0x4a00),('extintrcfg-stride',0x4a00)]:
    if num(a,key)!=expected: raise ValueError(key)
if (ram,end-ram,freq)!=(1<<40,8<<30,24000000): raise ValueError('J700 profile mismatch')

ans=node('ans')
for name,n,index,ref,span in [('ANS',ans,0,0x389600000,0x4000),
                              ('NVMe',ans,9,0x3cdcc0000,0x60000),
                              ('SART',node('sart-ans'),0,0x38dc50000,0x10000)]:
    base,size=translate({'reg':n['reg'][index*16:(index+1)*16]})
    print(name,'ADT',hex(base),hex(size),'DTS',hex(ref),hex(span),
          'exact' if (base,size)==(ref,span) else 'MISMATCH - no MMIO')
print('ANS IRQs', [x[0] for x in struct.iter_unpack('<I',ans['interrupts'])])
